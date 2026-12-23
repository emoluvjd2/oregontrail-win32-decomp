"""Inventory comments and compiler directives in the recovered sources.

Uses the implementation files without an SDK. Counts are review aids only.
Requires tree-sitter and tree-sitter-cpp. No development kit is needed.
"""
import argparse
from collections import Counter
import csv
from pathlib import Path
import re

import tree_sitter
import tree_sitter_cpp

from check_readability import ROOT, directory_units, source_files, source_units


PRAGMA = re.compile(r'^[ \t]*#[ \t]*pragma[ \t]+(\w+)\b', re.M)
CONVENTION = re.compile(r'\b(?:far|near|pascal|_export|__pascal|__stdcall|__cdecl|'
                        r'FAR|PASCAL|CALLBACK|WINAPI|CDECL|APIENTRY|OTWIN_MODULE_INLINE)\b|__declspec\([^)]*\)')
ASSEMBLY = re.compile(r'\b(?:__asm|asm)\s*\{[^}]+\}')
BORLAND_ALTERNATIVES = re.compile(
    r'^#if __BORLANDC__ (>= 0x500|== 0x410)\n([^#]*?)^#else\n([^#]*?)^#endif\b', re.M)
FILE_NAME = r'[\w.]+\.(?:cpp|c|h)'
LINE_NUMBER = r'\d+(?:\s*[-–:]\s*\d+)?'
SEGMENT_OFFSET = r'Win16\s+\d+:[\da-f]{4}'
LOCATION = re.compile(
    rf'(?:{FILE_NAME}|(?:{FILE_NAME},?\s*)?(?:lines?\s*)?{LINE_NUMBER}'
    rf'(?:\s+and\s+{LINE_NUMBER})*'
    rf'|{FILE_NAME}(?:\.\s+[\w:]+|,)?\s+(?:\({SEGMENT_OFFSET}\)|{SEGMENT_OFFSET}))\.?', re.I)


def definitions(node):
    if node.type == 'function_definition':
        yield node
    elif node.type not in ('comment', 'compound_statement'):
        for child in node.named_children:
            yield from definitions(child)


def preceding(lines, start):
    i = start-1
    while i >= 0 and lines[i].strip().startswith('#pragma'):
        i -= 1
    comments = []
    while i >= 0 and lines[i].lstrip().startswith('//'):
        comments.append(lines[i].strip())
        i -= 1
    if not comments and i >= 0 and lines[i].rstrip().endswith('*/'):
        while i >= 0:
            comments.append(lines[i].strip())
            if '/*' in lines[i]:
                break
            i -= 1
    return ' '.join(reversed(comments))


def borland_branch(match):
    # A compiler-specific arm can supply just the condition or a label.
    # Parsing both alternatives together can hide subsequent functions.
    # Use the 3.1 arm and retain the original physical line numbers.
    condition, first, second = match.groups()
    if condition == '== 0x410':
        return '\n' + first + '\n' * (1 + second.count('\n'))
    return '\n' * (2 + first.count('\n')) + second


def inspect(parser, path, text):
    # Hide syntax specific to the two legacy compilers, keeping line numbers.
    source = BORLAND_ALTERNATIVES.sub(borland_branch, text)
    source = CONVENTION.sub('', source)
    source = ASSEMBLY.sub(lambda m: ';' + '\n'*m[0].count('\n'), source)
    tree = parser.parse(source.encode('latin1'))
    lines = text.splitlines()
    for fn in definitions(tree.root_node):
        decl = fn.child_by_field_name('declarator')
        body = fn.child_by_field_name('body')
        if not decl or not body or b'(' not in decl.text:
            continue
        start = fn.start_point.row
        title = preceding(lines, start)
        yield dict(path=path.relative_to(ROOT).as_posix(), line=start+1,
                   lines=fn.end_point.row-start+1, name=decl.text.decode('latin1').split('(')[0],
                   leading=title, location_only=bool(LOCATION.fullmatch(title.strip('/ '))),
                   inside=bool(re.search(rb'//|/\*', body.text)))


def summarize(label, rows, files):
    active = [row for row in rows if row['lines'] >= 10]
    medium = [row for row in rows if row['lines'] >= 50]
    long_rows = [row for row in rows if row['lines'] >= 100]
    print(f"{label}: {len(active)} definitions of 10+ lines, "
          f"{sum(bool(r['leading']) or r['inside'] for r in active)} with any comment, "
          f"{sum(r['inside'] for r in active)} with an internal comment.")
    print(f"  {len(medium)} definitions of 50+ lines, "
          f"{sum(r['inside'] for r in medium)} with an internal comment.")
    print(f"  {len(long_rows)} definitions of 100+ lines, "
          f"{sum(r['inside'] for r in long_rows)} with an internal comment.")
    for row in long_rows:
        if not row['inside']:
            print(f"  Review {row['path']}:{row['line']} {row['name']} ({row['lines']} lines)")
    directives = Counter(name for source in files.values() for name in PRAGMA.findall(source))
    print(f"  {sum(directives.values())} pragmas in "
          f"{sum(bool(PRAGMA.search(s)) for s in files.values())}/{len(files)} files.")
    print(' ', dict(sorted(directives.items())))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--csv', type=Path, help='Optional CSV of all definitions, including short ones')
    cli.add_argument('--all', action='store_true',
                     help='Include DOS and Mac C and report each platform separately')
    args = cli.parse_args()
    if args.csv and args.csv.suffix.lower() != '.csv':
        cli.error('Expected a CSV path')
    products, win16 = source_units()
    groups = [('Win95', products), ('Win16', win16)]
    if args.all:
        groups.append(('DOS Deluxe', directory_units('otdos')))
        groups.append(('Mac CD', directory_units('otmac')))
        groups.append(('Mac diskette 1.0', directory_units('otmac10')))
        groups.append(('Mac diskette 1.2 and demo 1.3', directory_units('otmac12')))
    parser = tree_sitter.Parser(tree_sitter.Language(tree_sitter_cpp.language()))
    rows = []
    files = {}
    for label, units in groups:
        paths = sorted(source_files(units)[0])
        sources = {path: path.read_text(encoding='latin1') for path in paths}
        start = len(rows)
        for path, text in sources.items():
            if path.suffix.lower() in ('.c', '.cpp', '.inl'):
                rows.extend(inspect(parser, path, text))
        if args.all:
            summarize(label, rows[start:], sources)
        files.update(sources)
    if args.csv:
        with args.csv.open('w', encoding='utf-8-sig', newline='') as stream:
            writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
            writer.writeheader()
            writer.writerows(rows)
    if args.all:
        return
    directives = Counter(name for source in files.values() for name in PRAGMA.findall(source))
    with_pragmas = sum(bool(PRAGMA.search(text)) for text in files.values())
    longer = [r for r in rows if r['lines'] >= 10]
    print(f"{len(longer)} definitions of ten or more lines, "
          f"{sum(bool(r['leading']) for r in longer)} with leading comments, "
          f"{sum(r['location_only'] for r in longer)} of those apparently location only.")
    print(f"{sum(r['inside'] for r in longer)} with comments inside, "
          f"{sum(not r['leading'] and not r['inside'] for r in longer)} with neither.")
    print(f"{sum(r['location_only'] and not r['inside'] for r in longer)} "
          "with just a source location and no comment inside.")
    print(f"{sum(directives.values())} pragma lines in {with_pragmas}/{len(files)} project files.")
    print(dict(sorted(directives.items())))


if __name__ == '__main__':
    main()
