"""Check symbol resolution and linked Mac resources with Apple MPW Link.

Runs the Apple tools in an isolated guest. Never supplies the disc image.
"""
import argparse
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile


LINK = {
    'Link.data': '08b81a717610c1011d4f5206da366aadab4b84deaae411e2fb55d125022abb06',
    'Link.rsrc': '8c727f5c7352c4a5f675e9385054f82ac69f8df3c8e55c37b3077cf52d610cb0',
    'mps-link': '5a2ec42708880e85a8ed274e0ed2df705df92f3934acb0e8a9c9a0233aeca4b1',
}
LIB = {
    'Lib.data': 'deb7009c54157fd0d7a6470ccf97294e5f056133495e292e6cbb7646f2d8fec1',
    'Lib.rsrc': '1851d9edaa91124422c2438940fcedb1a6800d4de983a19a46a9160f0294c315',
}
BASE = ('game.o', 'palette.o', 'pixel.o', 'Runtime.o', 'Interface.o')
MODELS = ('strings.o', 'pixels.o', 'callbacks.o', 'LAP.o')
# Use an ordinary test resource to compare a procedure and its own
# constants. Apple Link reserves CODE for applications with a loader.
DECODERS = {'Fields': 'UNPACKFIELDS', 'Indices': 'EXPANDPALETTEINDICES'}
# Page and Index link directly. Picture requires Apple Lib to separate
# the two image definitions from the original code and references.
CONTROL_LINKS = {
    'Page': (8, 'PAGECDEF', ('controls.o', 'Runtime310.o', 'Interface310.o')),
    'Picture': (10, 'ICONPUSHBUTTON', ('procedures.o', 'images.o', 'CInterface310.o',
                                      'Runtime310.o', 'Interface310.o')),
    'Index': (14, 'INDEXCDEF', ('controls.o', 'CInterface310.o', 'Runtime310.o', 'Interface310.o')),
}


def check(ok, message):
    if not ok:
        raise ValueError(message)


