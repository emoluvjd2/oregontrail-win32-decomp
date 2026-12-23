"""Find source constructs that exclude a unit from the readability goal.

Count tokens in project code, including quoted project headers. Count each
file once even if several translation units include it. Win16 uses extern
for shared data and C linkage verified against the CD debug information.
DOS permits only the listed declarations for shared storage across overlays.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
WIN16 = ROOT / 'src/otwin16'
DOS = ROOT / 'src/otdos'
# The startup code writes these variables and other overlays read them.
# Keep the list specific to the declarations with documented evidence.
DOS_SHARED = {
    DOS / 'screen.h': {
        'extern int screenDepth;',
        'extern int imageMemory;',
        'extern struct Archive archive;',
        'extern struct Font *fonts[];',
        'extern char palette256[256][3], palette16[16][3];',
        'extern int black, brown, white;',
        'extern int colors[16];',
    },
    DOS / 'game.h': {'extern int journalDay;', 'extern int tradeSelection;'},
    DOS / 'sound.h': {'extern struct Sample beep;',
                      'extern struct Settings settings;',
                      'extern int soundEnabled, musicEnabled;'},
    DOS / 'product.h': {'extern struct Product product;'},
    DOS / 'startup.h': {
        'extern int originalDrive;',
        'extern char originalDirectory[];',
        'extern int showDiskErrors;',
        'extern int driveNotReady;',
        'extern void *xmsBuffer;',
        'extern void *musicDriver, *instrumentBank;',
        'extern char SaveDirectory[128];',
    },
}
MANIFEST = Path(__file__).with_name('vc4-exe-product-sources.txt')
INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)
WORDS = ('extern', 'reinterpret_cast', 'register')
LEX = re.compile(
    r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'
    r"'(?:\\.|[^'\\])*'|\b(?P<word>extern|reinterpret_cast|register)\b", re.S)
# Recognize the game's direct data declarations and C linkage forms.
# A preprocessor alias or an initialized definition still needs review.
DECLARATION = re.compile(
    r'extern\s+(?:"C"\s*(?:\{|\w[\w\s*]*\()|\w[\w\s*,\[\]]*;)')


def inspect_source(text, *, declarations=None):
    hits = {word: [] for word in WORDS}
    # Keep newlines and quoted include names when stripping comments.
    def visit(match):
        if match['word']:
            pos = match.start()
            line = text.count('\n', 0, pos) + 1
            hits[match['word']].append(line)
            if declarations is not None and DECLARATION.match(text, pos):
                # A continued #define can put the keyword on a line by itself.
                prefix = text[:pos].replace('\\\n', '').rpartition('\n')[2].strip()
                if not prefix or (prefix.endswith(';') and not prefix.startswith('#')):
                    declarations.append(line)
        if match[0].startswith('/'):
            return ' ' + '\n' * match[0].count('\n')
        return match[0]

    code = LEX.sub(visit, text)
    return {k: v for k, v in hits.items() if v}, INCLUDE.findall(code)


def project_include(path, name):
    """Resolve quoted headers as the corresponding compiler guest does."""
    dependency = path.parent / name
    if name == 'constants.h' and path.parent == ROOT / 'src/otwin16':
        # The Borland project stages the same header under both spellings.
        if dependency.exists():
            raise ValueError(f'Shadowed Borland input: {dependency}')
        return (path.parent / 'constant.h').resolve()
    mac = ROOT / 'src/otmac'
    if name == 'unpack_tables.h' and path.is_relative_to(mac):
        # Both C units see the same header in MPW's include directory.
        header = (mac / name).resolve()
        if dependency.exists() and dependency.resolve() != header:
            raise ValueError(f'Shadowed MPW input: {dependency}')
        return header
    return dependency.resolve()


def source_files(units, *, declarations=None):
    files = {}
    includes = {}
    pending = set(units)
    while pending:
        path = pending.pop()
        if path in files:
            continue
        lines = [] if declarations is not None else None
        hits, names = inspect_source(path.read_text(encoding='latin1'), declarations=lines)
        if lines:
            declarations[path] = lines
        files[path] = hits
        includes[path] = [project_include(path, name) for name in names]
        pending.update(includes[path])

    return files, includes


def audit(units, root=ROOT, *, borland=None):
    declarations = {}
    files, includes = source_files(units, declarations=declarations if borland else None)

    def label(path):
        return path.relative_to(root).as_posix()

    # Only the game modules and their headers use Borland's recovered
    # declarations. Keep the full token counts and line numbers for review.
    allowed = {p: lines for p, lines in declarations.items()
               if p.parent == borland and p.suffix.lower() in ('.cpp', '.h')}
    dos_shared = {}
    for path in DOS_SHARED.keys() & files.keys():
        source = path.read_text(encoding='latin1').splitlines()
        dos_shared[path] = [n for n in files[path].get('extern', [])
                            if source[n - 1].strip() in DOS_SHARED[path]]

    blocked = {}
    for path in sorted(units):
        seen = set()
        pending = {path}
        while pending:
            item = pending.pop()
            seen.add(item)
            pending.update(set(includes[item]) - seen)
        game = path.parent == borland and path.suffix.lower() == '.cpp'
        offenders = []
        for item in sorted(seen):
            excluded = set(files[item])
            if game and item in allowed and files[item]['extern'] == allowed[item]:
                excluded.discard('extern')
            if (path.parent == DOS and item in dos_shared and
                    files[item].get('extern') == dos_shared[item]):
                excluded.discard('extern')
            if excluded:
                offenders.append(label(item))
        if offenders:
            blocked[label(path)] = offenders

    def counts(paths):
        total = Counter({word: 0 for word in WORDS})
        for path in paths:
            total.update({word: len(lines) for word, lines in files[path].items()})
        return dict(total)

    return dict(units=len(units), files=len(files), blocked_units=len(blocked),
                cpp_tokens=counts(units), project_tokens=counts(files),
                win16_extern={label(p): allowed[p] for p in sorted(allowed)},
                dos_extern={label(p): dos_shared[p] for p in sorted(dos_shared)},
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
    """Check all 33 DOS modules after inserting the private messages."""
    folder = folder.resolve(strict=True)
    modules = set(folder.glob('*.cpp'))
    if len(modules) != 33:
        raise ValueError(f'Expected 33 grouped Win16 modules in {folder}')
    return audit(modules, root=folder, borland=folder)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--bc31-modules', type=Path,
                     help='Check Win16, including the 33 staged modules and their quoted includes')
    cli.add_argument('-o', '--output', type=Path, help='Write file and line details as JSON')
    args = cli.parse_args()
    if args.bc31_modules:
        results = dict(win31=audit(directory_units('otwin16'), borland=WIN16),
                       win31_grouped=grouped_modules(args.bc31_modules))
    else:
        products, win16 = source_units()
        results = dict(win95_exe=audit(products), win31=audit(win16, borland=WIN16),
                       mac=audit(directory_units('otmac')))
        for tree in ('otmac10', 'otmac12', 'otdos'):
            results[tree[2:]] = audit(directory_units(tree))
    for name, info in results.items():
        print(f"{name}  {info['blocked_units']}/{info['units']} units contain or include "
              f"excluded constructs. Project tokens {info['project_tokens']}")
        if info['win16_extern']:
            uses = sum(map(len, info['win16_extern'].values()))
            print(f"  Win16 game declarations use extern {uses} times "
                  f"in {len(info['win16_extern'])} files.")
        if info['dos_extern']:
            uses = sum(map(len, info['dos_extern'].values()))
            print(f"  DOS game declarations use extern {uses} times "
                  f"in {len(info['dos_extern'])} files.")
    if args.output:
        args.output.write_text(json.dumps(results, indent=2) + '\n', encoding='utf-8')
    return int(any(info['blocked_units'] for info in results.values()))


if __name__ == '__main__':
    raise SystemExit(main())
