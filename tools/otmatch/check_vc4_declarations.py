"""Measure VC4 instruction changes in disposable copies of the Win95 build inputs.

Compare .text sections in object order. The release comparison separately checks
relocations, data and the final files. Supply the expanded review-build/sources
directory if the project uses CD message templates. With --individual, test
one declaration at a time and list affected units relative to src/otwin32.
"""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import csv
import os
from pathlib import Path
import re
import struct
import subprocess
from tempfile import TemporaryDirectory

from check_readability import ROOT, source_files, source_units


TOOLS = Path(__file__).resolve().parent
WIN32 = ROOT / 'src/otwin32'
TRIALS = {
    'layout checks': re.compile(
        rb'^[ \t]*typedef\s+char\s+(\w+)\s*\[[^;]+\?\s*1\s*:\s*-1\s*\]\s*;', re.M),
    'pack directives': re.compile(rb'^[ \t]*#pragma pack\([^\r\n]*\)', re.M),
    'code_seg directives': re.compile(rb'^[ \t]*#pragma code_seg\([^\r\n]*\)', re.M),
}


def text_sections(obj):
    data = obj.read_bytes()
    machine, count, _, _, _, optional = struct.unpack_from('<HHIIIH', data)
    if machine != 0x14c or optional:
        raise ValueError(f'Expected an x86 COFF object in {obj}')
    sections = []
    for index in range(count):
        name, size, offset = struct.unpack_from('<8s8xII', data, 20 + 40 * index)
        if name.rstrip(b'\0') == b'.text':
            if offset + size > len(data):
                raise ValueError(f'Truncated code section in {obj}')
            sections.append(data[offset:offset + size])
    return sections


def individual_checks(folder, pool, compile_unit, control, sources, dependencies, output):
    """Remove exactly one declaration at a time, keeping paths and lines fixed."""
    consumers = {path: [] for path in sources}
    for unit in sorted(control):
        pending, seen = [WIN32 / unit], set()
        while pending:
            path = pending.pop()
            if path in seen:
                continue
            seen.add(path)
            consumers[path.relative_to(WIN32)].append(unit)
            pending.extend(dependencies[path])

    results = []
    for path, data in sorted(sources.items()):
        for match in TRIALS['layout checks'].finditer(data):
            # Wait for all consumers before restoring a shared header.
            replacement = b'\n' * match[0].count(b'\n')
            target = folder / path
            target.write_bytes(data[:match.start()] + replacement + data[match.end():])
            units = consumers[path]
            try:
                tested = list(pool.map(compile_unit, units))
            finally:
                target.write_bytes(data)
            changed = [u.as_posix() for u, code in zip(units, tested) if code != control[u]]
            results.append(dict(file=path.as_posix(), assertion=match[1].decode('ascii'),
                                consumers=len(units), changed=len(changed),
                                affected_units=' '.join(changed)))

    if not results:
        print('No layout assertions found.')
        return
    with output.open('x', encoding='utf-8', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=results[0].keys())
        writer.writeheader()
        writer.writerows(results)
    count = sum(row['consumers'] for row in results)
    changed = sum(bool(row['changed']) for row in results)
    print(f"{len(results)} assertions, {count} consumer tests. "
          f"{changed} assertions changed code when removed individually.")


def compare(vc, inputs, jobs, individual=None):
    env = dict(os.environ, INCLUDE=str(vc / 'INCLUDE'),
               PATH=str(vc / 'BIN') + os.pathsep + os.environ['PATH'])
    env.pop('CL', None)
    env.pop('_CL_', None)
    with (TOOLS / 'vc4-tu-metadata.csv').open(encoding='utf-8-sig', newline='') as stream:
        flags = {Path(row['source_path']).relative_to('src/otwin32'):
                 row['extra_compile_flags'].split() for row in csv.DictReader(stream)}
    products, _ = source_units()
    project, dependencies = source_files(products)
    files = [path.relative_to(WIN32) for path in project]
    sources = {name: (inputs / name).read_bytes() for name in files}
    units = sorted(path.relative_to(WIN32) for path in products)
    if any(b'OT_TEXT_' in data for data in sources.values()):
        raise ValueError('Use the expanded review-build/sources directory as --sources')

    def compile_unit(name):
        source = folder / name
        obj = source.with_suffix('.obj')
        args = [vc / 'BIN/CL.EXE', '/nologo', '/c', '/Gd', '/Zl', '/O2',
                *flags.get(name, []), '/Fo' + str(obj), source]
        result = subprocess.run(args, cwd=source.parent, env=env, capture_output=True)
        if result.returncode:
            diagnostic = (result.stdout + result.stderr).decode('latin1')
            if trial == 'pack directives' and 'error C2118:' in diagnostic:
                return 'layout rejected (C2118)'
            raise RuntimeError(f'{name} in {trial}\n{diagnostic}')
        return text_sections(obj)

    # Keep paths and line numbers stable. Start each trial with the same
    # declarations, including those in shared headers.
    with TemporaryDirectory() as tmp, ThreadPoolExecutor(max_workers=jobs) as pool:
        folder = Path(tmp)
        trial = 'control'
        for name, data in sources.items():
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_bytes(data)
        control = dict(zip(units, pool.map(compile_unit, units)))
        if individual:
            trial = 'individual assertion'
            individual_checks(folder, pool, compile_unit, control, sources, dependencies, individual)
            return
        for trial, pattern in TRIALS.items():
            removals = 0
            for name, data in sources.items():
                modified, count = pattern.subn(lambda m: b'\n' * m[0].count(b'\n'), data)
                (folder / name).write_bytes(modified)
                removals += count
            counts = Counter()
            for name, result in zip(units, pool.map(compile_unit, units)):
                if isinstance(result, str):
                    status = result
                else:
                    status = 'unchanged' if control[name] == result else 'changed'
                if status != 'unchanged':
                    print(f'  {name.as_posix()}  {status}')
                counts[status] += 1
            print(f'Removed {removals} {trial} from {len(units)} units. {dict(counts)}')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--vc4', required=True, type=Path, help='Visual C++ 4.0 installation')
    cli.add_argument('--sources', type=Path, default=WIN32, help='Expanded Win95 source tree')
    cli.add_argument('--jobs', type=int, default=2, help='Maximum concurrent compilers')
    cli.add_argument('--individual', type=Path, metavar='NEW_CSV',
                     help='Test each layout check separately and write a new CSV instead of group totals')
    args = cli.parse_args()
    if args.individual and (args.individual.suffix.lower() != '.csv' or args.individual.exists()):
        cli.error('--individual needs a new .csv file')
    compare(args.vc4.resolve(), args.sources.resolve(), args.jobs, args.individual)
