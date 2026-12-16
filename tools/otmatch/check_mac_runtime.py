"""Link the Macintosh MPW runtime and Toolbox interface from Apple libraries.

The linker takes MPW objects and a segment layout. The CD comparison
checks the runtime and the A5 codec separately. To rebuild the complete
initializer from game declarations add --game-object and --kit or --data-object.
"""
import argparse
from dataclasses import dataclass
from hashlib import sha256
from itertools import groupby
import json
from pathlib import Path
import struct

from check_mac_mpw import (CD_SHA256, INIT, MAIN, OBJECTS, ROOT, jump_table,
                           longword, mac_resources, one, read_object, require,
                           unpack_globals, word)


# Library data forks in the MPW 3.1 directory of the MPW 3.0/3.1 CD.
CONTROL_OBJECTS = {
    'CInterface310.o': '349543003a6365145ae1144e678ebcecb0a3147e767dc9e3762af10c5865d763',
    'Interface310.o': 'bbf40090bc6896be544ae53f7dee72051b3fc126b7342e4c5d0a1a0d10d0ec71',
    'Runtime310.o': '139250ad63505f2036b2a7ff3b8d3d793e96b8743f7e5191bf0a8618e57ffc05',
}


# The 68K linker kept selected Interface.o modules in library order. Some
# exported labels are inside larger routines. LISTEL1 distinguishes the
# AppleTalk working storage from an unrelated module also named #0001.
INTERFACE = """
GETHANDLESIZE NGETTRAPADDRESS EQUALSTRING PBOPEN PBREAD PBWRITE PBGETVINFO
PBGETFINFO PBSETEOF FSCLOSE GETFINFO GETVOL SETVOL FLUSHVOL CREATE FSDELETE
SETFINFO RSTFLOCK PBOPENWD PBHSETVOL PBHGETVOL PBGETWDINFO PBGETCATINFO
PBLOCKRANGE PBUNLOCKRANGE PBHGETVINFO PBHOPEN PBHOPENRF PBHCREATE PBHDELETE
PBHRSTFLOCK PBHGETFINFO PBHSETFINFO COUNTAPPFILES GETAPPFILES CLRAPPFILES
PURGESPACE HGETVOL HSETVOL HOPEN HOPENRF HCREATE HDELETE HGETFINFO HRSTFLOCK
GETWDINFO HOPENRESFILE FINDFOLDER HANDTOHAND PTRTOHAND GETINDSTRING
SYSENVIRONS GESTALT DILOAD DIBADMOUNT STRINGTONUM NUMTOSTRING STRIPADDRESS
C2PSTR P2CSTR NATPASCALLS NBPSETENTITY NBPSETNTE LISTEL1 REMOVEHDLBLOCKS
ISMPPOPEN MPPOPEN ATPLOAD NBPEXTRACT
""".split()

# CODE 0 uses 8-byte entries. The first executable word is two bytes
# after the entry offset. The application's own entries intervene between
# the launch routine and the next library symbol.
EXPORTS = """
dtors__Fv ULMULT LDIVT LMODT GETHANDLESIZE NGETTRAPADDRESS EQUALSTRING
PBOPEN PBREAD PBWRITE PBGETVINFO PBGETFINFO PBSETEOF FSCLOSE GETFINFO GETVOL
FLUSHVOL CREATE FSDELETE SETFINFO RSTFLOCK PBOPENWD PBHGETVOL PBGETWDINFO
PBGETCATINFO PBLOCKRANGE PBUNLOCKRANGE PBHGETVINFO PBHGETFINFO COUNTAPPFILES
GETAPPFILES CLRAPPFILES PURGESPACE HGETVOL HOPEN HCREATE HDELETE HGETFINFO
HRSTFLOCK GETWDINFO FINDFOLDER HANDTOHAND PTRTOHAND GETINDSTRING SYSENVIRONS
GESTALT STRINGTONUM NUMTOSTRING STRIPADDRESS PSETSELFSEND PSENDRESPONSE
PGETREQUEST PSENDREQUEST PCLOSEATPSKT POPENATPSKT PREMOVENAME PCONFIRMNAME
PLOOKUPNAME PREGISTERNAME NBPSETENTITY NBPSETNTE MPPOPEN ATPLOAD NBPEXTRACT
""".split()

