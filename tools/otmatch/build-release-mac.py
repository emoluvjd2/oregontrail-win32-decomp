"""Compile the MPW game, link 68000 ranges and build the Mac resource collection."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import mac_callback_entries
import mac_pixel_tables
import mac_routines
import mac_program_resources as program
import mac_resource_fork as resource
from check_mac_controls import build_controls
from link_mac_code import build_code, linked_scopes
from check_mac_scopes import ROOT, CD_SHA256, mac_resources, require


TOOLS = Path(__file__).resolve().parent
CD_APP = ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe'


def read_json(path):
    return json.loads(path.read_text(encoding='utf-8'))


def write_json(path, content):
    path.write_text(json.dumps(content, indent=2)+'\n', encoding='utf-8')


def run(name, *args):
    subprocess.run([sys.executable, '-B', TOOLS/name, *args], check=True)


def code_inputs(directory, media, ledger):
    """Independently check every claimed extent and account for its complement."""
    require(ledger == read_json(directory/'link.json'), 'Link map changed after verification')
    require(ledger['verified'], 'No verified link')
    entries = {}
    table = ledger['jump_table']
    entries[0] = [dict(table, start=0, end=table['size'])]
    functions = set()
    for segment in ledger['segments']:
        n = segment['number']
        require(n not in entries and segment['size'] == len(media['CODE', n][1]),
                f'Unexpected segment CODE {n}')
        require(segment['complete'] == (not segment['gaps']), f'Bad gap status in CODE {n}')
        entries[n] = segment['runs']
        for item in segment['functions']:
            require(item['verified'], f"Unverified function {item['name']}")
            functions.add((item['name'], n, item['start']))
    expected = linked_scopes(ledger)
    require(sum(len(s['functions']) for s in ledger['segments']) == len(expected),
            'Unexpected number of linked functions')
    require(functions == set(expected) and len(functions) == len(expected),
            'Missing game functions in the link')
    require(entries.keys() == {i for kind, i in media if kind == 'CODE'}, 'Missing CODE resource')
    return {('CODE', n): [(directory, r) for r in runs] for n, runs in entries.items()}


def ranges(media, inputs):
    """Only merge adjacent, linked ranges. Never use the CD to complete an interval."""
    complete = {}
    coverage = []
    for (kind, n), (name, original) in media.items():
        if kind not in resource.PROGRAM:
            continue
        records = inputs.get((kind, n), [])
        cursor = 0
        gaps = []
        parts = []
        for directory, record in sorted(records, key=lambda x: x[1]['start']):
            start = record['start']
            end = start + record['size']
            require(cursor <= start < end <= len(original) and record.get('end', end) == end,
                    f'Invalid range in {kind} {n}')
            if cursor < start:
                gaps.append((cursor, start))
            path = (directory/record['file']).resolve()
            require(path.is_relative_to(directory.resolve()), 'Unexpected range path')
            data = path.read_bytes()
            require(len(data) == record['size'] and sha256(data).hexdigest() == record['sha256']
                    and data == original[start:end], f'Changed range in {kind} {n} at {start:04x}')
            parts.append(data)
            cursor = end
        if cursor < len(original):
            gaps.append((cursor, len(original)))
        if not gaps:
            complete[kind, n] = b''.join(parts)
        coverage.append(dict(kind=kind, number=n, name=name, size=len(original),
                             linked_bytes=sum(map(len, parts)), complete=not gaps,
                             gaps=[dict(start=a, end=b, size=b-a) for a, b in gaps]))
    return complete, coverage


def package(work, fork, ledger, tests, definition=None, libraries=None, kit=None, cd=None):
    media = mac_resources(fork)
    inputs = code_inputs(work/'code', media, ledger)
    if definition is not None:
        inputs['LDEF', 1] = [(work/'list', definition)]
    controls = work/'controls'
    if controls.is_dir():
        for section in read_json(controls/'layout.json')['sections']:
            inputs.setdefault(('CDEF', section['id']), []).append((controls, section))
    runtime = work/'runtime'
    if runtime.is_dir():
        for section in read_json(runtime/'layout.json')['sections']:
            # CODE fragments are already present in the main link. Runtime
            # globals belong to the uncompressed A5 image, outside this count.
            if section['kind'] == 'CDEF':
                inputs.setdefault(('CDEF', section['id']), []).append((runtime, section))
    a5 = runtime/'application-data.json'
    if a5.is_file():
        data = read_json(a5)
        # Replace the SDK prefix only after linking the complete A5 world.
        # Its unowned zero-filled gaps remain visible in the separate audit.
        if data['exact']:
            require(data['missing_nonzero'] == 0 and data['unexplained_bytes'] == 0,
                    'Unresolved application storage')
            inputs['CODE', 23] = [(runtime, dict(start=0, size=data['code23_bytes'],
                                                sha256=data['code23_sha256'],
                                                file='CODE-23-complete.bin'))]
    complete, coverage = ranges(media, inputs)
    # Rebuild program metadata from the same Rez declarations even when
    # the optional Apple compiler is absent. Supply only the CD assets.
    catalog, state = resource.catalog(fork)
    assets = [e for e in catalog if e.key[0] not in resource.PROGRAM]
    declarations = program.declarations()
    entries = program.application_catalog(assets, declarations, ledger)
    _, archive_map = resource.validate_layout(fork, entries, state)
    if kit and (kit/'Rez.rsrc').exists():
        program.check_rez(work, kit, declarations, complete)
    header = None
    if libraries is not None:
        raw = (libraries/'Runtime323.o').read_bytes()
        header = resource.archive_header(entries, raw)
    built, report = resource.assemble(fork, complete, header, application=entries)
    # The target map describes the full application. Keep it separate
    # from the smaller map used by an incomplete inspection fork.
    path = work/'archive-map.bin'
    with path.open('xb') as stream:
        stream.write(archive_map)
    require(path.read_bytes() == archive_map, 'Archive map write failed')
    report['archive_map'] = dict(file=path.name, size=len(archive_map),
                                 sha256=sha256(archive_map).hexdigest(),
                                 program_declarations=len(declarations))
    if header is not None:
        path = work/'archive-header.bin'
        with path.open('xb') as stream:
            stream.write(header)
        resource.verify_header(path.read_bytes(), fork)
        report['archive_header'] = dict(file=path.name, size=len(header),
                                        sha256=sha256(header).hexdigest(),
                                        runtime_sha256=sha256(raw).hexdigest())
        if cd is not None:
            # The CD's installer copy has a different saved Finder icon
            # location. One coordinate is also present in the Str31 tail.
            installed = cd.application(installed=True)
            require(installed[resource.DATA_START:] == fork[resource.DATA_START:],
                    'Different application payload in Macintosh HD Install')
            alternate = resource.archive_header(entries, raw, location=(0, 138))
            resource.verify_header(alternate, installed)
            path = work/'installed-header.bin'
            with path.open('xb') as stream:
                stream.write(alternate)
            resource.verify_header(path.read_bytes(), installed)
            report['installed_header'] = dict(file=path.name, size=len(alternate),
                                              sha256=sha256(alternate).hexdigest())
            print('Verified both archived Finder locations and identical application resources.')
    report['game_functions'] = len(linked_scopes(ledger))
    report['game_bytes'] = sum(s['game_bytes'] for s in ledger['segments'])
    report['pixel_table_bytes'] = sum(s['table_bytes'] for s in ledger['segments'])
    report['program_ranges'] = coverage
    if definition is not None:
        report['list_definition'] = definition
    report['control_resources'] = sum(r['kind'] == 'CDEF' and r['complete'] for r in coverage)
    if controls.is_dir():
        require(report['control_resources'] == 3, 'Incomplete control link')
    if a5.is_file():
        report['application_data'] = {key: data[key] for key in (
            'exact', 'declarations', 'covered', 'unowned', 'possible_word_padding',
            'unexplained_bytes', 'missing_nonzero')}
    report['linked_bytes'] = sum(row['linked_bytes'] for row in coverage)
    report['missing_bytes'] = sum(gap['size'] for row in coverage for gap in row['gaps'])
    require(report['linked_bytes'] + report['missing_bytes'] == report['program_bytes'],
            'Program coverage does not partition the resource fork')
    require(report['complete'] == (report['missing_bytes'] == 0), 'Wrong completion status')
    if report['complete']:
        require(not ledger['missing_bodies'] and not ledger['jump_table']['reserved'],
                'Incomplete procedure or loader inventory')
    if tests:
        report['rejected_changes'] = resource.self_test(fork, header)
    # A partial collection is suitable for resource inspection only. It is
    # intentionally missing every resource with an incomplete implementation.
    name = 'Oregon Trail CD.rsrc' if report['complete'] else 'Oregon Trail.partial.rsrc'
    path = work/name
    with path.open('xb') as stream:
        stream.write(built)
    require(path.read_bytes() == built, 'Resource fork write failed')
    report.update(output=name, original_sha256=CD_SHA256)
    write_json(work/'resource-map.json', report)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--kit', type=Path)
    mode.add_argument('--object', type=Path, help='Recheck and relink an existing game object')
    parser.add_argument('--runtime-dir', type=Path, help='MPW libraries and optional MacApp.lib for LDEF 1')
    parser.add_argument('--data-object', type=Path, help='Compiled application_data.o for --object')
    parser.add_argument('--apple-link-kit', type=Path,
                        help='Check unresolved references and global initialization with MPW Link')
    control = parser.add_mutually_exclusive_group()
    control.add_argument('--control-kit', type=Path, help='Offline MPW C 3.1 tools and headers')
    control.add_argument('--control-object', type=Path, help='Compiled controls.o for --object')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/release/mac')
    parser.add_argument('--fork', type=Path, help='Preserved Macintosh application resource fork')
    parser.add_argument('--cd-image', type=Path, help='Original OTCD CHD with the HFS partition')
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--check-68k', action='store_true',
                        help='Exercise linked routines on a 68000 with synthetic inputs')
    parser.add_argument('--require-complete', action='store_true',
                        help='Return failure if any part of the application remains unbuilt')
    parser.add_argument('--callbacks-object', type=Path, help='Reuse MPW Asm callbacks.o with --object')
    parser.add_argument('--routines-dir', type=Path, help='Reuse MPW Asm string and graphics objects with --object')
    parser.add_argument('--table-object', type=Path, help='Reuse pixel_tables.o with --object')
    args = parser.parse_args()
    if args.apple_link_kit and not (args.kit and args.runtime_dir):
        parser.error('--apple-link-kit requires --kit and --runtime-dir')
    if args.callbacks_object and not args.object:
        parser.error('--callbacks-object requires --object')
    if args.routines_dir and not (args.object and args.table_object):
        parser.error('--routines-dir requires --object and --table-object')
    if args.table_object and not args.object:
        parser.error('--table-object requires --object')
    if args.data_object and (not args.object or not args.runtime_dir):
        parser.error('--data-object requires --object and --runtime-dir')
    if args.control_object and not args.object:
        parser.error('--control-object requires --object')
    if (args.control_kit or args.control_object) and not args.runtime_dir:
        parser.error('Controls need the MPW 3.1 libraries in --runtime-dir')
    if args.cd_image:
        from mac_cd_hfs import MacCD
        with MacCD(args.cd_image) as cd:
            fork = cd.application()
            if args.fork:
                require(args.fork.read_bytes() == fork, 'Supplied Mac fork differs from CD image')
                return build(args, cd)
            # Existing standalone tools take a path to the original fork.
            # Share one temporary reference and discard it after verification.
            with tempfile.TemporaryDirectory(prefix='mac-cd-') as folder:
                args.fork = Path(folder)/'application.rsrc'
                args.fork.write_bytes(fork)
                return build(args, cd)
    if not args.fork:
        args.fork = Path(str(CD_APP)+':AFP_Resource')
    return build(args)


def build(args, cd=None):
    fork = args.fork.read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Wrong Macintosh application resource fork')
    args.output_dir.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(prefix='mac-', dir=args.output_dir.resolve()))
    print(root, flush=True)
    common = ['--fork', args.fork]
    if args.self_test:
        common.append('--self-test')
    if args.kit is not None:
        run('check_mac_mpw_game.py', '--kit', args.kit, '--output-dir', root, *common)
        obj, = root.glob('mpw-*/helpers.o')
    else:
        obj = args.object
        run('check_mac_mpw_game.py', '--object', obj, *common)
    table_obj = mac_pixel_tables.build(root, args.kit) if args.kit else args.table_object
    entries = mac_callback_entries.build(root, args.kit) if args.kit else args.callbacks_object
    routines = mac_routines.build(root, args.kit) if args.kit else args.routines_dir
    routine_options = ['--routines-dir', routines] if routines else []
    entry_options = ['--callbacks-object', entries] if entries else []
    data_obj = None
    if args.runtime_dir:
        globals_args = []
        if args.kit:
            globals_args = ['--game-object', obj, '--kit', args.kit]
        elif args.data_object:
            globals_args = ['--game-object', obj, '--data-object', args.data_object]
        run('check_mac_runtime.py', args.runtime_dir, '--output-dir', root/'runtime',
            *globals_args, *common)
        if globals_args:
            data_obj = root/'runtime/application_data.o'
    if args.control_kit or args.control_object:
        build_controls(root/'controls', mac_resources(fork), args.runtime_dir,
                       args.control_kit, args.control_object, args.self_test)
    ledger = build_code(obj, root/'code', args.fork, args.runtime_dir,
                        data_obj, table_obj, args.self_test, entries, routines)
    # LDEF 1 is a writable callback template. Generate it from the
    # SDK before reading any comparison bytes into the range checker.
    definition = None
    list_options = []
    if args.runtime_dir and (args.runtime_dir/'MacApp.lib').is_file():
        from build_mac_list import build as build_definition
        definition = build_definition(root/'list', args.runtime_dir, args.self_test)
        list_options = ['--definition', root/'list'/definition['file']]
    model_options = []
    if args.check_68k:
        # Keep simulation independent of the link ledger and its byte counts.
        cd_options = ['--cd-image', args.cd_image] if args.cd_image else []
        callback_options = []
        if args.kit and args.runtime_dir and (args.runtime_dir/'LAPAsmUtil.a.o').is_file():
            callback_options = ['--model-kit', args.kit, '--model-dir', root/'callbacks',
                                '--lap-object', args.runtime_dir/'LAPAsmUtil.a.o']
        run('check_mac_callbacks.py', '--object', obj, *entry_options, *callback_options, *common)
        if args.kit and args.runtime_dir:
            run('check_mac_unpack_image.py', '--object', obj, '--runtime-dir', args.runtime_dir,
                '--kit', args.kit, '--output-dir', root/'unpack', *cd_options, *common)
            # Reuse the object already compiled for the image decoder.
            # The standalone tests also exercise the two string helpers.
            main_options = ['--linked-code', root/'code/CODE-01.bin'] if routines and entries else []
            run('check_mac_main_c.py', '--object', root/'unpack/main_helpers.o', *main_options,
                '--output-dir', root/'comparisons', *common)
            linked = ['--linked-code', root/'code/CODE-06.bin'] if routines else []
            run('check_mac_animator_c.py', '--kit', args.kit, '--runtime-dir', args.runtime_dir, *linked,
                '--output-dir', root/'comparisons', *common)
            animator, = (root/'comparisons').glob('animator-*/animator_transfers.o')
            run('check_mac_sprite_clipping.py', '--object', obj, '--animator-object', animator,
                '--runtime-dir', args.runtime_dir, '--fork', args.fork)
            if (entries or callback_options) and args.apple_link_kit:
                model_options = ['--animator-object', animator]
        run('check_mac_list.py', '--build', root, *list_options, *common)
        run('check_mac_reflection.py', '--object', obj, '--fork', args.fork)
        palette = root/'runtime/application_data.o'
        if palette.is_file():
            run('check_mac_palette.py', '--object', palette, '--fork', args.fork)
            run('check_mac_bitmap.py', '--object', obj, '--data-object', palette,
                '--runtime-dir', args.runtime_dir, *cd_options, *common)
        else:
            print('Skipping bitmap and palette simulation because this build has no application_data.o.')
    if args.apple_link_kit:
        # Check the matching objects first. When available, the independent
        # C models supply a second diagnostic link only.
        run('check_mac_apple_link.py', '--build', root, '--kit', args.apple_link_kit,
            '--runtime-dir', args.runtime_dir, '--layout-kit', args.kit,
            *entry_options, *routine_options, *model_options)
    report = package(root, fork, ledger, args.self_test, definition, args.runtime_dir, args.kit, cd)
    print(f"Rebuilt the {report['archive_map']['size']:,}-byte application resource map.")
    if 'archive_header' in report:
        print('Rebuilt the 256-byte archival header and verified it against the CD.')
    if definition is not None:
        print('LDEF 1 generated by MacApp and verified against the disc.')
    print(f"{report['game_functions']} game functions, {report['game_bytes']:,} bytes.")
    if report['pixel_table_bytes']:
        print(f"{report['pixel_table_bytes']:,} bytes of separate pixel lookup tables.")
    print(f"{report['linked_bytes']:,}/{report['program_bytes']:,} program resource bytes linked. "
          f"{report['complete_program_resources']}/{report['program_resources']} resources complete.")
    print(root/report['output'])
    if not report['complete']:
        print(f"Partial Mac resource collection. {report['missing_bytes']:,} bytes still open. "
              "See resource-map.json for the exact ranges.")
        if args.require_complete:
            return 1
    else:
        print('The complete application resource fork matches the CD.')
    return 0


if __name__ == '__main__':
    sys.exit(main())