def guest(pins, routines):
    """Use the same private filesystem, network namespace and limits as MPW C."""
    import runpy

    check(sys.platform == 'linux' and os.getpid() == 1 and os.getuid() == 0,
          'Expected disposable MPW namespace')
    check(not Path('/proc/net/route').read_text().splitlines()[1:], 'Unexpected network route')
    isolate = runpy.run_path('mac_mpw_guest.py')['isolate']
    files = {name: Path(name).read_bytes() for name in pins}
    check(all(sha256(data).hexdigest() == pins[name] for name, data in files.items()),
          'Changed Apple Link inputs')
    root = Path('guest')
    root.mkdir()
    subprocess.run(['mount', '-t', 'tmpfs', '-o', 'mode=755,size=64m,nosuid,nodev',
                    'tmpfs', 'guest'], check=True)

    def put(name, data, mode=0o444):
        path = root/name
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(data)
        path.chmod(mode)

    put('mps', files['mps-link'], 0o555)
    programs = [('Link', b'MPSTMPS '), ('ToolServer', b'APPLMPSX')]
    if 'Lib.rsrc' in files:
        programs.append(('Lib', b'MPSTMPS '))
    for name, info in programs:
        put('MPW/'+name, files.get(name+'.data', b''))
        put('MPW/RESOURCE.FRK/'+name, files[name+'.rsrc'])
        put('MPW/FINDER.DAT/'+name, info+bytes(8))
    # The exact callbacks belong to both links. Only the experimental
    # fallback needs the C wrappers and their SDK helper in LAP.o.
    base = BASE + (('entries.o',) if 'entries.o' in files else ())
    modes = {'matching': base}
    if routines:
        # Keep the C models and their global data definitions in a
        # separate link. Asm loads the C arrays relative to the PC.
        objects = dict.fromkeys(f for _, group in routines.values() for f in group)
        modes['matching'] = tuple(name for name in base if name != 'pixel.o') + tuple(objects)
        modes.update({entry: group for entry, (_, group) in routines.items()})
    if 'pixels.o' in files:
        models = tuple(name for name in MODELS if name in files)
        # The model also defines the two Main tables. With Lib, give
        # Link the five procedures and resolve their imports from pixel.o.
        # Otherwise the model owns the tables in this second link only.
        if 'Lib.rsrc' in files:
            modes['experimental'] = base + ('decoders.o', *models[1:])
            modes.update({name: ('decoders.o', 'tables.o') for name in DECODERS})
        else:
            modes['experimental'] = tuple(k for k in base if k != 'pixel.o') + models
    if 'layout.o' in files:
        modes['allocation'] = ('layout.o', 'Runtime.o', 'Interface.o')
        modes['initialized'] = ('layout.o', 'game.o', 'palette.o', 'Runtime.o', 'Interface.o')
    if 'controls.o' in files:
        modes.update({mode: row[2] for mode, row in CONTROL_LINKS.items()
                      if mode != 'Picture' or 'Lib.rsrc' in files})
    for name in files:
        if name.endswith('.o'):
            put('work/'+name, files[name])
            put('work/FINDER.DAT/'+name, b'OBJ MPS '+bytes(8))
    for name in ('tmp', 'work', 'work/FINDER.DAT', 'work/RESOURCE.FRK'):
        (root/name).mkdir(exist_ok=True)
        os.chown(root/name, 65534, 65534)
    env = dict(PATH='', HOME='/work', MPW='/MPW', TMPDIR='/tmp', GOMAXPROCS='2', LANG='C')
    def extract(source, symbols, target, size, digest):
        # Remove only data definitions. Apple Lib retains the compiled
        # procedures and all symbolic references to the named arrays.
        result = subprocess.run(
            ['/mps', 'FS:MPW:Lib', '-dm', symbols, '-o', target, source],
            env=env, preexec_fn=isolate, stdin=subprocess.DEVNULL,
            capture_output=True, check=True, timeout=30)
        output = root/'work'/target
        check(not result.stderr and not result.stdout and output.is_file()
              and not output.is_symlink() and output.stat().st_size == size,
              f'Unexpected Apple Lib extraction from {source}')
        body = output.read_bytes()
        check(sha256(body).hexdigest() == digest, f'Unexpected Apple Lib output {target}')
        Path(target).write_bytes(body)

    if 'Picture' in modes:
        extract('controls.o', 'buttonUp,buttonDown', 'procedures.o', 3970,
                '417ba3fbe5d20958ef85382a46808d117916ad60dd415228366d0e3ddf0a31e3')
    if 'tables.o' in files:
        extract('strings.o', 'indexContinuation,unpackTables', 'decoders.o', 984,
                'b78854e27250e420663c4da37cbf7a2bdfc37c8bbf008cd8ae3022001d055433')
    for mode, objects in modes.items():
        # -f coalesces tentative definitions with their initialized providers.
        # Use it in both probes so the only difference is the game objects.
        probe = mode in ('allocation', 'initialized')
        if mode in DECODERS or mode in routines:
            segment, entry = ('Main', DECODERS[mode]) if mode in DECODERS else (routines[mode][0], mode)
            flags = ['-rt', 'TEST=1', '-m', entry, '-d', '-sg', segment]
        elif mode in CONTROL_LINKS:
            number, entry, _ = CONTROL_LINKS[mode]
            flags = ['-rt', f'CDEF={number}', '-m', entry, '-d', '-sg', mode]
        else:
            flags = ['-t', 'APPL', '-c', 'Prbe', '-msg', 'multiple']
            if probe:
                flags.append('-f')
        result = subprocess.run(
            ['/mps', 'FS:MPW:Link', *flags, '-map', '-o', mode, *objects],
            env=env, preexec_fn=isolate, stdin=subprocess.DEVNULL,
            capture_output=True, check=True, timeout=30)
        # mps can return zero even when Link reports errors. Check both
        # the processed file list and the complete diagnostic stream.
        loaded = re.findall(rb'File:\s+\d+ "([^"]+)"', result.stdout)
        check(loaded == [s.encode('ascii') for s in objects], 'Incomplete Link input map')
        if probe or mode in CONTROL_LINKS or mode in DECODERS or mode in routines:
            # The diagnostic entry point is deliberately first. No game
            # procedure should enter the small program used to test A5.
            warnings = [] if mode != 'initialized' else [
                '### While reading file "game.o"',
                '### FS:MPW:Link: Warning: Duplicate symbol definition, ignored. (Error 21) main',
                '#   defined in file: "layout.o"']
            check(result.stderr.decode('ascii').splitlines() == warnings,
                  f'Unexpected Apple Link diagnostics for {mode}')
            dump = root/'work'/(mode+'.rdump')
            check(dump.is_file() and not dump.is_symlink() and dump.stat().st_size < 100000,
                  'Invalid Link output')
            Path(mode+'.map').write_bytes(result.stdout)
            Path(mode+'.rdump').write_bytes(dump.read_bytes())
        else:
            Path(mode+'.log').write_bytes(result.stderr)
            # When all imports resolve, mps returns an APPL resource dump.
            # Keep this diagnostic link in the temporary guest workspace.
            dump = root/'work'/(mode+'.rdump')
            if dump.is_file() and dump.stat().st_size:
                check(not dump.is_symlink() and dump.stat().st_size < 2 << 20,
                      'Invalid application dump')
                Path(mode+'.map').write_bytes(result.stdout)
                Path(mode+'.rdump').write_bytes(dump.read_bytes())