MAIN_START = 0x42c6
GAME_MAIN = 0x17b4
CONTROL_SIZES = {8: 0x492, 10: 0x820, 14: 0x63a}
A5_SIZE = 0x372e
STUB_BASE = 0x22
SANE_STUB = 0x0d72
INIT_STUB = 0x0d7a


@dataclass
class Runtime:
    main_code: bytes
    init_code: bytes
    sane_code: bytes
    cdef_sections: dict
    cdef_symbols: dict
    cdef_modules: list
    main_symbols: dict
    init_symbols: dict
    sane_symbols: dict
    stubs: dict
    globals: dict
    a5_data: bytes
    pointers: list
    modules: list

    def header(self, segment):
        """Offset and count relative to the first entry in the CODE 0 table."""
        slots = [k for k, (s, p) in self.stubs.items() if s == segment]
        require(segment in (22, 23) and len(slots) == 1, 'Expected one runtime entry')
        return struct.pack('>HH', slots[0]-STUB_BASE, len(slots))


def link_globals(runtime):
    """Lay out the ten runtime data modules ending immediately below A5."""
    modules = runtime[:10]
    require(all(m['data'] for m in modules) and modules[0]['labels'].get('_ArgC') == 0
            and modules[-1]['labels'] == {'__MyEnv': 0}, 'Unexpected runtime globals')
    symbols, data, refs = {}, bytearray(), []
    for m in modules:
        size = m.get('size', m['data_size'] or len(m['content']))
        require(size >= len(m['content']) and size % 2 == 0, 'Invalid runtime data size')
        name = m['name'] or f"#{m['dictionary_id']:04x}"
        require(name not in symbols, 'Duplicate data module')
        symbols[name] = len(data)
        for label, offset in m['labels'].items():
            require(label not in symbols and 0 <= offset <= size, 'Invalid data label')
            symbols[label] = len(data)+offset
        for site, flags, target, other in m['refs']:
            require(flags == 1 and other is None and 0 <= site <= size-4 and site % 2 == 0,
                    'Unexpected runtime pointer')
            refs.append((len(data)+site, target))
        data.extend(m['content'])
        data.extend(bytes(size-len(m['content'])))
    symbols = {key: offset-len(data) for key, offset in symbols.items()}
    require(len(data) == 600 and symbols['thePort'] == -386 and symbols['_SAGlbls'] == -238,
            'Unexpected QuickDraw/standalone environment layout')
    pointers = []
    for site, target in sorted(refs):
        require(target == '_SAGlbls' and (not pointers or pointers[-1]+4 <= site),
                'Unexpected standalone environment pointer')
        value = symbols[target]+longword(data, site)
        struct.pack_into('>i', data, site, value)
        pointers.append(site)
    return symbols, bytes(data), pointers


def layout(modules, start, segment):
    """Allocate complete modules, retaining aliases at interior labels."""
    symbols, placements = {}, []
    for m in modules:
        size = len(m['content'])
        require(m['segment'] == segment and size and
                all(0 <= d < size for d in m['labels'].values()), 'Invalid MPW code module')
        name = 'LISTEL1' if 'LISTEL1' in m['labels'] else m['name']
        require(name not in symbols and not symbols.keys() & m['labels'].keys(),
                'Duplicate MPW symbol')
        symbols[name] = start
        symbols.update({label: start+d for label, d in m['labels'].items()})
        placements.append((start, m))
        start += size + size % 2
    return symbols, placements, start


