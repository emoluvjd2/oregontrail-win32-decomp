"""Check independent platform includes and the two Windows compiler dependency lists."""

import argparse
from collections import defaultdict
import csv
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess

from check_readability import project_include
from win16.win16_sources import unit_source


TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parents[1]
WIN16 = ROOT / 'src/otwin16'
WIN32 = ROOT / 'src/otwin32'
MAC = ROOT / 'src/otmac'


def verify_hash(path, expected):
    if sha256(path.read_bytes()).hexdigest() != expected:
        raise ValueError(f'File changed since the Borland build: {path}')


def borland_includes(build):
    """Use dependency records from each object, including nested .inl files."""
    report = json.loads((build / 'match.json').read_text(encoding='utf-8'))
    includes = defaultdict(list)
    for unit, record in report['builds'].items():
        source = unit_source(WIN16, unit)
        verify_hash(source, record['source_sha256'])
        verify_hash(build / (unit + '.obj'), record['obj_sha256'])
        includes[source.resolve()].append(unit)
        for name in record['includes']:
            includes[(WIN16 / name).resolve()].append(unit)
    for name, digest in report['header_sha256'].items():
        path = (WIN16 / name).resolve()
        if path not in includes:
            raise ValueError(f'No object recorded a dependency on {path}')
        verify_hash(path, digest)
    return includes


def vc4_includes(vc):
    """Use /E line markers. A quoted include in an inactive arm is insufficient."""
    env = dict(os.environ, INCLUDE=str(vc / 'INCLUDE'),
               PATH=str(vc / 'BIN') + os.pathsep + os.environ['PATH'])
    with (TOOLS / 'vc4-tu-metadata.csv').open(encoding='utf-8-sig', newline='') as stream:
        extra = {row['source_path']: row['extra_compile_flags'].split()
                 for row in csv.DictReader(stream)}
    units = (TOOLS / 'vc4-exe-product-sources.txt').read_text(encoding='utf-8-sig')
    inputs = defaultdict(list)
    for source in units.splitlines():
        source = source.strip()
        if not source.startswith('src/'):
            continue
        args = [vc / 'BIN/CL.EXE', '/nologo', '/E', '/Gd', '/Zl', '/O2',
                *extra.get(source, []), ROOT / source]
        result = subprocess.run(args, env=env, cwd=ROOT, capture_output=True)
        if result.returncode:
            raise ValueError(f'{source}: {result.stderr.decode("latin1")}')
        names = set(re.findall(rb'^#line\s+\d+\s+"([^"]+)"', result.stdout, re.M))
        if not names:
            raise ValueError(f'Missing VC4 line markers in {source}')
        seen = set()
        for name in names:
            path = Path(os.fsdecode(name.replace(b'\\\\', b'\\')))
            if not path.is_absolute():
                path = ROOT / path
            if path.is_relative_to(ROOT / 'src'):
                seen.add(path.resolve())
        if (ROOT / source).resolve() not in seen:
            raise ValueError(f"Missing VC4 source marker for {source}")
        for path in seen:
            inputs[path].append(source)
    return inputs


def check_local(tree, path):
    if not path.is_relative_to(tree) or not path.is_file():
        raise ValueError(f'{tree.name} has a missing or external dependency: {path}')


def check_tree(tree):
    # Also check inactive conditional arms, which dependency reports omit.
    pattern = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
    # MPW Asm accepts a quoted or bare file name after INCLUDE.
    asm_includes = re.compile(r'''^\s*INCLUDE[ \t]+(?:["']([^"'\r\n]+)["']|([^\s;]+))''',
                              re.I | re.M)
    sources = 0
    for path in tree.rglob('*'):
        assembly = path.suffix.lower() == '.a'
        rez = tree == MAC and path.suffix.lower() == '.r'
        if not (assembly or rez) and path.suffix.lower() not in ('.c', '.cpp', '.h', '.hpp', '.inl'):
            continue
        check_local(tree, path.resolve())
        source = path.read_text('latin1')
        if assembly:
            for quoted, bare in asm_includes.findall(source):
                check_local(tree, (path.parent / (quoted or bare)).resolve())
        for target in pattern.findall(source):
            check_local(tree, project_include(path, target))
        sources += 1
    if not sources:
        raise ValueError(f'Empty source tree: {tree}')
    print(f'{tree.name} checked {sources} files for local includes.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', nargs='?', type=Path, help='BC5 directory containing match.json')
    parser.add_argument('--vc-tools-root', type=Path, help='Preprocess Win32 product sources with VC4')
    parser.add_argument('-o', '--output', type=Path, help='Write compiler input hashes and consumers')
    args = parser.parse_args()
    for tree in (WIN16, WIN32, MAC):
        check_tree(tree)
    for tree in ('otmac10', 'otmac12'):
        check_tree(ROOT/'src'/tree)
    reports = {}
    if args.build:
        reports[WIN16] = borland_includes(args.build)
    if args.vc_tools_root:
        reports[WIN32] = vc4_includes(args.vc_tools_root.resolve())
    files = {}
    for tree, consumers in reports.items():
        for path, units in sorted(consumers.items()):
            check_local(tree, path)
            key = path.relative_to(ROOT).as_posix()
            files[key] = dict(sha256=sha256(path.read_bytes()).hexdigest(),
                              units=sorted(set(units)))
        print(f'{tree.name} verified {len(consumers)} compiler input files.')
    if args.output:
        if not reports:
            parser.error('--output requires compiler inputs')
        args.output.write_text(json.dumps(files, indent=2) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