def diagnostics(text, lap=False, *, complete=False):
    lines = text.splitlines()
    if lap:
        # Both SDK objects define A5Swap. Runtime.o is deliberately first.
        check(lines[:3] == ['### While reading file "LAP.o"',
                            '### FS:MPW:Link: Warning: Duplicate symbol definition, ignored. (Error 21) A5Swap',
                            '#   defined in file: "Runtime.o"'], 'Unexpected SDK duplicate handling')
        lines = lines[3:]
    if complete:
        check(not lines, 'Unexpected diagnostic on a complete link')
        return set()
    check(lines and lines[-1] == '### FS:MPW:Link: Errors prevented normal completion.',
          'Expected an incomplete link')
    lines.pop()
    check(lines and len(lines) % 2 == 0, 'Incomplete diagnostic pair')
    pairs = set()
    for message, source in zip(lines[::2], lines[1::2]):
        name = re.fullmatch(r'### FS:MPW:Link: Error: Undefined entry, name: \(Error 28\) "([^"]+)"', message)
        caller = re.fullmatch(r'  Referenced from: (\S+) in file: game\.o', source)
        check(name and caller, f'Unexpected Link diagnostic {message}')
        pairs.add((name[1], caller[1]))
    check(len(pairs)*2 == len(lines), 'Duplicate Link diagnostic')
    return pairs


def layout_source(records):
    """Keep all globals live, without contributing any initial values."""
    lines = ['#include <Types.h>', '#include <Quickdraw.h>']
    for name, _, length, _ in records:
        lines.append(f'unsigned char {name}[{length}];')
    # Each function must stay below MPW C's limit on global references.
    blocks = range(0, len(records), 100)
    for first in blocks:
        lines += [f'static int block{first}(void)', '{', '    int total = 0;']
        for name, *_ in records[first:first+100]:
            lines.append(f'    total += {name}[0];')
        lines += ['    return total;', '}']
    # Referencing QuickDraw selects the same runtime storage as the game.
    lines += ['int main(void)', '{', '    int total = qd.randSeed;']
    lines.extend(f'    total += block{first}();' for first in blocks)
    lines += ['    return total;', '}']
    return ('\n'.join(lines)+'\n').encode('ascii')


def verify_layout(text, records, initialized):
    from check_mac_runtime import A5_SIZE

    head = f'Segment "%GlobalData" size=${A5_SIZE:04X}'
    lines = text.splitlines()
    check(lines.count(head) == 1, 'Incomplete Apple Link A5 map')
    start = lines.index(head) + 1
    owner = None
    # The C compiler emits the symbols in reverse declaration order.
    for i, (name, offset, size, provider) in enumerate(reversed(records)):
        check(start+i < len(lines), 'Truncated A5 map')
        entry = re.fullmatch(r'\s+(\w+)\s+-\$([0-9A-F]+)\(A5\)\s+size=\$([0-9A-F]+)'
                             r'\s+extern\s*(hasContents)?\s*(?:file="([^"]+)")?\s*',
                             lines[start+i])
        if entry and entry[5]:
            owner = entry[5]
        check(entry and entry[1] == name and -int(entry[2], 16) == offset
              and int(entry[3], 16) == ((size+1) & ~1)
              and bool(entry[4]) == (initialized and provider is not None)
              and (not initialized or not provider or owner == provider),
              f'Apple Link layout mismatch for {name}')
    check(start+len(records) < len(lines) and 'file="Runtime.o"' in lines[start+len(records)],
          'Expected runtime globals immediately after application data')