def link_segment(placements, symbols, globals_, imports):
    """Resolve MPW 16-bit relocations, changing a cross-segment JSR to A5 mode."""
    stream = bytearray()
    origin = placements[0][0]
    for start, module in placements:
        require(start == origin+len(stream), 'Unexpected module gap')
        body = bytearray(module['content'])
        previous = -2
        for offset, flags, target, base in sorted(module['refs']):
            require(flags in (0x10, 0x90) and offset % 2 == 0 and
                    previous+2 <= offset <= len(body)-2, 'Invalid runtime reference')
            previous = offset
            if base is not None:
                require(flags == 0x90, 'Unexpected MPW difference')
                delta = symbols[target]-symbols[base]
            elif flags == 0x10 and target in symbols:
                delta = symbols[target]-(start+offset)
            elif target in imports:
                if flags == 0x10:
                    require(offset >= 2 and word(body, offset-2) == 0x4eba,
                            'Unexpected cross-segment transfer')
                    struct.pack_into('>H', body, offset-2, 0x4ead)
                delta = imports[target]
            else:
                require(flags == 0x90 and target in globals_, f'Unresolved symbol {target}')
                delta = globals_[target]
            addend = struct.unpack_from('>h', body, offset)[0]
            require(-32768 <= delta+addend < 32768, 'Runtime offset overflow')
            struct.pack_into('>h', body, offset, delta+addend)
        stream.extend(body)
        if len(body) % 2:
            stream.append(0)
    return bytes(stream)


def link_controls(interface, libraries):
    """Link the older, self-contained library copies in the three controls."""
    point_file = 'CInterface310.o' if 'CInterface310.o' in libraries else 'Interface323.o'
    point = one(libraries.get(point_file, interface), 'ptinrect')
    require(not point['refs'] and len(point['content']) == 26, 'Unexpected ptinrect')
    arithmetic = []
    for filename in ('Runtime310.o', 'Runtime320.o'):
        if filename in libraries:
            arithmetic = [(filename, one(libraries[filename], key))
                          for key in ('LDIVTS', 'LMODTS', 'ULMODTS')]
            break
    sections, names, modules = {}, {}, []
    for number, start in ((8, 0x3d0), (10, 0x710), (14, 0x55e)):
        selected = ([] if number == 8 else [(point_file, point)]) + arithmetic
        # COMPACTMEM contains shared Memory Manager return paths. These
        # must follow the old arithmetic, without reserving any new holes.
        if arithmetic and 'Interface310.o' in libraries:
            handles = ['COMPACTMEM', 'HLOCK', 'HUNLOCK']
            if number == 10:
                handles[1:1] = ['DISPOSHANDLE', 'GETHANDLESIZE', 'SETHANDLESIZE']
                handles.append('HNOPURGE')
            selected.extend(('Interface310.o', one(libraries['Interface310.o'], key))
                            for key in handles)
        if not selected:
            continue
        symbols, parts, end = layout([m for _, m in selected], start, 'Main')
        if arithmetic:
            # CDEFs call the arithmetic entry eight bytes past LDIVTS.
            require(symbols['LDIVT'] == {8: 0x3d8, 10: 0x732, 14: 0x580}[number],
                    f'Unexpected CDEF {number} arithmetic layout')
        if 'COMPACTMEM' in symbols:
            require(end == CONTROL_SIZES[number],
                    f'Unexpected CDEF {number} library extent')
        sections[number] = (start, link_segment(parts, symbols, {}, {}))
        names[number] = symbols
        for (filename, m), (pos, _) in zip(selected, parts):
            modules.append(dict(id=number, library=filename, name=m['name'], start=pos,
                                size=len(m['content']), references=len(m['refs'])))
    return sections, names, modules


