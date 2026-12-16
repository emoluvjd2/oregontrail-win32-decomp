"""Exercise three Mac callbacks with independently linked C workers.

Only synthetic task and request records enter the emulator. No host
network, disk or Toolbox service is invoked and there is no match credit.
"""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import struct

import unicorn
from unicorn import m68k_const as reg

from check_mac_mpw import read_comparison_object, read_object
from check_mac_mpw_game import GLOBALS, OBJECT, SCOPES
from check_mac_scopes import CD_SHA256, ROOT, jump_table, mac_resources, require
from mac_callback_entries import CONFIG, ENTRIES, MODEL, PACKET, modules as callback_modules
from link_mac_code import data_map, make_jump_table, relocate, symbols


BASE = {1: 0x10000, 3: 0x20000, 9: 0x30000, 17: 0x40000}
APP, CALLER, TASK, GAME, BOX, SP = 0x58000, 0x64000, 0x70104, 0x71000, 0x74000, 0x8f000
RETURN = 0x1ff00
A0, A5, A6, A7, PC = (getattr(reg, 'UC_M68K_REG_' + key)
                      for key in ('A0', 'A5', 'A6', 'A7', 'PC'))


def slot(name):
    return APP + GLOBALS[name][0]


def address(bindings, name):
    segment, offset = bindings[name]
    return BASE[segment] + offset


def link(raw, resources, extra=None):
    """Relocate only the C callers, the saved A5 setup and the three workers."""
    require(sha256(raw).hexdigest() == OBJECT, 'Unexpected application object')
    modules = read_object(raw)
    storage = data_map(modules[len(SCOPES):])
    names = symbols(None)
    table, _, slots = make_jump_table(names)
    require(table == resources['CODE', 0][1], 'Changed jump table')
    stubs = jump_table(resources)
    require(stubs.get(0x08ba) == names['ProcessConfigRequest']
            and stubs.get(0x041a) == names['PGETREQUEST'], 'Wrong Config service slots')
    selected = {n for ent in ENTRIES for n in (ent.worker, ent.caller)}
    selected.add('OpenMaster')
    images = {}
    for module in modules:
        name = module['name']
        if name not in selected:
            continue
        seg, pc = names[name]
        code, _ = relocate(module, seg, pc, names, storage, slots, Counter())
        require(code == resources['CODE', seg][1][pc:pc + len(code)], f'Changed {name}')
        images[BASE[seg] + pc] = code
    require(len(images) == len(selected), 'Incomplete C callback dependencies')
    for ent in ENTRIES:
        require(stubs.get(ent.slot) == names[ent.name] == (ent.segment, ent.start),
                f'Wrong {ent.name} linkage')
        length = 22 if ent == CONFIG else 28
        body = resources['CODE', ent.segment][1][ent.start:ent.start + length]
        require(sha256(body).hexdigest() == ent.digest, f'Changed {ent.name}')
        images[address(names, ent.name)] = body
    if extra is not None:
        # Optional separate object. A module must carry its own symbolic
        # worker call and must match before being run in place of the disc.
        for ent, module in zip(ENTRIES, callback_modules(extra)):
            body, _ = relocate(module, ent.segment, ent.start, names, storage, slots, Counter())
            pc = address(names, ent.name)
            require(body == images[pc], f'Different {ent.name} object')
            images[pc] = body
    return names, images


# Private comparison against real C workers. Only the SDK GetA0 module
# is taken from LAPAsmUtil. It has no imports or data dependencies.
MODEL_SOURCE = '5e4ef029ef229c8aa72cb3fa17317f9e8b0f4e7ff0f8d3d4dd68055ac2b4ae2c'
MODEL_OBJECT = '5e57984d1da3137a4ea9d880639b0b999af0111c712a6419a5c21a9340b655aa'
LAP_OBJECT = '14b6b8acce98bac4a77bc4e79abd8be1da7ef2a416f982fb65da2603e406e8df'