def layout_records(game, palette):
    from check_mac_a5 import FIELDS
    from check_mac_mpw import read_object
    from check_mac_mpw_game import GLOBALS

    symbols = {**GLOBALS, **{k: v[:2] for k, v in FIELDS.items()}}
    modules = {}
    for provider, obj in [('game.o', game), ('palette.o', palette)]:
        for m in read_object(obj):
            if m['data']:
                name = m['name']
                check(name not in modules and m['module_flags'] == 9
                      and len(m['content']) in (0, m['data_size']) and not m['refs'],
                      f'Unexpected common definition for {name}')
                modules[name] = m['data_size'], provider if m['content'] else None
    check(modules.keys() == symbols.keys(), 'Incomplete allocation inputs')
    return [(name, symbols[name][0], *modules[name])
            for name in sorted(symbols, key=symbols.get, reverse=True)]


def read_resource(dump, kind, number, name, attributes='purgeable'):
    """Read only hex columns of the requested resource from an mps dump."""
    lines = dump.splitlines()
    tag = f'data \'{kind}\' ({number}, "{name}", {attributes}) {{'
    check(lines.count(tag) == 1, f'Expected one Apple Link {kind} {number}')
    data = bytearray()
    for line in lines[lines.index(tag)+1:]:
        if line == '};':
            return bytes(data)
        match = re.fullmatch(r'\s*\$"([A-F0-9 ]+)"\s+/\*.*\*/\s*', line)
        check(match, 'Invalid Apple Link resource dump')
        data.extend(bytes.fromhex(match[1]))
    raise ValueError('Unterminated Apple Link resource')


def verify_program(work, mode, ledger):
    """Check a resolved diagnostic link against its own map and the expected entry names.

    Apple Link may choose new segment numbers and a different allocation
    order. Its map and jump table must still account for every segment.
    """
    from check_mac_runtime import A5_SIZE

    dump = (work/(mode+'.rdump')).read_text(encoding='mac_roman')
    text = (work/(mode+'.map')).read_text(encoding='mac_roman')
    rows = re.findall(r'^Segment "([^"]+)" size=\$([0-9A-F]+) rsrcid=(\d+) '
                      r'JTindex=\$([0-9A-F]+) #JTEnts=\$([0-9A-F]+)$', text, re.M)
    names = {s['number']: s['name'] for s in ledger['segments']}
    check(len(rows) == len(names) and {r[0] for r in rows} == set(names.values())
          and len(re.findall(r'^data ', dump, re.M)) == len(names)+1, 'Wrong linked segments')
    # The standalone C models can supply entries missing from the
    # matching link. Require all of these and every verified game symbol.
    expected = {(s['name'], f['name']) for s in ledger['segments'] for f in s['functions']}
    expected.update((names[f['number']], f['name']) for f in ledger['missing_bodies'])
    section = ''
    for line in text.splitlines():
        if line.startswith('Segment "'):
            section = line.split('"')[1]
        elif match := re.match(r'^    (\w+) +\$[0-9A-F]+ +size=', line):
            expected.discard((section, match[1]))
    check(not expected, f'Missing linked procedures in {mode}')

    table = read_resource(dump, 'CODE', 0, '')
    world, = re.findall(r'^Segment "%GlobalData" size=\$([0-9A-F]+)$', text, re.M)
    globals_size = int(world, 16)
    check(len(table) >= 24, 'Missing Apple Link jump table')
    above, below, size, base = struct.unpack_from('>4I', table)
    check(base == 32 and above == base+size and below == ((globals_size+3) & ~3)
          and size == len(table)-16 and size % 8 == 0, 'Invalid Apple Link A5 reservation')
    # With the matching inputs, Link chooses a different order but the
    # same amount of code, global storage and jump table space. The size
    # of the compressed initializer also depends on allocation order.
    if mode == 'matching':
        check(globals_size == A5_SIZE and len(table) == ledger['jump_table']['size'],
              'Wrong native storage or jump table size')
    sizes = {s['name']: s['size'] for s in ledger['segments']}
    cursor = 0
    for number, (name, length, resource, first, count) in enumerate(rows, 1):
        length, count = int(length, 16), int(count, 16)
        check(int(resource) == number and int(first, 16) == cursor and cursor+8*count <= size,
              f'Inconsistent jump table for {name}')
        attrs = 'locked, preload' if number == 1 else 'purgeable'
        image = read_resource(dump, 'CODE', number, name, attrs)
        check(len(image) >= 4 and struct.unpack_from('>2H', image) == (cursor, count),
              f'Incorrect segment header for {name}')
        if name == '%A5Init':
            # Link appends compressed globals after the initializer code.
            header = length+4
            check(len(image) >= header+28 and image[-8:] == struct.pack('>I4s', header, b'mpwd')
                  and struct.unpack_from('>3I', image, header) == (globals_size, 0x10000, 20),
                  'Wrong linked initializer')
        else:
            check(len(image) == length+4 and (mode != 'matching' or len(image) == sizes[name]),
                  f'Incorrect linked size of {name}')
        for _ in range(count):
            pc, push, segment, load = struct.unpack_from('>4H', table, 16+cursor)
            check(pc % 2 == 0 and pc < length and (push, segment, load) == (0x3f3c, number, 0xa9f0),
                  f'Incorrect jump target for {name}')
            cursor += 8
    check(cursor == size, 'Unassigned Apple Link jump slots')
    print(f'Apple Link resolved the {mode} objects, {len(rows)} segments and {size//8} jump slots.')