def build(runtime, interface, control_libraries=None):
    """Use the library objects and the recovered application link layout only."""
    globals_, a5, pointers = link_globals(runtime)
    selected = [m for m in interface if m['name'] in INTERFACE or 'LISTEL1' in m['labels']]
    require(['LISTEL1' if 'LISTEL1' in m['labels'] else m['name'] for m in selected] == INTERFACE,
            'Wrong Interface.o module order')
    main, main_parts, end = layout([one(runtime, k) for k in MAIN] + selected, MAIN_START, 'Main')
    require(end == 0x5a84, 'Unexpected Main size')
    init, init_parts, end = layout([one(runtime, k) for k in INIT], 4, '%A5Init')
    require(end == 0x1b0, 'Unexpected data initializer size')
    sane, sane_parts, end = layout([one(runtime, '_XTOI')], 4, 'SANELIB')
    require(end == 0x18, 'Unexpected SANELIB size')
    stubs = {STUB_BASE: (1, main['%__MAIN'])}
    for n, key in enumerate(EXPORTS):
        stubs[0x282+8*n] = (1, main[key])
    stubs[SANE_STUB] = (22, sane['_XTOI'])
    stubs[INIT_STUB] = (23, init['_DataInit'])
    imports = {'dtors__Fv': 0x282, '_DataInit': INIT_STUB}
    # The initializer header follows a zero word after ZEROBUFFER.
    main_code = link_segment(main_parts, dict(main, main=GAME_MAIN), globals_, imports)
    init_code = link_segment(init_parts, dict(init, _A5Init3=0x1b2), {}, {})
    sane_code = link_segment(sane_parts, sane, {}, {})
    controls, control_symbols, control_map = link_controls(interface, control_libraries or {})
    modules = []
    for segment, parts in ((1, main_parts), (22, sane_parts), (23, init_parts)):
        for start, m in parts:
            name = 'LISTEL1' if 'LISTEL1' in m['labels'] else m['name']
            modules.append(dict(segment=segment, name=name, start=start, size=len(m['content']),
                                references=len(m['refs']), gaps=m['gaps']))
    return Runtime(main_code, init_code, sane_code, controls, control_symbols, control_map,
                   main, init, sane, stubs, globals_, a5, pointers, modules)


def load(directory):
    directory = Path(directory)
    expected = {**OBJECTS, **CONTROL_OBJECTS}

    def library(name):
        data = (directory/name).read_bytes()
        require(sha256(data).hexdigest() == expected[name], f'Unexpected {name} data fork')
        return read_object(data)

    controls = {name: library(name) for name in CONTROL_OBJECTS if (directory/name).exists()}
    if 'Runtime310.o' not in controls and (directory/'Runtime320.o').exists():
        controls['Runtime320.o'] = library('Runtime320.o')
    return build(library('Runtime323.o'), library('Interface323.o'), controls)


def runs(data):
    """Separate nonzero spans at two or more consecutive zero bytes.

    A single zero is cheaper to keep inside a literal. This is the split
    observed in each of the 141 spans in the CD program's A5 stream.
    """
    cursor = 0
    while cursor < len(data):
        start = cursor
        while start < len(data) and not data[start]:
            start += 1
        if start == len(data):
            break
        end = data.find(bytes(2), start)
        if end < 0:
            end = len(data)
        yield start-cursor, data[start:end]
        cursor = end


def pack_number(value):
    """MPW get_rl's one- and two-byte forms suffice for this A5 world."""
    require(0 <= value < 0x4000, 'A5 number out of range')
    return bytes([value]) if value < 128 else struct.pack('>H', value | 0x8000)


def encode_globals(data):
    """Encode repeated (gap, length) pairs once, followed by their literals."""
    buffer = bytearray()
    for (gap, count), group in groupby(runs(data), lambda pair: (pair[0], len(pair[1]))):
        bodies = [body for _, body in group]
        # A nonzero nibble is a word count. A zero nibble means that a
        # variable-length byte count follows. Literal length comes first.
        high = gap//2 if gap <= 30 and gap % 2 == 0 else 0
        low = count//2 if count <= 30 and count % 2 == 0 and len(bodies) == 1 else 0
        buffer.append((high << 4) | low)
        if len(bodies) > 1:
            buffer.extend(b'\xf0'+pack_number(count)+pack_number(len(bodies)))
        elif not low:
            buffer.extend(pack_number(count))
        if not high:
            buffer.extend(pack_number(gap))
        buffer.extend(b''.join(bodies))
    # A zero literal length ends decompression before any gap is read.
    buffer.extend(b'\x10\x00')
    return bytes(buffer)


