"""Find source constructs that exclude a unit from the readability goal.

Count tokens in project code, including quoted project headers. Count each
file once even if several translation units include it. This is a necessary
check only. Passing it cannot establish readability or binary identity.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = Path(__file__).with_name('vc4-exe-product-sources.txt')
INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
WORDS = ('extern', 'reinterpret_cast', 'register')
LEX = re.compile(
    r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'
    r"'(?:\\.|[^'\\])*'|\b(?P<word>extern|reinterpret_cast|register)\b", re.S)


def inspect_source(text):
    hits = {word: [] for word in WORDS}
    # Keep newlines and quoted include names when stripping comments.
    def visit(match):
        if match['word']:
            hits[match['word']].append(text.count('\n', 0, match.start()) + 1)
        if match[0].startswith('/'):
            return ' ' + '\n' * match[0].count('\n')
        return match[0]

    code = LEX.sub(visit, text)
    return {k: v for k, v in hits.items() if v}, INCLUDE.findall(code)


def project_include(path, name):
    """Resolve quoted headers as the corresponding compiler guest does."""
    dependency = path.parent / name
    mac = ROOT / 'src/otmac'
    if name == 'unpack_tables.h' and path.is_relative_to(mac):
        # Both C units see the same header in MPW's include directory.
        header = (mac / name).resolve()
        if dependency.exists() and dependency.resolve() != header:
            raise ValueError(f'Shadowed MPW input: {dependency}')
        return header
    return dependency.resolve()


def source_files(units):
    files = {}
    includes = {}
    pending = set(units)
    while pending:
        path = pending.pop()
        if path in files:
            continue
        hits, names = inspect_source(path.read_text(encoding='latin1'))
        files[path] = hits
        includes[path] = [project_include(path, name) for name in names]
        pending.update(includes[path])

    return files, includes


def audit(units, root=ROOT):
    files, includes = source_files(units)

    def label(path):
        return path.relative_to(root).as_posix()

    blocked = {}
    for path in sorted(units):
        seen = set()
        pending = {path}
        while pending:
            item = pending.pop()
            seen.add(item)
            pending.update(set(includes[item]) - seen)
        offenders = sorted(label(p) for p in seen if files[p])
        if offenders:
            blocked[label(path)] = offenders

    def counts(paths):
        total = Counter({word: 0 for word in WORDS})
        for path in paths:
            total.update({word: len(lines) for word, lines in files[path].items()})
        return dict(total)

    return dict(units=len(units), files=len(files), blocked_units=len(blocked),
                cpp_tokens=counts(units), project_tokens=counts(files),
                locations={label(p): files[p] for p in sorted(files) if files[p]},
                blocked_by=blocked)


def directory_units(tree):
    units = {p for p in (ROOT / 'src' / tree).rglob('*')
             if p.suffix.lower() in ('.c', '.cpp') and p.is_file()}
    if not units:
        raise ValueError(f'No C or C++ sources in {tree}')
    return units


def source_units():
    """Windows inputs used by the separate comment and pragma inventory."""
    sources = [s.strip() for s in MANIFEST.read_text(encoding='utf-8-sig').splitlines()
               if s.strip() and not s.lstrip().startswith('#')]
    products = {ROOT / s for s in sources}
    if not products or len(products) != len(sources):
        raise ValueError('Missing or duplicate source roots')
    return products, directory_units('otwin16')


def grouped_modules(folder):
    """Check the project text seen by BCC after grouping the Win16 sources."""
    folder = folder.resolve(strict=True)
    modules = set(folder.glob('*.cpp'))
    if len(modules) != 33:
        raise ValueError(f'Expected 33 grouped Win16 modules in {folder}')
    return audit(modules, root=folder)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--bc31-modules', type=Path,
                     help='Check just Win16, including all 33 generated modules and their quoted includes')
    cli.add_argument('-o', '--output', type=Path, help='Write file and line details as JSON')
    args = cli.parse_args()
    if args.bc31_modules:
        results = dict(win31=audit(directory_units('otwin16')),
                       win31_grouped=grouped_modules(args.bc31_modules))
    else:
        products, win16 = source_units()
        results = dict(win95_exe=audit(products), win31=audit(win16),
                       mac=audit(directory_units('otmac')))
        for tree in ('otmac10', 'otmac12'):
            results[tree[2:]] = audit(directory_units(tree))
    for name, info in results.items():
        print(f"{name}  {info['blocked_units']}/{info['units']} units contain or include "
              f"excluded constructs. Project tokens {info['project_tokens']}")
    if args.output:
        args.output.write_text(json.dumps(results, indent=2) + '\n', encoding='utf-8')
    return int(any(info['blocked_units'] for info in results.values()))


if __name__ == '__main__':
    raise SystemExit(main())