def check_program(work, mode, ledger, expected, lap=False):
    """Demand either a complete image or the exact predicted failure."""
    log = (work/(mode+'.log')).read_text(encoding='ascii')
    observed = diagnostics(log, lap=lap, complete=not expected)
    check(observed == expected, f'Apple Link and the {mode} call graph disagree')
    if expected:
        check(not (work/(mode+'.rdump')).exists(), 'Unexpected incomplete application image')
    else:
        verify_program(work, mode, ledger)


def verify_header(table, segment, number):
    """The initializer has one entry, last in each program's jump table."""
    from check_mac_runtime import A5_SIZE

    check(len(table) >= 24 and len(segment) >= 4, 'Missing initializer or jump table')
    above, below, size, base = struct.unpack_from('>4I', table)
    check(size % 8 == 0 and size == len(table)-16 and above == base+size
          and base == 32 and below == ((A5_SIZE+3) & ~3), 'Wrong Apple Link A5 reservation')
    entries = list(struct.iter_unpack('>4H', table[16:]))
    check([i for i, e in enumerate(entries) if e[2] == number] == [len(entries)-1]
          and entries[-1] == (0, 0x3f3c, number, 0xa9f0)
          and struct.unpack_from('>HH', segment) == (size-8, 1),
          'Initializer and jump table disagree')


def verify_initializer(work, build, records):
    from check_mac_mpw import unpack_globals

    expected = (build/'runtime/CODE-23-complete.bin').read_bytes()
    verify_header((build/'code/CODE-00.bin').read_bytes(), expected, 23)
    unpack_globals(expected)
    for mode in ('allocation', 'initialized'):
        populated = mode == 'initialized'
        verify_layout((work/(mode+'.map')).read_text(encoding='mac_roman'), records, populated)
        dump = (work/(mode+'.rdump')).read_text(encoding='mac_roman')
        table = read_resource(dump, 'CODE', 0, '')
        init = read_resource(dump, 'CODE', 2, '%A5Init')
        verify_header(table, init, 2)
        if populated:
            check(init[4:] == expected[4:], 'Apple Link initializer differs from CODE 23')
        else:
            # Without the game objects only the SDK contributes initial values.
            check(len(init) == 580 and init[4:0x1b2] == expected[4:0x1b2],
                  'Unexpected result without application values')
    count = sum(provider is not None for *_, provider in records)
    print(f'Apple Link verified {len(records)} global addresses, {count} initial values '
          f'and {len(expected)-4:,} initializer bytes. Both jump tables checked separately.')