def link_model(names, images, obj, library):
    """Use a separate test image. The installed procedure slots stay the same."""
    require(sha256(obj).hexdigest() == MODEL_OBJECT, 'Wrong C callback object')
    require(sha256(library).hexdigest() == LAP_OBJECT, 'Wrong Apple 802 LAP utility object')
    helpers = [m for m in read_comparison_object(library) if m['name'] == 'GetA0']
    require(len(helpers) == 1 and not helpers[0]['refs'] and not helpers[0]['gaps']
            and not helpers[0]['data'] and len(helpers[0]['content']) == 4, 'Wrong GetA0')
    modules = read_object(obj)
    require(len(modules) == 3 and {m['name'] for m in modules} == {e.name for e in ENTRIES},
            'Incomplete C callback object')
    _, _, slots = make_jump_table(names)
    # A5 still belongs to the interrupted process when GetA0 is called.
    # Resolve a local call in both segments without touching the jump table.
    local = 0x6000
    result = {pc: data for pc, data in images.items()
              if pc not in {address(names, e.name) for e in ENTRIES}}
    for segment in {e.segment for e in ENTRIES}:
        result[BASE[segment] + local] = bytes(helpers[0]['content'])
    for ent in ENTRIES:
        mod = next(m for m in modules if m['name'] == ent.name)
        require(not mod['data'] and not mod['gaps'] and not mod['labels']
                and mod['segment'] == ('Main' if ent.segment == 1 else 'Model')
                and sorted(mod['refs']) == [(10, 0x10, 'GetA0', None), (26, 0x10, ent.worker, None)],
                f'Bad C callback references in {ent.name}')
        body, counts = relocate(mod, ent.segment, ent.start,
                                {**names, 'GetA0': (ent.segment, local)}, {}, slots, Counter())
        require(len(body) == 42 and counts == (Counter(local=1, cross=1) if ent == CONFIG
                                              else Counter(local=2)), 'Wrong C callback linkage')
        result[address(names, ent.name)] = body
    end = 0
    for pc, data in sorted(result.items()):
        require(pc >= end, 'Overlapping callback code')
        end = pc + len(data)
    return result


