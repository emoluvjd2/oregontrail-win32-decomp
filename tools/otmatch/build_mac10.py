"""Build the Macintosh diskette applications and the 1.3 demo from MPW objects and media.

Link all program resources independently, compare each named range, then
repackage the supplied non-program resources and verify the entire fork.
"""
import argparse
from collections import Counter
from dataclasses import dataclass
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
from pathlib import Path
import struct
import tempfile

import build_mac_list
import disk_source
import check_mac_controls as controls
import check_mac10_reserve as reserve
import check_mac10_unpack as unpack
import mac10_data
import mac10_fork
import mac10_routines
import mac10_runtime as runtime
from check_mac_mpw import read_object
from check_mac_scopes import ROOT, mac_resources, require
from link_mac_code import relocate
import mac10_layout
import mac12_layout
import mac12_fork
from mac_mpw_guest import UNIT_KITS, compile_unit, kit_filename
from check_mac_runtime import CONTROL_OBJECTS, OBJECTS


# Source unit, segment name and MPW object sizes for 1.0 and 1.2 respectively.
UNITS = {
    1: ('main', 'Main', 27338, 23720),
    2: ('about', 'About', 9786, 9926),
    3: ('main2', 'Main2', 34566, 32790),
    4: ('attract', 'Attract', 5820, 5884),
    5: ('display', 'Display', 35238, 35982),
    6: ('files', 'Main3', 11182, 18084),
    7: ('buy', 'Buy', 5740, 5760),
    8: ('config', 'Config', 9318, 9498),
    9: ('init', 'Init', 8678, 9330),
    10: ('ending', 'Ending', 8998, 9002),
    11: ('export', 'Export', 1792, 1778),
    12: ('game', 'Game', 1144, 1144),
    13: ('hunt', 'Hunt', 12584, 12694),
    14: ('message', 'Message', 20598, 19968),
    15: ('management', 'Management', 10030, 10684),
    16: ('model', 'Model', 19532, 21042),
    17: ('raft', 'Raft', 11822, 11844),
    18: ('river', 'River', 9434, 9546),
    19: ('startup', 'Startup', 6120, 6498),
    20: ('unpack', 'UnPack', 4268, 4268),
}


@dataclass(frozen=True)
class Edition:
    title: str
    layout: object
    disk: runtime.DiskLayout
    package: object
    source: str
    profile: str


ORIGINAL = Edition('1.0 diskette', mac10_layout, runtime.DISK10, mac10_fork, 'otmac10', 'disk_')
LATER = Edition('1.2 diskette', mac12_layout, runtime.DISK12, mac12_fork, 'otmac12', 'later_')
DEMO = Edition('1.3 demo', mac12_layout, runtime.DISK12, mac12_fork, 'otmac12', 'later_')
EDITIONS = {'mac10': ORIGINAL, 'mac12': LATER, 'mac13': DEMO}


def symbols(layout):
    names, slots = {}, {}
    for name, (number, start, slot) in {**layout.IMPORTS, **layout.FUNCTIONS}.items():
        names[name] = number, start
        if slot is not None:
            require((number, start) not in slots and slot not in slots.values(),
                    f'Duplicate jump slot for {name}')
            slots[number, start] = slot
    return names, slots


def link_unit(unit, raw, number, segment, names, slots, layout):
    result = []
    used = Counter()
    for module in read_object(raw, literal_prefix=unit):
        name = module['name']
        require(not module['gaps'] and not module['labels'], f'Unexpected gaps or labels in {name}')
        if module['data']:
            # All common declarations and literal initializers are checked by mac10_data.
            continue
        require(module['segment'] == segment and name in layout.FUNCTIONS and names[name][0] == number,
                f'Unexpected procedure {name}')
        start = names[name][1]
        body, _ = relocate(module, number, start, names, layout.GLOBALS, slots, used, indexed_bases=True)
        result.append((start, name, body))
    return result


def header(number, targets):
    """The segment header addresses its run of eight-byte LoadSeg stubs."""
    slots = sorted(slot for (n, _), slot in targets.items() if n == number)
    require(slots and slots == list(range(slots[0], slots[-1]+8, 8)), 'Discontinuous LoadSeg slots')
    return struct.pack('>HH', slots[0] - runtime.FIRST_SLOT, len(slots))