def prepare_routines(work, pins, filenames):
    """Give each Asm entry a separate Apple Link test with its own dependencies."""
    from check_mac_mpw import read_object, segment_constants
    from mac_routines import modules, TABLES

    objects = {name: (work/path).read_bytes() for name, path in filenames.items()}
    procedures = modules(objects)
    owner = {m['name']: filenames[name] for name, raw in objects.items()
             for m in read_object(raw, assembler=True)}
    # MPW C emits these arrays as global data. Group the complete
    # initializers by destination segment so Link can resolve each LEA.
    arrays = read_object((work/'pixel.o').read_bytes())
    constants = {}
    for segment in sorted({m['segment'] for m in procedures}):
        labels = {TABLES[m['name']] for m in procedures
                  if m['segment'] == segment and m['name'] in TABLES}
        if labels:
            filename = segment + 'Data.o'
            data = segment_constants(segment, [m for m in arrays if m['name'] in labels])
            (work/filename).write_bytes(data)
            pins[filename] = sha256(data).hexdigest()
            constants[segment] = filename
    tests = {}
    for module in procedures:
        name, segment = module['name'], module['segment']
        inputs = (owner[name], constants[segment]) if name in TABLES else (owner[name],)
        tests[name] = segment, inputs
    return tests


def verify_routines(work, ledger, routines):
    """Compare whole Apple Link resources with the verified procedure and table extents."""
    from mac_routines import SCOPES, TABLES

    scopes = {name: (number, start) for name, number, start in SCOPES}
    check(scopes.keys() == routines.keys(), 'Missing Apple Link routine')
    for name, (segment, _) in routines.items():
        number, start = scopes[name]
        record, = (s for s in ledger['segments'] if s['number'] == number)
        function, = (f for f in record['functions'] if f['name'] == name)
        check(record['name'] == segment and function['verified'], f'Unverified {name}')
        dump = (work/(name+'.rdump')).read_text(encoding='mac_roman')
        native = read_resource(dump, 'TEST', 1, segment)
        parts = [function]
        if name in TABLES:
            table, = (t for t in record['tables'] if t['name'] == TABLES[name])
            parts.append(table)
        # Check each boundary independently. The table must start exactly
        # where the code ends and the linker must leave no trailing bytes.
        pos = 0
        for part in parts:
            end = pos + part['size']
            check(part['start'] == start + pos and part['end'] == start + end
                  and sha256(native[pos:end]).hexdigest() == part['sha256'],
                  f'Apple Link differs on {part["name"]}')
            pos = end
        check(pos == len(native), f'Wrong Apple Link size for {name}')
        print(f'Apple Link verified {" and ".join(p["name"] for p in parts)}, {pos:,} bytes.')


