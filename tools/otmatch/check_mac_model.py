"""Compare Mac Model routines and daily weather with the host implementation.

Run the original CODE resources in a 68000 emulator. Resolve A5 jumps with
CODE 0 and simulate only the required Toolbox services. The comparison is
behavioral and does not qualify any compiler output for byte-match credit.
"""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess

import unicorn
from unicorn import m68k_const as reg

from check_mac_comparison import mac_resources
from check_mac_scopes import CD_SHA256, ROOT, check_evidence, inventory, jump_table, word
from recover_rc import require

MAIN, MODEL, MESSAGE = 0x10000, 0x20000, 0x40000
A5, GAME, QUEUE, STACK, RETURN = 0x34000, 0x36000, 0x37000, 0x3f000, 0x2f000


class Mac:
    def __init__(self, resources, tables):
        self.cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
        self.cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
        self.cpu.mem_map(MAIN, 0x40000)
        for segment, base in ((1, MAIN), (17, MODEL), (15, MESSAGE)):
            self.cpu.mem_write(base, resources['CODE', segment][1])
            self.cpu.mem_protect(base, 0x10000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        self.cpu.mem_write(A5-0x1d76, tables)
        self.put(A5-0x2aca, GAME)
        self.put(A5-0x1ba8, QUEUE)
        self.stubs = {pc: A5 + stub for stub, (segment, pc) in jump_table(resources).items()
                      if segment == 1}

        # NextDay calls Main's remainder helper only on a day-29 overflow.
        stub = self.stubs[0x476e]
        self.cpu.hook_add(unicorn.UC_HOOK_CODE, self.remainder, begin=stub, end=stub)

    @staticmethod
    def remainder(cpu, address, size, data):
        cpu.reg_write(reg.UC_M68K_REG_PC, MAIN+0x476e)

    def put(self, address, value):
        self.cpu.mem_write(address, struct.pack('>I', value))

    def stack(self):
        return self.cpu.reg_read(reg.UC_M68K_REG_A7)

    def prepare(self):
        self.cpu.reg_write(reg.UC_M68K_REG_A5, A5)
        self.cpu.reg_write(reg.UC_M68K_REG_A6, STACK+0x200)
        self.cpu.reg_write(reg.UC_M68K_REG_A7, STACK)
        self.put(STACK, RETURN)

    def run(self, start, stop):
        self.cpu.emu_start(start, stop, count=500)
        require(self.cpu.reg_read(reg.UC_M68K_REG_PC) == stop, f'Did not reach {stop:#x}')

    def next_day(self, year, month, day):
        self.prepare()
        game = bytearray(0x2d2)
        struct.pack_into('>HBB', game, 0, year, month, day)
        self.cpu.mem_write(GAME, bytes(game))
        self.run(MODEL+0x24ae, RETURN)
        result = self.cpu.mem_read(GAME, len(game))
        require(self.stack() == STACK+4 and result[4:] == game[4:],
                'Unexpected state change outside the date')
        return struct.unpack_from('>HBB', result)

    def weather(self, entry, landmark, month, sample):
        self.prepare()
        game = bytearray(0x2d2)
        game[2], game[0x238], game[0x22c] = month, landmark & 255, 255
        self.cpu.mem_write(GAME, bytes(game))
        self.run(MODEL+entry, self.stubs[0x696])
        limit, = struct.unpack('>I', self.cpu.mem_read(self.stack()+4, 4))
        require(limit == (41 if entry == 0x2f20 else 1000), 'Wrong random bound')
        self.run(MAIN+0x696, MAIN+0x6bc)
        # Random supplies a signed word. Keep the original remainder calculation.
        self.cpu.mem_write(self.stack(), struct.pack('>h', sample))
        if entry == 0x2f20:
            self.run(MAIN+0x6be, self.stubs[0x474a])
            self.run(MAIN+0x474a, RETURN)
            result = self.cpu.reg_read(reg.UC_M68K_REG_D0)
        else:
            self.run(MAIN+0x6be, RETURN)
            # Model:264a tests the low byte. Higher bits still contain draw data.
            result = self.cpu.reg_read(reg.UC_M68K_REG_D0) & 0xff
        zone = self.cpu.mem_read(GAME+0x22c, 1)[0]
        game[0x22c] = zone
        require(self.stack() == STACK+4 and self.cpu.mem_read(GAME, len(game)) == game,
                'Unexpected state change in weather helper')
        return 1, limit, zone, result

    def daily_update(self, landmark, month, before, draws):
        """Run from the daily entry through its weather block, stopping before health."""
        self.prepare()
        game = bytearray(0x2d2)
        struct.pack_into('>HBB', game, 0, 1848, month, 1)
        # One supplied wagon and two remaining rest days. This takes the
        # ordinary calendar path while bypassing the separate event roll.
        game[5], game[7] = 4, 2
        game[8] = game[0x240] = 1
        struct.pack_into('>H', game, 0x25e+0x46, 4)
        struct.pack_into('>BBBx4H', game, 0x22c, *before)
        game[0x238] = landmark & 255
        self.cpu.mem_write(GAME, bytes(game))
        start = MODEL+0x214c
        bounds = []
        for sample in draws:
            self.run(start, self.stubs[0x696])
            limit, = struct.unpack('>I', self.cpu.mem_read(self.stack()+4, 4))
            require(0 <= sample < limit, 'Draw outside requested range')
            bounds.append(limit)
            trap = MAIN + (0x6b2 if limit == 2 else 0x6bc)
            self.run(MAIN+0x696, trap)
            self.cpu.mem_write(self.stack(), struct.pack('>h', sample))
            start = trap+2
            if limit == 41:
                self.run(start, self.stubs[0x474a])
                start = MAIN+0x474a
        for divisor in (10, 100):
            self.run(start, self.stubs[0x474a])
            require(self.cpu.reg_read(reg.UC_M68K_REG_D1) == divisor, 'Wrong decay divisor')
            start = MAIN+0x474a
        self.run(start, MODEL+0x2796)
        result = self.cpu.mem_read(GAME, len(game))
        game[3], game[7] = 2, 1
        game[0x22c:0x22f] = result[0x22c:0x22f]
        game[0x230:0x238] = result[0x230:0x238]
        require(result == game, 'Unexpected writes in daily update')
        date = struct.unpack_from('>HBB', result)
        weather = struct.unpack_from('>BBBx4H', result, 0x22c)
        return (*date, *weather, *bounds)

    def event(self, date, event, site, fill):
        self.prepare()
        self.cpu.mem_write(GAME, struct.pack('>HBB', *date))
        self.cpu.mem_write(STACK-128, bytes([fill])*128)
        self.cpu.mem_write(QUEUE, bytes(0x2e8))
        self.put(A5-0x1b4c, 123)
        if site is None:
            # The resource also defines index 6, absent from the local callers.
            self.put(STACK+4, event)
            start, stop = MODEL+0x2f8a, RETURN
        else:
            # Include the caller's two instructions that push the event index.
            start, stop = MODEL+site-4, MODEL+site+4
        self.run(start, self.stubs[0x2130])
        args = struct.unpack('>6I', self.cpu.mem_read(self.stack()+4, 24))
        kind, recipient, route, payload, length, flag = args
        require(length == 6 and STACK-128 <= payload <= STACK-6, 'Wrong event record')
        self.run(MAIN+0x2130, MAIN+0x2342)
        self.put(self.stack(), 450)  # TickCount
        self.run(MAIN+0x2344, MAIN+0x23c4)
        # BlockMove copies the six bytes into the first available queue entry.
        require(self.cpu.reg_read(reg.UC_M68K_REG_A0) == payload
                and self.cpu.reg_read(reg.UC_M68K_REG_A1) == QUEUE+0xae
                and self.cpu.reg_read(reg.UC_M68K_REG_D0) == length, 'Wrong queued message')
        self.cpu.mem_write(QUEUE+0xae, bytes(self.cpu.mem_read(payload, length)))
        self.run(MAIN+0x23c6, stop)
        record = bytes(self.cpu.mem_read(QUEUE+0xae, length))
        require(record == struct.pack('>HBBBB', *date, event, fill),
                'Wrong date, event, or untouched stack byte')
        # Independently give the event field to Message's text selector.
        self.prepare()
        self.put(STACK+8, QUEUE+0xae+4)
        self.put(STACK+20, QUEUE+0x400)
        self.run(MESSAGE+0x14ac, self.stubs[0x5232])
        index, number = struct.unpack('>HH', self.cpu.mem_read(self.stack()+4, 4))
        require((number, index) == (1501, event+1), 'Wrong STR# event text')
        return kind, recipient, route, record, length, flag


def daily_cases(tables):
    """Cross the temperature, precipitation and intensity thresholds in each cell."""
    temperatures = struct.unpack_from('>72b', tables)
    thresholds = struct.unpack_from('>72h', tables, 72)
    for i, (base, threshold) in enumerate(zip(temperatures, thresholds)):
        zone, month = divmod(i, 12)
        clear = (zone, 0, 0, 0, 0, 0, 0)
        rolls = {0, 40}
        if base < 40:
            # The temperature quotient crosses from 1 to 2 at a sum of 40.
            rolls.update((39-base, 40-base))
        for roll in sorted(rolls):
            for tail in ((threshold,), (threshold-1, 2), (threshold-1, 3)):
                yield 3*zone-1, month+1, clear, (1, 0, roll, *tail)

    # Separate event-marked days, forced changes and unchanged days.
    for condition in range(7, 11):
        yield 0, 3, (0, condition | 0x80, 1, 10, 100, 20, 160), ()
        yield 0, 3, (0, condition, 1, 10, 100, 20, 160), (2, 6, 77, 3)
    for condition in range(7):
        yield 0, 3, (0, condition, 1, 10, 100, 20, 160), (0,)

    # Retained daily amounts, a change from snow to rain, and a fresh dry day.
    snow = (0, 5, 1, 0, 160, 0, 160)
    for draws in ((0,), (1, 2, 7, 77, 2), (1, 2, 7, 77, 3), (1, 2, 6, 78)):
        yield -1, 3, snow, draws
    for temperature in (2, 3):
        for amount in (0, 1, 499, 500, 501, 65535):
            yield 0, 3, (0, 0, temperature, 0, 0, 0, amount), (0,)
    yield 0, 3, (0, 0, 3, 65535, 65535, 65535, 65535), (0,)


def compare(resources, host):
    rows, _ = inventory(resources)
    check_evidence(resources, rows)
    model = resources['CODE', 17][1]
    event_row, = [r for r in rows if (r['kind'], r['resource'], r['start']) == ('CODE', 17, 0x2f8a)]
    callers = {model[p-3]: p for p in event_row['direct_calls']}
    require(len(event_row['direct_calls']) == 13 and set(callers) == set(range(14)) - {6}
            and word(resources['STR#', 1501][1], 0) == 14, 'Changed simple event set')

    precipitation, = [r for r in rows if (r['kind'], r['resource'], r['start']) == ('CODE', 17, 0x2d5c)]
    require(precipitation.get('end') == 0x2dbc and precipitation['direct_calls'] == [0x2646]
            and word(model, 0x264a) == 0x4a00, 'Changed precipitation helper or return type')

    # CODE 23 initializes these three adjacent tables in one literal run.
    tables = resources['CODE', 23][1][0xa5c:0xb40]
    mac = Mac(resources, tables)
    cases = list(daily_cases(tables))
    inputs = [' '.join(map(str, struct.unpack('>72b72h12b', tables))), str(len(cases))]
    for landmark, month, before, draws in cases:
        inputs.append(' '.join(map(str, (landmark, month, *before, len(draws), *draws))))
    result = subprocess.run([host.resolve()], input='\n'.join(inputs)+'\n', text=True,
                            stdout=subprocess.PIPE, check=True, timeout=30)
    output = iter(tuple(map(int, line.split())) for line in result.stdout.splitlines())

    snow = {5: set(), 6: set()}
    for case in cases:
        actual = mac.daily_update(*case)
        require(next(output, None) == actual, f'Different daily weather for {case}')
        _, month, before, draws = case
        zone, condition = actual[3:5]
        if before[1] == 0 and len(draws) == 5 and condition in snow:
            snow[condition].add((zone, month))
    require(snow[5] == snow[6] and len(snow[5]) == 35, 'Different ordinary and heavy snow coverage')
    print(f'{len(cases)} daily updates agree. Both snow intensities reached in 35/72 cells.')

    count = 0
    for year in (0, 1847, 1848, 1849, 1850, 1900, 65535):
        for month in range(1, 13):
            for day in range(1, 32):
                require(next(output, None) == mac.next_day(year, month, day),
                        f'Wrong next day from {year}-{month}-{day}')
                count += 1
    print(f'{count} date transitions agree.')

    for entry, limit, name in ((0x2f20, 41, 'temperature'), (0x2d5c, 1000, 'precipitation')):
        count = 0
        for landmark in range(-1, 17):
            for month in range(1, 13):
                for draw in range(limit):
                    actual = mac.weather(entry, landmark, month, draw)
                    require(next(output, None) == actual,
                            f'Wrong {name} for landmark {landmark}, month {month}, draw {draw}')
                    count += 1
        print(f'{count} {name} results, zone writes and draw bounds agree.')

    for date in ((1848, 2, 29), (1849, 12, 31), (1850, 1, 1)):
        for event in range(14):
            for fill in (0, 0x5a, 0xff):
                original = mac.event(date, event, callers.get(event), fill)
                fields = next(output, ())
                require(len(fields) == 10, 'Missing or malformed host event')
                kind, recipient, route, year, month, day, index, detail, length, flag = fields
                record = struct.pack('>HBBBB', year, month, day, index, detail)
                require((kind, recipient, route, record, length, flag) == original,
                        f'Different message for event {event}, {date}, stack fill {fill}')
    require(next(output, None) is None, 'Unexpected host output')
    print('13 callers and one resource-only ID checked on three dates with three stack fills.')
    print('All six payload bytes and the five other arguments agree for all 126 calls.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--host', type=Path, required=True, help='Compiled mac_model_host.cpp')
    args = parser.parse_args()
    fork = args.fork.read_bytes()
    require(hashlib.sha256(fork).hexdigest() == CD_SHA256, 'Unexpected Mac CD resource fork')
    compare(mac_resources(fork), args.host)


if __name__ == '__main__':
    main()