class Machine:
    def __init__(self, names, images, model=False):
        self.model = model
        self.names = names
        cpu = self.cpu = unicorn.Uc(unicorn.UC_ARCH_M68K, unicorn.UC_MODE_BIG_ENDIAN)
        cpu.ctl_set_cpu_model(reg.UC_CPU_M68K_M68000)
        cpu.mem_map(0, 0x1000, unicorn.UC_PROT_READ)
        cpu.mem_map(0x10000, 0x40000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        cpu.mem_map(0x50000, 0x40000, unicorn.UC_PROT_READ | unicorn.UC_PROT_WRITE)
        # The core prefetches the next instruction after JSR. The two
        # jump slots are intercepted before any instruction executes.
        cpu.mem_protect(APP, 0x1000, unicorn.UC_PROT_READ | unicorn.UC_PROT_EXEC)
        for at, data in images.items():
            cpu.mem_write(at, data)
        self.put(0x904, 'I', APP)
        self.get = cpu.reg_read
        self.set = cpu.reg_write
        self.set(A7, SP)
        self.set(A5, APP)
        self.put(SP, 'I', RETURN)
        self.events = Counter()

    def put(self, at, fmt, *values):
        self.cpu.mem_write(at, struct.pack('>' + fmt, *values))

    def expect(self, at, fmt, *values):
        data = struct.pack('>' + fmt, *values)
        require(self.cpu.mem_read(at, len(data)) == data, f'Wrong synthetic data at {at:#x}')

    def run(self, start, stop):
        """Stop before each simulated Toolbox call. Execute no replacement code."""
        pc = start
        for _ in range(1500):
            if pc == stop:
                return
            stack = self.get(A7)
            if pc == APP + 0x8ba:
                require(self.get(A5) == APP, 'Wrong Config A5')
                self.expect(stack, 'I', address(self.names, CONFIG.name) + (28 if self.model else 14))
                self.events['config dispatch'] += 1
                pc = address(self.names, CONFIG.worker)
            elif pc == BASE[9] + 0x976:
                self.put(stack, 'I', 1000)
                self.events['TickCount'] += 1
                pc += 2
            elif pc == APP + 0x41a:
                self.expect(stack, 'IBxI', BASE[9] + 0x107e, 1, slot('configRequest'))
                self.put(stack + 10, 'H', 0)
                self.set(A7, stack + 10)
                self.events['PGetRequest'] += 1
                pc = BASE[9] + 0x107e
            else:
                require(any(base <= pc < base + 0x10000 for base in BASE.values()),
                        f'Unexpected service at {pc:#x}')
                self.cpu.emu_start(pc, RETURN, count=1)
                pc = self.get(PC)
        raise ValueError(f'Callback failed to reach {stop:#x}')

    def install(self, ent, task):
        if ent == CONFIG:
            # Execute OpenMaster's SetCurrentA5 and store, without
            # entering the surrounding AppleTalk setup.
            self.run(BASE[9] + 0x0e86, BASE[9] + 0x0e90)
            require(slot('configA5') == slot('configRequest') - 4, 'Misplaced saved A5')
            self.expect(slot('configA5'), 'I', APP)
            self.put(slot('configPacket'), 'I', BOX)
            self.run(address(self.names, ent.caller), RETURN)
            request = slot('configRequest')
            self.expect(request + 12, 'I', APP + ent.slot)
            self.expect(request + 34, 'HI', 578, BOX)
            self.expect(request + 44, 'B', 1)
            require(self.events['PGetRequest'] == 1, 'Missing initial listen')
            return request
        # Run just the clock initialization after successful allocation.
        # The saved A5 precedes the VBLTask by one long.
        start = 0x154a if ent == MODEL else 0x161a
        variable = 'modelClock' if ent == MODEL else 'packetClock'
        self.put(slot(variable), 'I', task - 4)
        self.run(BASE[3] + start, BASE[3] + start + 60)
        require(self.get(A0) == task, 'Wrong VInstall argument')
        self.expect(task - 4, 'IIHIHH', APP, 0, 1, APP + ent.slot, 75 if ent == MODEL else 10, 0)
        self.put(task + 10, 'H', 0)
        return task

    def invoke(self, ent, argument, clobber, context):
        # Check the actual register block at the callee boundary. The
        # retrace entries also push A6 and use a zero-sized local frame.
        framed = ent != CONFIG
        regs = [getattr(reg, f'UC_M68K_REG_D{i}') for i in range(2 if framed else 3, 8)]
        regs += [getattr(reg, f'UC_M68K_REG_A{i}') for i in range(2, 7)]
        for i, rid in enumerate(regs):
            self.set(rid, 0x12340000 + i * 101)
        self.set(A5, CALLER + context)
        self.set(A7, SP)
        self.set(A0, argument)
        self.expect(argument - 4, 'I', APP)
        # During the callback the currently active process is different.
        self.put(0x904, 'I', CALLER - context)
        self.put(SP, 'II', RETURN, 0x98765432)
        saved = [self.get(rid) for rid in regs]
        entry = address(self.names, ent.name)
        worker = address(self.names, ent.worker)
        resume = entry + (28 if self.model else 18 if framed else 14)
        self.run(entry, worker)
        if self.model:
            # MPW creates an A6 frame and saves D7 and A4. At the worker
            # boundary its arguments and A5 must still match the disc.
            stack = SP - 20
            expected = [saved[regs.index(reg.UC_M68K_REG_D7)],
                        saved[regs.index(reg.UC_M68K_REG_A4)], saved[-1]]
        else:
            stack = SP - 8 - 4 * (len(regs) + framed)
            expected = saved[:-1] + [SP - 4, saved[-1]] if framed else saved
        require(self.get(A5) == APP and self.get(A7) == stack, 'Wrong worker frame or A5')
        self.expect(stack, 'II', resume, argument)
        self.expect(stack + 8, 'I' * len(expected), *expected)
        self.run(worker, resume)
        require(self.get(A7) == stack + 4, 'Expected C caller cleanup')
        if clobber:
            for rid in ([reg.UC_M68K_REG_D3] if clobber == 'D3' else regs):
                self.set(rid, 0xbadcafe)
        self.run(resume, RETURN)
        require(self.get(A7) == SP + 4 and saved == [self.get(rid) for rid in regs],
                'Callback failed to restore saved state')
        self.expect(SP + 4, 'I', 0x98765432)


def exercise(names, images, ent, active, clobber, model=False, context=0):
    machine = Machine(names, images, model)
    arg = machine.install(ent, TASK + context)
    if ent == MODEL:
        machine.put(slot('game'), 'I', GAME)
        machine.put(slot('dayTicks'), 'B', 12)
    elif ent == PACKET:
        machine.put(slot('deliveryActive'), 'B', active)
        machine.put(slot('outbox'), 'I', BOX)
        machine.put(BOX, 'H', 1)
    else:
        # Unknown command zero copies the complete request and rearms
        # the asynchronous listener. Check the 300-tick expiry boundary.
        machine.put(slot('configLocked'), 'B', 1)
        machine.put(slot('configLockTick'), 'I', 699 if active else 700)
        machine.put(arg + 18, 'I', 0)
        machine.put(arg + 24, 'I', 0x12345678)
        request = machine.cpu.mem_read(arg, 52)
    machine.invoke(ent, arg, clobber, context)
    machine.expect(arg - 4, 'I', APP)
    if ent == CONFIG:
        require(machine.cpu.mem_read(slot('configResponse'), 52) == request, 'Wrong ATP request copy')
        machine.expect(slot('configLocked'), 'B', int(not active))
        require(machine.events == {'config dispatch': 1, 'TickCount': 1, 'PGetRequest': 2},
                'Unexpected asynchronous service calls')
    else:
        machine.expect(arg, 'IHIHH', 0, 1, APP + ent.slot, 75 if ent == MODEL else 10, 0)
        if ent == MODEL:
            machine.expect(slot('dayTicks'), 'B', 12)
        else:
            machine.expect(BOX, 'H', int(not active))
    return bytes(machine.cpu.mem_read(0x50000, 0x30000)), machine.events


def self_test(raw, resources, names):
    """Require independent rejection of wrapper, installer and worker changes."""
    rejected = 0

    def reject(data, ref, extra=None):
        nonlocal rejected
        try:
            link(data, ref, extra)
        except ValueError:
            rejected += 1
        else:
            raise ValueError('Accepted a damaged callback input')

    reject(raw[:-1], resources)
    reject(raw, resources, raw)
    sites = [(9, 0x0e8e), (9, 0x106a), (3, 0x1562), (3, 0x1632)]
    for ent in ENTRIES:
        sites.extend([(ent.segment, ent.start), names[ent.worker]])
    for number, at in sites:
        label, code = resources['CODE', number]
        damaged = bytearray(code)
        damaged[at] ^= 1
        reject(raw, {**resources, ('CODE', number): (label, bytes(damaged))})
    return rejected


def compare_model(raw, resources, obj, library, tests):
    """Compare application memory and services under three interrupted contexts."""
    names, disc = link(raw, resources)
    compiled = link_model(names, disc, obj, library)
    cases = 0
    for ent in ENTRIES:
        for active in ((False,) if ent == MODEL else (False, True)):
            for context in (0, 0x200, 0x800):
                expected = exercise(names, disc, ent, active, False, context=context)
                actual = exercise(names, compiled, ent, active, False, model=True, context=context)
                require(expected == actual, f'Different C callback effects for {ent.name}')
                cases += 1
    require(cases == 15, 'Incomplete C callback checks')
    print(f'{cases} C callback cases agreed on workers, memory and service calls.')
    if tests:
        for bad, sdk in ((obj[:-1], library), (obj, library[:-1])):
            try:
                link_model(names, disc, bad, sdk)
            except ValueError:
                continue
            raise ValueError('Accepted a damaged C model input')
        # These real C workers obey the C calling convention in the cases
        # above. The original wrappers additionally protect D3 against
        # a worker that fails to preserve it. Expose that difference.
        for ent in ENTRIES:
            exercise(names, disc, ent, False, 'D3')
            try:
                exercise(names, compiled, ent, False, 'D3', model=True)
            except ValueError as e:
                if str(e) != 'Callback failed to restore saved state':
                    raise
            else:
                raise ValueError(f'Unexpected D3 protection in C model for {ent.name}')
        try:
            link(raw, resources, obj)
        except ValueError:
            pass
        else:
            raise ValueError('Accepted C models as matching callbacks')
        print('Rejected both damaged inputs and exact credit. Confirmed three D3 differences.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object', type=Path, required=True, help='Pinned helpers.o')
    parser.add_argument('--callbacks-object', type=Path, help='Separate MPW modules for all three wrappers')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--self-test', action='store_true')
    models = parser.add_mutually_exclusive_group()
    models.add_argument('--model-kit', type=Path, help='Compile experimental C callbacks with MPW')
    models.add_argument('--model-object', type=Path, help='Repeat the C comparison with callbacks.o')
    parser.add_argument('--lap-object', type=Path, help='Apple 802 LAP sample LAPAsmUtil.a.o')
    parser.add_argument('--model-dir', type=Path, help='New directory for the compiled C model')
    args = parser.parse_args()
    if bool(args.model_kit or args.model_object) != bool(args.lap_object):
        parser.error('The C comparison needs --lap-object and either --model-kit or --model-object')
    if bool(args.model_kit) != bool(args.model_dir):
        parser.error('Use --model-dir with --model-kit')
    fork = args.fork.read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Unexpected Macintosh resource fork')
    resources = mac_resources(fork)
    raw = args.object.read_bytes()
    extra = args.callbacks_object.read_bytes() if args.callbacks_object else None
    names, images = link(raw, resources, extra)
    for ent in ENTRIES:
        for active in ((False,) if ent == MODEL else (False, True)):
            for clobber in (False, True):
                exercise(names, images, ent, active, clobber)
    print('10 synthetic callback cases passed with seven linked C modules. No match credit.')
    if args.self_test:
        print(f'{self_test(raw, resources, names)} changed inputs rejected.')
    if extra is not None:
        print('All three independent callback modules matched the disc.')
    if args.lap_object:
        source = (ROOT/'src/otmac/experimental/callbacks.c').read_bytes().replace(b'\r\n', b'\n')
        require(sha256(source).hexdigest() == MODEL_SOURCE, 'Wrong C callback source')
        library = args.lap_object.read_bytes()
        if args.model_kit:
            from mac_mpw_guest import compile_unit
            args.model_dir.mkdir(parents=True)
            obj = compile_unit(args.model_dir, args.model_kit, 'callbacks', source, MODEL_SOURCE, 390)
        else:
            obj = args.model_object.read_bytes()
        compare_model(raw, resources, obj, library, args.self_test)
        if args.model_kit:
            (args.model_dir/'callbacks.o').write_bytes(obj)


if __name__ == '__main__':
    main()