def common_definitions(output, kit, libraries, fork):
    # The CD and floppy use the same three controls and list callback.
    # Compile their source once here, without needing access to the CD.
    source = controls.control_source(mac_resources(fork))
    raw = compile_unit(output, kit, 'controls', source, controls.SOURCE, 4592)
    require(sha256(raw).hexdigest() == controls.OBJECT, 'Unexpected controls object')
    (output/'controls.o').write_bytes(raw)
    modules = {m['name']: m for m in read_object(raw)}
    runtime = controls.load(libraries)
    linked = {}
    for number in controls.CONTROLS:
        body, tail, _ = controls.link(modules, runtime, number)
        linked['CDEF', number] = body + tail
    definition = build_mac_list.build(output/'list', libraries)
    linked['LDEF', 1] = (output/'list'/definition['file']).read_bytes()
    return linked


def link(objects, definitions, routines, libraries, edition=ORIGINAL):
    """Build all ranges without consulting the reference application."""
    layout = edition.layout
    names, slots = symbols(layout)
    for name, (n, start, slot) in runtime.library_exports(libraries, edition.disk).items():
        require(slots.get((n, start), slot) == slot, f'Inconsistent library slot for {name}')
        slots[n, start] = slot
    parts = {key: [(0, key[0], data)] for key, data in definitions.items()}
    parts['CODE', 0] = [(0, 'LoadSeg stubs', edition.package.jump_table(slots))]
    parts['CODE', 21] = [(0, 'MPW initialization', mac10_data.build_init_resource(
        objects, libraries, layout.GLOBALS, edition.disk))]
    helpers = mac10_routines.link(*routines, names, slots, layout.FUNCTIONS)
    for number, (unit, segment, _, _) in UNITS.items():
        procedures = link_unit(unit, objects[unit], number, segment, names, slots, layout)
        if number == 1:
            procedures.extend(link_unit('sound', objects['sound'], number, segment, names, slots, layout))
        procedures.extend(helpers.get(number, []))
        expected = {name for name, (n, _, _) in layout.FUNCTIONS.items() if n == number}
        if number == 1:
            expected.update(mac10_routines.LAYOUT)
        require(len(procedures) == len(expected) and {name for _, name, _ in procedures} == expected,
                f'Missing or duplicate functions in {segment}')
        if number == 1:
            procedures.extend((start, 'MPW startup and libraries', data)
                              for start, data in runtime.build_main_libraries(libraries, edition.disk))
        parts['CODE', number] = [(0, 'segment header', header(number, slots)), *sorted(procedures)]
    require(parts.keys() == edition.package.PROGRAM_SIZES.keys(), 'Incomplete diskette link')
    return parts


def verify(work, fork, color, parts, edition=ORIGINAL):
    media = mac_resources(fork)
    linked, details = {}, []
    for (kind, number), ranges in sorted(parts.items()):
        original = media[kind, number][1]
        built = bytearray()
        record = dict(kind=kind, number=number, bytes=len(original), ranges=[])
        for start, name, body in ranges:
            require(start == len(built) and body, f'Gap, overlap or empty range at {name}')
            require(original[start:start+len(body)] == body,
                    f'{kind} {number} differs in {name} at or after {start:#x}')
            built.extend(body)
            record['ranges'].append(dict(name=name, start=start, size=len(body),
                                         sha256=sha256(body).hexdigest()))
        require(built == original, f'Incomplete {kind} {number}')
        linked[kind, number] = bytes(built)
        (work/f'{kind}-{number:02}.bin').write_bytes(built)
        details.append(record)
        print(f'{kind} {number}: {len(built):,} bytes identical')
    options = {'color': color} if edition is ORIGINAL else {}
    built, report = edition.package.assemble(fork, linked, **options)
    report.update(resources=details, original_sha256=sha256(fork).hexdigest(),
                  edition=edition.title, procedures=len(edition.layout.FUNCTIONS),
                  negative_tests=edition.package.self_test(fork, **options))
    output = work/'Oregon Trail.rsrc'
    output.write_bytes(built)
    (work/'Oregon Trail.data').write_bytes(b'')
    require(output.read_bytes() == fork, 'Written diskette application differs')
    (work/'comparison.json').write_text(json.dumps(report, indent=2)+'\n', encoding='ascii')
    print(f"{report['linked_resource_bytes']:,} program bytes in {len(linked)} resources.")
    print(f'Complete Macintosh {edition.title} resource fork matches all {len(built):,} bytes.')
    return built


def compile_sources(work, kit, edition, fork):
    def compile_one(spec):
        unit, _, earlier, later = spec
        size = earlier if edition is ORIGINAL else later
        print(f'Compiling {unit}.c', flush=True)
        source = disk_source.source(edition.source, unit, fork)
        raw = compile_unit(work, kit, edition.profile+unit, source, sha256(source).hexdigest(), size)
        (work/f'{unit}.o').write_bytes(raw)
        return unit, raw

    # Each tool invocation has a private working directory and a separate
    # MPW guest. Link in source order regardless of compilation order.
    with ThreadPoolExecutor(max_workers=3) as workers:
        return dict(workers.map(compile_one, [*UNITS.values(), ('sound', 'Main', 2312, 2312)]))