def relocation_table(runtime, game_size):
    """Delta-code the addresses of the three longwords to be rebased at load."""
    table = bytearray()
    previous = 0
    for site in runtime.pointers:
        target = game_size + site
        require(target > previous and target % 2 == 0, 'Bad A5 pointer address')
        table.extend(pack_number((target-previous)//2))
        previous = target
    table.extend(bytes(2))
    return bytes(table)


def build_init_resource(runtime, game_data):
    """Produce CODE 23 given the game's independently initialized data below A5."""
    require(len(game_data)+len(runtime.a5_data) == A5_SIZE, 'Wrong application data size')
    data = encode_globals(game_data+runtime.a5_data)
    prefix = runtime.header(23)+runtime.init_code+bytes(2)
    header = struct.pack('>5I', A5_SIZE, 0x10000, 20, 20+len(data), 0)
    trailer = struct.pack('>I4s', len(prefix), b'mpwd')
    return prefix+header+data+relocation_table(runtime, len(game_data))+trailer


def verify(runtime, resources):
    """Compare the independent linker output before the compression round trip."""
    main, sane, init = [resources['CODE', seg][1] for seg in (1, 22, 23)]
    require(main[MAIN_START:] == runtime.main_code, 'Main runtime/interface mismatch')
    require(sane == runtime.header(22)+runtime.sane_code, 'SANElib mismatch')
    require(init[:4+len(runtime.init_code)] == runtime.header(23)+runtime.init_code,
            'A5 initializer code mismatch')
    stubs = {k: (seg, at) for k, (seg, at) in jump_table(resources).items()
             if seg in (22, 23) or (seg == 1 and at >= MAIN_START)}
    require(stubs == runtime.stubs, 'Wrong CODE 0 library exports')
    for ident, (start, code) in runtime.cdef_sections.items():
        require(resources['CDEF', ident][1][start:start+len(code)] == code,
                f'Wrong library code in CDEF {ident}')

    # Only the runtime owns the last ten globals. Do not output a game
    # image made by decoding the remaining data from the reference CD.
    world = unpack_globals(init)
    split = len(world)-len(runtime.a5_data)
    require(world[split:] == runtime.a5_data, 'Incorrect linked MPW runtime globals')
    require(build_init_resource(runtime, world[:split]) == init,
            'CODE 23 codec or relocation mismatch')
    return dict(verified_jump_slots=len(stubs), modules=len(runtime.modules),
                object_references=sum(m['references'] for m in runtime.modules),
                main_bytes=len(runtime.main_code), sane_bytes=len(sane),
                init_code_bytes=len(runtime.init_code), runtime_data_bytes=len(runtime.a5_data),
                ptinrect_copies=2, ptinrect_bytes=26,
                cdef_modules=len(runtime.cdef_modules),
                cdef_references=sum(m['references'] for m in runtime.cdef_modules),
                cdef_arithmetic_copies=sum('LDIVTS' in g for g in runtime.cdef_symbols.values()),
                cdef_memory_copies=sum('COMPACTMEM' in g for g in runtime.cdef_symbols.values()),
                cdef_bytes=sum(len(body) for _, body in runtime.cdef_sections.values()),
                codec_check=dict(source='decoded CD application data', size=split,
                                 compression_runs=len(list(runs(world))),
                                 compressed_bytes=len(encode_globals(world)),
                                 relocation_sites=[site+split for site in runtime.pointers]))


def negative_controls(runtime, resources):
    """Independent mutations after reading the trusted inputs, in memory only."""
    cases = [
        ('CODE', 1, MAIN_START, 'startup instructions'),
        ('CODE', 1, MAIN_START+62, 'call to main'),
        ('CODE', 1, runtime.main_symbols['_RTInit']+16, 'A5 call opcode'),
        ('CODE', 1, runtime.main_symbols['HOPEN']+52, 'Toolbox call'),
        ('CODE', 1, runtime.main_symbols['LISTEL1']+239, 'AppleTalk alignment'),
        ('CODE', 1, -1, 'end of Main'),
        ('CODE', 22, 0, 'SANE header'),
        ('CODE', 22, 4, 'SANE code'),
        ('CODE', 23, 0x5b, 'initializer gap'),
        ('CODE', 23, 0x1b0, 'initializer boundary'),
        ('CODE', 23, -14, 'pointer locations'),
        ('CODE', 23, -1, 'trailer'),
        ('CDEF', 10, 0x710, 'Picture control'),
        ('CDEF', 14, 0x55e, 'Index control'),
        ('CODE', 0, 16+0x282-STUB_BASE, 'destructor stub'),
    ]
    for ident, symbols in runtime.cdef_symbols.items():
        if 'LDIVTS' in symbols:
            cases.extend([
                ('CDEF', ident, symbols['LDIVTS'], 'division stack entry'),
                ('CDEF', ident, symbols['LDIVT']+2, 'call to LMODT'),
                ('CDEF', ident, symbols['LMODT']+18, 'call to ULMODT'),
                ('CDEF', ident, symbols['ULMODTS']+87, 'unsigned remainder return'),
            ])
        if 'COMPACTMEM' in symbols:
            cases.extend([
                ('CDEF', ident, symbols['SAVE'], 'write to MemErr'),
                ('CDEF', ident, symbols['HLOCK']+8, 'shared Memory Manager return'),
                ('CDEF', ident, -1, 'control library end'),
            ])
        if 'GETHANDLESIZE' in symbols:
            cases.append(('CDEF', ident, symbols['GETHANDLESIZE']+18, 'success return'))
    for kind, ident, pos, label in cases:
        name, body = resources[kind, ident]
        changed = bytearray(body)
        changed[pos] ^= 1
        damaged = dict(resources)
        damaged[kind, ident] = name, bytes(changed)
        try:
            verify(runtime, damaged)
        except ValueError:
            continue
        raise ValueError(f'Undetected change in {label}')
    return len(cases)


def write_artifacts(runtime, directory):
    """Publish partial sections and their placement, without any CD payload."""
    directory.mkdir(parents=True, exist_ok=False)
    sections = [
        ('CODE', 1, MAIN_START, runtime.main_code),
        ('CODE', 22, 0, runtime.header(22)+runtime.sane_code),
        ('CODE', 23, 0, runtime.header(23)+runtime.init_code),
        *(('CDEF', number, start, code) for number, (start, code) in runtime.cdef_sections.items()),
        ('A5', 0, -len(runtime.a5_data), runtime.a5_data),
    ]
    output = []
    for kind, number, start, data in sections:
        path = directory/f'{kind}-{number}.bin'
        path.write_bytes(data)
        output.append(dict(kind=kind, id=number, start=start, size=len(data),
                           sha256=sha256(data).hexdigest(), file=path.name))
    result = dict(sections=output, modules=runtime.modules, stubs=runtime.stubs,
                  main_symbols=runtime.main_symbols, sane_symbols=runtime.sane_symbols,
                  init_symbols=runtime.init_symbols, globals=runtime.globals,
                  cdef_symbols=runtime.cdef_symbols, cdef_modules=runtime.cdef_modules,
                  a5_runtime_pointer_offsets=runtime.pointers)
    (directory/'layout.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('objects', type=Path,
                        help='Runtime323.o, Interface323.o and optional MPW 3.1 control libraries')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--output-dir', type=Path, help='New directory for linked SDK sections')
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--game-object', type=Path, help='MPW helpers.o for game data coverage')
    additional = parser.add_mutually_exclusive_group()
    additional.add_argument('--kit', type=Path, help='Compile the remaining application globals')
    additional.add_argument('--data-object', type=Path, help='Reuse application_data.o')
    args = parser.parse_args()
    if (args.kit or args.data_object) and not args.game_object:
        parser.error('application data requires --game-object')
    runtime = load(args.objects)
    fork = args.fork.read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Wrong application fork')
    resources = mac_resources(fork)
    report = verify(runtime, resources)
    if args.self_test:
        report['rejected_changes'] = negative_controls(runtime, resources)
    if args.output_dir:
        write_artifacts(runtime, args.output_dir)
    if args.game_object:
        from check_mac_a5 import compare
        report['application'] = compare(runtime, resources, args.game_object, args.output_dir,
                                        args.kit, args.data_object, args.self_test)
    if args.output_dir:
        (args.output_dir/'comparison.json').write_text(json.dumps(report, indent=2)+'\n',
                                                        encoding='utf-8')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
