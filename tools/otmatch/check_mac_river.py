"""Compare Mac river dimensions, crossing choices and outcomes with CODE 17 and 19."""
import argparse
import hashlib
from pathlib import Path
import struct
import subprocess

import unicorn
from unicorn import m68k_const as reg

from check_mac_comparison import mac_resources
from check_mac_model import A5, GAME, MAIN, MODEL, QUEUE, RETURN, STACK, Mac
from check_mac_scopes import CD_SHA256, ROOT, inventory, jump_table, word
from recover_rc import require

RIVER = 0x50000
DIALOG, EVENT = 0x38000, 0x38100


class RiverMac(Mac):
    """Execute the UI callback with one wagon, trapping only OS and display services."""
    def __init__(self, resources):
        init = resources['CODE', 23][1]
        super().__init__(resources, init[0xa5c:0xb40])
        self.cpu.mem_map(RIVER, 0x10000)
        self.cpu.mem_write(RIVER, resources['CODE', 19][1])
        self.cpu.mem_protect(RIVER, 0x10000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        require(init[0xb95:0xba0] == b'\x04foot\0\x04feet', 'Unexpected depth units')
        self.cpu.mem_write(A5-0x198e, init[0xb95:0xba0])
        self.put(A5-0x2ace, GAME)
        self.put(DIALOG, DIALOG+4)
        self.targets = {A5+k: v for k, v in jump_table(resources).items()}
        for stub, (segment, pc) in self.targets.items():
            if segment == 1 and pc in (4, 0x696, 0x2130, 0x474a, 0x5614):
                self.hook(stub, self.dispatch, MAIN+pc)
            if segment == 10 and pc in (0x932, 0x95c, 0x33fc):
                self.hook(stub, self.display, pc)
        for pc in (0x6bc, 0x2342, 0x23c4, 0x561e):
            self.hook(MAIN+pc, self.toolbox)
        for pc in (0xdc, 0xd7e, 0xd86, 0xd8e, 0xd96, 0xd9e):
            self.hook(RIVER+pc, self.toolbox)
        self.hook(RIVER+0x11b0, self.record_difficulty)

    def hook(self, address, fn, arg=None):
        self.cpu.hook_add(unicorn.UC_HOOK_CODE, fn, arg, begin=address, end=address)

    @staticmethod
    def dispatch(cpu, address, size, target):
        cpu.reg_write(reg.UC_M68K_REG_PC, target)

    def display(self, cpu, address, size, service):
        stack = self.stack()
        after, target, item = struct.unpack('>3I', cpu.mem_read(stack, 12))
        if service == 0x33fc:
            self.disabled.append(item)
        else:
            segment, handler = self.targets[target]
            require(segment == 19, 'Non-river dialog requested')
            if service == 0x932:
                self.dialogs.append(handler)
        cpu.reg_write(reg.UC_M68K_REG_A7, stack+4)
        cpu.reg_write(reg.UC_M68K_REG_PC, after)

    def record_difficulty(self, cpu, address, size, arg):
        self.difficulty = cpu.reg_read(reg.UC_M68K_REG_D0)
        if self.difficulty >= 1 << 31:
            self.difficulty -= 1 << 32

    def toolbox(self, cpu, address, size, arg):
        stack = self.stack()
        if address == MAIN+0x6bc:  # Random
            self.bounds.append(cpu.reg_read(reg.UC_M68K_REG_D6) & 0xffff)
            cpu.mem_write(stack, struct.pack('>h', self.sample))
        elif address == MAIN+0x2342:  # TickCount
            self.put(stack, 450)
        elif address == MAIN+0x23c4:  # BlockMove
            src, dst = cpu.reg_read(reg.UC_M68K_REG_A0), cpu.reg_read(reg.UC_M68K_REG_A1)
            length = cpu.reg_read(reg.UC_M68K_REG_D0)
            require(length in (22, 24) and QUEUE <= dst <= QUEUE+0x5d0, 'Unexpected packet')
            cpu.mem_write(dst, bytes(cpu.mem_read(src, length)))
        elif address == MAIN+0x561e:  # NumToString
            text = str(cpu.reg_read(reg.UC_M68K_REG_D0)).encode('ascii')
            cpu.mem_write(cpu.reg_read(reg.UC_M68K_REG_A0), bytes([len(text)])+text)
            stack += 2
        elif address == RIVER+0xdc:  # ParamText
            _, unit, depth, width = struct.unpack('>4I', cpu.mem_read(stack, 16))
            def string(p):
                return bytes(cpu.mem_read(p+1, cpu.mem_read(p, 1)[0])).decode('ascii')
            self.text = string(width), string(depth), string(unit)
            stack += 16
        elif address == RIVER+0xd7e:  # GetMenuHandle
            stack += 2
            self.put(stack, DIALOG)
        else:  # DisableItem
            stack += 6
        cpu.reg_write(reg.UC_M68K_REG_A7, stack)
        cpu.reg_write(reg.UC_M68K_REG_PC, address+2)

    def dimensions(self, landmark, rain):
        self.prepare()
        game = bytearray(0x2d2)
        game[0x238] = landmark & 255
        game[0x22a:0x22c] = bytes([101, 102])
        struct.pack_into('>H', game, 0x230, rain)
        self.cpu.mem_write(GAME, bytes(game))
        self.run(MODEL+0x2c9c, MODEL+0x2cc2)
        actual = self.cpu.mem_read(GAME, len(game))
        game[0x22a:0x22c] = actual[0x22a:0x22c]
        require(actual == game and self.stack() == STACK, 'Unexpected model state change')
        return tuple(actual[0x22a:0x22c])

    def callback(self, entry, event, item=0, active=False):
        self.prepare()
        self.put(STACK+4, DIALOG)
        self.put(STACK+8, EVENT)
        self.put(DIALOG+4+0x14, int(active))
        self.cpu.mem_write(EVENT, struct.pack('>3H', event, 0, item))
        self.cpu.emu_start(RIVER+entry, RETURN, count=2500)
        require(self.cpu.reg_read(reg.UC_M68K_REG_PC) == RETURN and self.stack() == STACK+4,
                'River callback did not return')
        return self.cpu.reg_read(reg.UC_M68K_REG_D0)

    def crossing(self, landmark, rain, item, cash, clothes, incoming, sample):
        depth, width = self.dimensions(landmark, rain)
        self.prepare()
        self.cpu.reg_write(reg.UC_M68K_REG_D7, incoming & 0xffff)
        self.run(RIVER+0x1168, RETURN)
        result = depth, width, self.difficulty
        if not item:
            return result

        # Start the single-wagon dialog, then handle a button click. Cash
        # and clothing belong to the first wagon in the selected party.
        self.cpu.mem_write(GAME+8, bytes([1]))
        self.cpu.mem_write(GAME+0x2b4, struct.pack('>i', cash))
        self.cpu.mem_write(GAME+0x2a6, struct.pack('>h', clothes))
        self.cpu.mem_write(QUEUE, bytes(0x5d0))
        self.put(A5-0x1b4c, 123)
        self.cpu.reg_write(reg.UC_M68K_REG_D7, incoming & 0xffff)
        self.disabled, self.dialogs, self.bounds = [], [], []
        self.text, self.difficulty, self.sample = None, None, sample
        require(self.callback(4, 1) == 0x010c0000+8070, 'Wrong crossing dialog')
        require(self.callback(4, 1, active=True) == 0x010c0000+8070, 'Wrong control setup')
        require(self.callback(4, 2, item) == 1, 'Wrong dialog result')
        expected = str(width), f'{depth / 2:.1f}', 'foot' if depth in (1, 2) else 'feet'
        require(self.text == expected, f'Different Mac width or depth text {self.text}')
        result += (int(3 not in self.disabled), int(4 not in self.disabled))

        if self.dialogs != [0x530, 0xf10]:
            # Invoke the requested alert's setup callback to recover its DITL ID.
            handler, = self.dialogs
            alert = self.callback(handler, 1) - 0x010c0000
            require(8071 <= alert <= 8075 and self.difficulty is None and not self.bounds,
                    'Notice did not stop the crossing')
            return result + (alert,)

        method, outcome, animation = struct.unpack('>3H', self.cpu.mem_read(A5-0x1884, 6))
        require(animation == (outcome if outcome in (1, 2) else 0), 'Unexpected accident animation')
        require(self.difficulty is not None and len(self.bounds) <= 1, 'Unexpected outcome path')
        return result + (0, method, outcome, self.difficulty, self.bounds[0] if self.bounds else 0)


def cases():
    # The model checks precisely four landmarks. Include all other trail
    # indices as controls, especially 9 (selected only by the difficulty helper).
    for landmark in range(-1, 17):
        yield landmark, 25, 0, 0, 0, -700, 0

    for landmark, base in ((0, 2), (1, 2), (8, 40), (11, 12)):
        for rain in range(1501):
            yield landmark, rain, 0, 0, 0, 0, 0
        # Exercise byte truncation separately from ordinary weather inputs.
        wrap = (256 - base) * 25
        for rain in (wrap-1, wrap, wrap+25, 65535):
            yield landmark, rain, 0, 0, 0, 0, 0

        # Synthetic wrap can also reach a shallow ford at the last two
        # rivers. These probes do not establish reachable in-game weather.
        if landmark in (8, 11):
            for sample in (15, 16):
                yield landmark, wrap, 1, 500, 3, 0, sample
        if landmark == 11:
            for sample in (31, 32):
                yield landmark, wrap, 4, 500, 3, 0, sample

        for rain in (0, 24, 25, 74, 75, 99, 100, 599, 600, 1500):
            for choice in (1, 2, 3, 4, 5):
                # Service controls may be unavailable at a particular river.
                if (choice == 3 and landmark in (1, 11)) or (choice == 4 and landmark != 11):
                    continue
                for sample in (0, 4, 5, 9, 10, 15, 16, 39, 40, 99):
                    yield landmark, rain, choice, 500, 3, 0, sample
                if choice in (3, 4):
                    yield landmark, rain, choice, 499, 2, 0, 0

    yield 0, 75, 3, -1, 3, 0, 0
    yield 11, 0, 4, 500, -1, 0, 0

    # The last crossing is at index 11. Vary the incoming signed word
    # across the actual menu, payment, difficulty and decision routines.
    for incoming in (-700, 0, 8, 700):
        for choice in (2, 4):
            for sample in (0, 5, 34, 35):
                yield 11, 25, choice, 500, 3, incoming, sample


def compare(resources, host):
    rows, _ = inventory(resources)
    entries = {(r['resource'], r['start']): r for r in rows if r['kind'] == 'CODE'}
    require(entries[17, 0x2dbc]['direct_calls'] == [0x2cbe]
            and entries[19, 0x330]['direct_calls'] == [0xe8a]
            and entries[19, 0x1168]['direct_calls'] == [0x2d6, 0x338],
            'Changed river calculation callers')
    require(hashlib.sha256(resources['DITL', 8070][1]).hexdigest()
            == 'd545b7c6ab4709c859b5890be708cb22d8cda28f9fd83e136a08c63e50ecbc85',
            'Unexpected crossing dimensions template')
    mac = RiverMac(resources)
    trials = list(cases())
    inputs = ''.join(' '.join(map(str, case)) + '\n' for case in trials)
    host_run = subprocess.run([host.resolve()], input=inputs, text=True, stdout=subprocess.PIPE,
                              check=True, timeout=30)
    lines = host_run.stdout.splitlines()
    require(len(lines) == len(trials), 'Missing or extra host results')
    minima = {}
    clicks = 0
    for case, line in zip(trials, lines):
        expected = mac.crossing(*case)
        actual = tuple(map(int, line.split()))
        require(actual == expected, f'Wrong crossing for {case}: host {actual} vs Mac {expected}')
        landmark, rain, item = case[:3]
        if landmark in (0, 1, 8, 11) and rain <= 1500:
            minima[landmark] = min(expected[0], minima.get(landmark, 255))
        if item:
            clicks += 1
            require(item != 3 or expected[3], 'Ferry was unavailable')
            require(item != 4 or expected[4], 'Guide was unavailable')
            require(item != 1 or expected[5] == 0, 'Shallow warning selected while fording')
    require(minima == {0: 2, 1: 2, 8: 40, 11: 12}, 'Changed minimum river depths')
    print(f'{len(trials)} river checks agree, including {clicks} single-wagon choices.')
    print('Rain 0 through 1500 gives minimum depths of 1.0, 1.0, 20.0 and 6.0 feet.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--host', type=Path, required=True, help='Compiled mac_river_host.cpp')
    args = parser.parse_args()
    fork = args.fork.read_bytes()
    require(hashlib.sha256(fork).hexdigest() == CD_SHA256, 'Unexpected Mac CD resource fork')
    compare(mac_resources(fork), args.host)


if __name__ == '__main__':
    main()
