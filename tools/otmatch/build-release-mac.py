"""Compile the MPW game, link 68000 ranges and build the Mac resource collection."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
import tempfile

import mac_resource_fork as resource
from check_mac_controls import build_controls
from check_mac_mpw_game import SCOPES
from check_mac_scopes import ROOT, CD_SHA256, mac_resources, require


TOOLS = Path(__file__).resolve().parent
CD_APP = ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe'


def read_json(path):
    return json.loads(path.read_text(encoding='utf-8'))


def write_json(path, content):
    path.write_text(json.dumps(content, indent=2)+'\n', encoding='utf-8')


def run(name, *args):
    subprocess.run([sys.executable, '-B', TOOLS/name, *args], check=True)


def code_inputs(directory, media):
    """Independently check every claimed extent and account for its complement."""
    ledger = read_json(directory/'link.json')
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
    require(functions == set(SCOPES) and len(functions) == len(SCOPES),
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
            require(cursor <= start < end <= len(original), f'Invalid range in {kind} {n}')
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


def package(work, fork, tests):
    media = mac_resources(fork)
    inputs = code_inputs(work/'code', media)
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
            require(data['missing_nonzero'] == 0, 'Unresolved initialized A5 bytes')
            inputs['CODE', 23] = [(runtime, dict(start=0, size=data['code23_bytes'],
                                                sha256=data['code23_sha256'],
                                                file='CODE-23-complete.bin'))]
    complete, coverage = ranges(media, inputs)
    built, report = resource.assemble(fork, complete)
    report['game_functions'] = len(SCOPES)
    report['game_bytes'] = sum(s['game_bytes'] for s in read_json(work/'code/link.json')['segments'])
    report['program_ranges'] = coverage
    report['control_resources'] = sum(r['kind'] == 'CDEF' and r['complete'] for r in coverage)
    if controls.is_dir():
        require(report['control_resources'] == 3, 'Incomplete control link')
    if a5.is_file():
        report['application_data'] = {key: data[key] for key in (
            'exact', 'covered', 'unowned', 'missing_nonzero')}
    report['linked_bytes'] = sum(row['linked_bytes'] for row in coverage)
    report['missing_bytes'] = sum(gap['size'] for row in coverage for gap in row['gaps'])
    require(report['linked_bytes'] + report['missing_bytes'] == report['program_bytes'],
            'Program coverage does not partition the resource fork')
    require(report['complete'] == (report['missing_bytes'] == 0), 'Wrong completion status')
    if tests:
        report['rejected_changes'] = resource.self_test(fork)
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
    parser.add_argument('--runtime-dir', type=Path, help='MPW 3.2.3 libraries')
    parser.add_argument('--data-object', type=Path, help='Compiled application_data.o for --object')
    control = parser.add_mutually_exclusive_group()
    control.add_argument('--control-kit', type=Path, help='Offline MPW C 3.1 tools and headers')
    control.add_argument('--control-object', type=Path, help='Compiled controls.o for --object')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/release/mac')
    parser.add_argument('--fork', type=Path, default=Path(str(CD_APP)+':AFP_Resource'))
    parser.add_argument('--self-test', action='store_true')
    parser.add_argument('--require-complete', action='store_true',
                        help='Return failure if any part of the application remains unbuilt')
    args = parser.parse_args()
    if args.data_object and (not args.object or not args.runtime_dir):
        parser.error('--data-object requires --object and --runtime-dir')
    if args.control_object and not args.object:
        parser.error('--control-object requires --object')
    if (args.control_kit or args.control_object) and not args.runtime_dir:
        parser.error('Controls need the MPW 3.1 libraries in --runtime-dir')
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
    libraries = []
    if args.runtime_dir:
        globals_args = []
        if args.kit:
            globals_args = ['--game-object', obj, '--kit', args.kit]
        elif args.data_object:
            globals_args = ['--game-object', obj, '--data-object', args.data_object]
        run('check_mac_runtime.py', args.runtime_dir, '--output-dir', root/'runtime',
            *globals_args, *common)
        libraries = ['--runtime-dir', args.runtime_dir]
    if args.control_kit or args.control_object:
        build_controls(root/'controls', mac_resources(fork), args.runtime_dir,
                       args.control_kit, args.control_object, args.self_test)
    run('link_mac_code.py', '--object', obj, '--output-dir', root/'code', *libraries, *common)
    report = package(root, fork, args.self_test)
    print(f"{report['game_functions']} game functions, {report['game_bytes']:,} bytes.")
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