def media_inputs(args, edition):
    path = args.fork or ROOT/'a/media'/f'{args.edition}.rsrc'
    fork = path.read_bytes()
    digest = mac12_fork.DEMO_FORK if edition is DEMO else edition.package.FORK
    require(sha256(fork).hexdigest() == digest, f'Wrong Macintosh {edition.title} application')

    # Only 1.0 needs two image fragments to reconstruct the unused header.
    # Later builds may optionally supply color pictures for the CPU tests.
    color_path = args.color
    if not color_path and edition is ORIGINAL:
        color_path = ROOT/'a/media/oregon-color.rsrc'
    color = color_path.read_bytes() if color_path else None
    if color is not None:
        require(sha256(color).hexdigest() in unpack.COLOR, 'Wrong Oregon Color resource fork')
    return fork, color


def check_inputs(args, edition):
    """Check all the local files in one pass, before starting a guest."""
    errors = []
    checked = set()

    def check(folder, name, expected):
        path = folder/name
        if (path, expected) in checked:
            return
        checked.add((path, expected))
        try:
            digest = sha256(path.read_bytes()).hexdigest()
        except OSError as exc:
            errors.append(f'{path} ({exc.strerror})')
        else:
            if digest != expected:
                errors.append(f'{path} (expected SHA-256 {expected})')

    for key, manifest in UNIT_KITS.items():
        if key.startswith(edition.profile) or key == 'controls':
            folder = args.kit
        elif key in ('callback_entries', 'pixel_tables') or key.startswith('floppy_'):
            folder = args.asm_kit
        else:
            continue
        for name, expected in manifest.items():
            check(folder, kit_filename(manifest, name), expected)

    libraries = {**CONTROL_OBJECTS, **runtime.LIBRARIES, 'Runtime323.o': OBJECTS['Runtime323.o']}
    if not (args.runtime_dir/'Runtime310.o').exists() and (args.runtime_dir/'Runtime320.o').exists():
        del libraries['Runtime310.o']
        libraries['Runtime320.o'] = OBJECTS['Runtime320.o']
    for name, (expected, _) in build_mac_list.LIBRARIES.items():
        libraries[name] = expected
    for name, expected in libraries.items():
        check(args.runtime_dir, name, expected)
    digest = mac12_fork.DEMO_FORK if edition is DEMO else edition.package.FORK
    path = args.fork or ROOT/'a/media'/f'{args.edition}.rsrc'
    check(path.parent, path.name, digest)
    color = args.color
    if edition is ORIGINAL and not color:
        color = ROOT/'a/media/oregon-color.rsrc'
    if color:
        try:
            if sha256(color.read_bytes()).hexdigest() not in unpack.COLOR:
                errors.append(f'{color} (expected an Oregon Color 1.1 resource fork)')
        except OSError as exc:
            errors.append(f'{color} ({exc.strerror})')
    if errors:
        raise SystemExit('Missing or incorrect inputs for ' + edition.title + ':\n  ' +
                         '\n  '.join(errors))
    print(f'Media and compiler files verified for Macintosh {edition.title}. No build was run.')


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--edition', choices=EDITIONS, default='mac10')
    cli.add_argument('--fork', type=Path)
    cli.add_argument('--kit', type=Path, required=True)
    cli.add_argument('--asm-kit', type=Path, required=True)
    cli.add_argument('--runtime-dir', type=Path, required=True)
    cli.add_argument('--output-dir', type=Path, required=True)
    cli.add_argument('--color', type=Path)
    cli.add_argument('--check-68k', action='store_true')
    cli.add_argument('--check-inputs', action='store_true', help='Verify media and kits without compiling')
    args = cli.parse_args()
    edition = EDITIONS[args.edition]
    if args.check_inputs:
        check_inputs(args, edition)
        return 0
    fork, color = media_inputs(args, edition)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix='mpw31-', dir=args.output_dir.resolve()))
    print(work, flush=True)
    objects = compile_sources(work, args.kit, edition, fork)
    definitions = common_definitions(work, args.kit, args.runtime_dir, fork)
    routines = mac10_routines.build(work, args.asm_kit)
    parts = link(objects, definitions, routines, args.runtime_dir, edition)
    rebuilt = verify(work, fork, color, parts, edition)
    if args.check_68k:
        # The CPU sees only the linked CODE 0, Main, UnPack and A5 initializer.
        media = mac_resources(rebuilt)
        reserve.check(media['CODE', 1][1], edition.layout)
        unpack.check(media, media['CODE', 20][1], color, objects['unpack'], edition.layout)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