def run(build, kit, libraries, animator, layout_kit, callbacks=None, routines_dir=None):
    from check_mac_a5 import DATA_OBJECT
    from check_mac_mpw import OBJECTS, read_object, segment_constants
    from check_mac_mpw_game import OBJECT
    from mac_mpw_guest import KIT, remove_work_directory
    import mac_pixel_tables

    game, = build.glob('mpw-*/helpers.o')
    inputs = {name: (kit/name, pin) for name, pin in LINK.items()}
    inputs.update({
        'ToolServer.rsrc': (kit/'ToolServer.rsrc', KIT['ToolServer.rsrc']),
        'game.o': (game, OBJECT),
        'palette.o': (build/'runtime/application_data.o', DATA_OBJECT),
        'pixel.o': (build/'pixel_tables.o', mac_pixel_tables.OBJECT),
        'Runtime.o': (libraries/'Runtime323.o', OBJECTS['Runtime323.o']),
        'Interface.o': (libraries/'Interface323.o', OBJECTS['Interface323.o']),
    })
    controls = build/'controls/controls.o'
    if (controls.parent.is_dir() or animator) and any((kit/name).exists() for name in LIB):
        inputs.update({name: (kit/name, pin) for name, pin in LIB.items()})
    if controls.parent.is_dir():
        import check_mac_controls
        from check_mac_runtime import CONTROL_OBJECTS
        inputs['controls.o'] = (controls, check_mac_controls.OBJECT)
        inputs.update({name: (libraries/name, pin) for name, pin in CONTROL_OBJECTS.items()})
    if callbacks is not None:
        import mac_callback_entries
        inputs['entries.o'] = (callbacks, mac_callback_entries.OBJECT)
    routine_files = {}
    if routines_dir is not None:
        import mac_routines
        for name, pin in mac_routines.OBJECTS.items():
            # Apple Lib preserves the input filename in its output.
            # Keep strings.o for the historic C comparison object.
            filename = 'pascal.o' if name == 'strings.o' else name
            inputs[filename] = (routines_dir/name, pin)
            routine_files[name] = filename
    if animator:
        import check_mac_main_c
        import check_mac_animator_c
        inputs.update({
            'strings.o': (build/'unpack/main_helpers.o', check_mac_main_c.OBJECT),
            'pixels.o': (animator, check_mac_animator_c.OBJECT),
        })
        if callbacks is None:
            from check_mac_callbacks import LAP_OBJECT, MODEL_OBJECT
            inputs['callbacks.o'] = (build/'callbacks/callbacks.o', MODEL_OBJECT)
            inputs['LAP.o'] = (libraries/'LAPAsmUtil.a.o', LAP_OBJECT)

    work = Path(tempfile.mkdtemp(dir=build, prefix='apple-link-')).resolve()
    try:
        pins = {}
        for name, (path, pin) in inputs.items():
            data = path.read_bytes()
            check(sha256(data).hexdigest() == pin, f'Unexpected {name}')
            if name == 'entries.o':
                mac_callback_entries.modules(data)
            (work/name).write_bytes(data)
            pins[name] = pin
        ledger = json.loads((build/'code/link.json').read_text(encoding='utf-8'))
        check(ledger['verified'] and ledger['runtime'] and ledger['object_sha256'] == OBJECT
              and ledger['data_object_sha256'] == DATA_OBJECT
              and ledger['table_object_sha256'] == mac_pixel_tables.OBJECT
              and ledger.get('callback_object_sha256') == pins.get('entries.o'), 'Wrong link map')
        check(ledger.get('routine_objects', {}) == {name: pins[f] for name, f in routine_files.items()},
              'Wrong routine objects in link map')
        routines = prepare_routines(work, pins, routine_files) if routine_files else {}
        if 'Lib.rsrc' in pins and animator:
            # Supply the constants from the independent production unit.
            arrays = [m for m in read_object((work/'pixel.o').read_bytes())
                      if m['name'] in ('indexContinuation', 'unpackTables')]
            tables = segment_constants('Main', arrays)
            pins['tables.o'] = '6568de27ce9ac9690d1e0fbc5ee2c86773ecf79ee73a0fbe43565602e14136ec'
            (work/'tables.o').write_bytes(tables)
        if 'Lib.rsrc' in pins and 'controls.o' in pins:
            images = check_mac_controls.picture_storage((work/'controls.o').read_bytes())
            pins['images.o'] = sha256(images).hexdigest()
            (work/'images.o').write_bytes(images)
        if layout_kit:
            from mac_mpw_guest import compile_unit
            records = layout_records((work/'game.o').read_bytes(), (work/'palette.o').read_bytes())
            source = layout_source(records)
            source_pin = '98b33e210d9d9add328306685f8e346b45fdf9fd904e49737f7b2c1c66d2b211'
            layout = compile_unit(work, layout_kit, 'layout', source, source_pin, 25418)
            pins['layout.o'] = '8dc2d0bc084d9250b0d08db7067788d5a14458807500c78ff880269b17be4b27'
            (work/'layout.o').write_bytes(layout)
        shutil.copyfile(Path(__file__).with_name('mac_mpw_guest.py'), work/'mac_mpw_guest.py')
        shutil.copyfile(__file__, work/'link.py')
        (work/'launch.py').write_text(
            f"import runpy\nrunpy.run_path('link.py')['guest']({pins!r}, {routines!r})\n", encoding='ascii')
        command = ['/usr/bin/env', '-i', 'PATH=/usr/bin:/bin:/usr/sbin:/sbin', 'LANG=C',
                   '/usr/bin/unshare', '--mount', '--propagation', 'private', '--net',
                   '--pid', '--fork', '/usr/bin/python3', '-I', '-B', 'launch.py']
        if os.name == 'nt':
            command = ['wsl.exe', '--exec', *command]
        subprocess.run(command, cwd=work, check=True, timeout=180)
        unresolved = {r['name']: r['references'] for r in ledger['missing_bodies']}
        check(len(unresolved) == len(ledger['missing_bodies']), 'Duplicate missing symbol')
        calls = Counter((symbol, m['name']) for m in read_object((work/'game.o').read_bytes())
                        for _, _, symbol, _ in m['refs'] if symbol in unresolved)
        references = Counter()
        for (symbol, _), count in calls.items():
            references[symbol] += count
        check(references == unresolved, 'Wrong number of unresolved references')
        check_program(work, 'matching', ledger, set(calls))
        if calls:
            print(f'Apple Link confirmed {len(references)} missing entries from {len(calls)} '
                  f'caller pairs and {sum(calls.values())} object references.')
        if routines:
            verify_routines(work, ledger, routines)
        if animator:
            provided = {m['name'] for name in MODELS[:3] if name in pins
                        for m in read_object((work/name).read_bytes()) if not m['data']}
            remaining = {pair for pair in calls if pair[0] not in provided}
            check_program(work, 'experimental', ledger, remaining, lap='LAP.o' in pins)
            if remaining:
                print('Experimental link still lacks ' + ', '.join(sorted({n for n, _ in remaining})))
        if layout_kit:
            verify_initializer(work, build, records)
        def procedures(filename):
            # Lib may renumber dictionary IDs, but the code, references
            # and all other record attributes must survive.
            return [{k: v for k, v in m.items() if k != 'dictionary_id'}
                    for m in read_object((work/filename).read_bytes()) if not m['data']]

        if 'tables.o' in pins:
            check(procedures('strings.o') == procedures('decoders.o'), 'Changed Main code')
            code, offsets = check_mac_main_c.assemble((work/'strings.o').read_bytes())
            for label, symbol in DECODERS.items():
                start = offsets[symbol]
                end = min((pos for pos in offsets.values() if pos > start), default=len(code))
                dump = (work/(label+'.rdump')).read_text(encoding='mac_roman')
                native = read_resource(dump, 'TEST', 1, 'Main')
                check(native == code[start:end], f'Apple Link differs on {symbol}')
                print(f'Apple Link verified the C model of {symbol} with its table, {len(native)} bytes.')
        if 'controls.o' in pins:
            if 'images.o' in pins:
                check(procedures('controls.o') == procedures('procedures.o'), 'Changed control code')
            for name, (number, _, _) in CONTROL_LINKS.items():
                if name == 'Picture' and 'images.o' not in pins:
                    print('Picture comparison skipped. Supply both Apple Lib forks to enable it.')
                    continue
                dump = (work/(name+'.rdump')).read_text(encoding='mac_roman')
                native = read_resource(dump, 'CDEF', number, name)
                filename = f'CDEF-{number}.bin'
                prefix = (build/'controls'/filename).read_bytes()
                tail = (build/'runtime'/filename).read_bytes()
                check(native == prefix+tail, f'Apple Link differs on CDEF {number}')
                print(f'Apple Link verified {name} (CDEF {number}), {len(native):,} bytes.')
        print('Apple Link checks only. No application saved or match credit added.')
    finally:
        remove_work_directory(work)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True, help='MPW kit build directory')
    parser.add_argument('--kit', type=Path, required=True, help='Offline MPW Link kit')
    parser.add_argument('--runtime-dir', type=Path, required=True)
    parser.add_argument('--callbacks-object', type=Path, help='Use the verified MPW callback object')
    parser.add_argument('--routines-dir', type=Path, help='Use the assembled Macintosh routines from this build')
    parser.add_argument('--animator-object', type=Path, help='Also compare the experimental C models')
    parser.add_argument('--layout-kit', type=Path, help='Test global allocation and initialization with MPW C')
    args = parser.parse_args()
    run(args.build, args.kit, args.runtime_dir, args.animator_object, args.layout_kit,
        args.callbacks_object, args.routines_dir)
