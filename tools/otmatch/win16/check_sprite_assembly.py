"""Audit the three reviewed Win16 sprite loops and their shared restore.

The CD has one ANIMATE.CPP line record per assembly instruction. An optional
Borland 3.1 link must reproduce those bytes and bind each record to its own
ANIMATE.CPP instruction at the original line and segment offset.
"""
import argparse
import json
from pathlib import Path
import re

from bc31 import segment
from check_bc31_link import CD_EXE, functions
from match_win16 import ROOT, check, digest

SOURCE = ROOT / 'src/otwin16/animate.cpp'
CLEAR = '@AnimationObject@ClearOffscreen$qm5Imageupzc'
COPY = '@AnimationObject@CopyObject$qm15AnimationObjectupzcm5Image'

# Include the labels, the C++ else between directions, and the shared pops.
APPROVED = {
    CLEAR: ('27:0661', 842, 4, 'daa300586d7797fc5441e8def6d69232f951778cc319f81f877ab4aed4b4646a'),
    COPY: ('27:09ab', 999, 7, '35642e04ef222bbd1697af57870709ee3fcceaad48c5d814c6e0cea61638bcca'),
}

# Segment 27 offsets, exclusive ends, and inclusive CD line runs. The compiler
# supplies the two-byte jump over the else at 0d44 (ANIMATE.CPP line 464).
SPANS = (
    (CLEAR, 'clear', 0x0962, 0x09a2, ((275, 278), (280, 282), (286, 294), (298, 300),
                                    (303, 307), (311, 314), (316, 319))),
    (COPY, 'forward', 0x0d0a, 0x0d44, ((426, 429), (431, 436), (440, 443), (447, 460))),
    (COPY, 'mirror', 0x0d46, 0x0d85, ((467, 470), (472, 477), (481, 484), (488, 502))),
    (COPY, 'restore', 0x0d85, 0x0d89, ((508, 511),)),
)

BLOCK = re.compile(r'^[ \t]*asm[ \t]*\{[ \t]*\n([^{}#]*)^[ \t]*\}', re.M)
FORBIDDEN = re.compile(r'\b(?:_*asm_*|_*emit_*|_*naked_*)\b|#\s*pragma\s+inline\b', re.I)


def strip_comments(text):
    # Preserve spelling inside quotes and physical source line numbers.
    pattern = r'''"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|//[^\n]*|/\*.*?\*/'''
    return re.sub(pattern, lambda m: re.sub(r'[^\n]', ' ', m[0]) if m[0].startswith('/')
                  else m[0], text, flags=re.S)


def source_lines(text):
    check('\\\n' not in text and '??/' not in text and '##' not in text,
          'Unexpected line splicing or token pasting')
    check('\x1a' not in text and '\0' not in text, 'Unexpected source terminator')
    code = strip_comments(text)
    check(not re.search(r'^\s*#\s*(?:define|undef)\b', code, re.M), 'Unexpected local macro')
    check(not FORBIDDEN.search(BLOCK.sub('', code)), 'Unapproved assembly or byte emission')
    checked, regions = {}, []
    for name, (_, _, count, approved) in APPROVED.items():
        method = name.split('@')[2].split('$')[0]
        declarations = list(re.finditer(
            rf'^void\s+AnimationObject::{method}\s*\([^#;{{}}]*\)\s*\{{', code, re.M))
        check(len(declarations) == 1, f'Missing or duplicate {method}')
        start = declarations[0].end()
        depth = 1
        for brace in re.finditer(r'[{}]', code[start:]):
            depth += 1 if brace[0] == '{' else -1
            if not depth:
                break
        check(depth == 0, f'Incomplete {method}')
        body = code[start:start+brace.start()]
        blocks = list(BLOCK.finditer(body))
        check(len(blocks) == count, f'Unexpected assembly block count in {method}')
        low, high = blocks[0].start(), blocks[-1].end()
        check('#' not in body, f'Unexpected preprocessor directive in {method}')
        regions.append((start+low, start+high))
        if name == COPY:
            check(re.search(r'if\s*\(\s*!\s*direction\s*\)\s*\{\s*$', body[:low]),
                  'Wrong sprite direction test')
        normalized = '\n'.join(' '.join(line.split()) for line in body[low:high].splitlines()
                               if line.strip())
        check(digest(normalized.encode('ascii')) == approved, f'Unapproved {method} loop')
        numbers = []
        for block in blocks:
            first = code.count('\n', 0, start+block.start(1))+1
            numbers.extend(first+i for i, line in enumerate(block[1].splitlines()) if line.strip())
        checked[name] = numbers
    check(len(BLOCK.findall(code)) == 11, 'Assembly outside the two approved methods')
    for label in re.finditer(r'^[ \t]*\w+\s*:(?!:)', code, re.M):
        check(any(lo <= label.start() < hi for lo, hi in regions), 'Unapproved label')
    return checked


def check_staged_source(staged, text):
    # ANIMATE has no private messages. Only line endings may change in DOS.
    check(staged.splitlines() == text.splitlines(), 'Changed ANIMATE.CPP input')


def audit(cd, image, lines, browser, module=None):
    check(digest(cd) == CD_EXE, 'Wrong CD executable')
    original = functions(cd, False)
    rebuilt = functions(image, True, browser=browser) if image is not None else None
    fixups = segment(image, 27)[2] if rebuilt else ()
    result = {}
    consumed = {CLEAR: 0, COPY: 0}
    if rebuilt:
        check(module and module.is_file(), 'Supply the compiled ANIMATE.CPP with --module')
        check_staged_source(module.read_text('latin1'), SOURCE.read_text('latin1'))
    for name, label, start, end, groups in SPANS:
        numbers = [n for lo, hi in groups for n in range(lo, hi+1)]
        pos = consumed[name]
        source = lines[name][pos:pos+len(numbers)]
        consumed[name] += len(numbers)
        check(len(source) == len(numbers), f'Wrong instruction count for {label}')
        address, size, _, _ = APPROVED[name]
        fn = original[name]
        check((fn['address'], fn['size']) == (address, size), 'Unexpected CD scope')
        records = [r for r in fn['lines'] if start <= r['offset'] < end]
        offsets = [r['offset'] for r in records]
        check([(r['source'], r['line']) for r in records] == [('ANIMATE.CPP', n) for n in numbers]
              and offsets[0] == start and offsets == sorted(set(offsets)), f'Wrong CD lines for {label}')
        at = fn['file_offset'] + start - fn['offset']
        code = cd[at:at+end-start]
        if rebuilt:
            check(not any(start <= record[2] < end for record in fixups),
                  f'Unexpected loader record in {label}')
            linked = rebuilt[name]
            check((linked['address'], linked['size']) == (address, size), 'Unexpected linked scope')
            actual = [(r['offset'], r['line'], r['source']) for r in linked['lines']
                      if start <= r['offset'] < end]
            check(source == numbers, f'Changed ANIMATE.CPP instruction lines for {label}')
            expected = [(offset, line, 'ANIMATE.CPP') for offset, line in zip(offsets, source)]
            check(actual == expected,
                  f'Wrong linked lines for {label}')
            at = linked['file_offset'] + start - linked['offset']
            check(image[at:at+len(code)] == code, f'Wrong linked bytes for {label}')
        result[label] = dict(start=f'27:{start:04x}', end_exclusive=f'27:{end:04x}',
                             instructions=len(numbers), bytes=len(code))
    check(consumed == {key: len(value) for key, value in lines.items()}, 'Extra instructions')
    return result


def self_test(cd, image, text, lines, browser, module=None):
    rejected = 0
    for before, after in (
            ('add si, 1', 'inc si'), ('forwardPixel:', 'extra:\n    forwardPixel:'),
            ('copy_pixel:', 'copy_row:'), ('asm {', 'extra:\n    asm {'),
            ('dec si', 'inc si'), ('jmp mirrorPixel', 'db 0'), ('pop es', 'pop ds'),
            ('if (!direction)', 'if (direction)'), ('asm {', 'asm { nop }\n    asm {'),
            ('void AnimationObject::CopyObject', 'void AnimationObject::Other'),
            ('#include "animate.h"', '_emit 0'), ('#include "animate.h"', '__asm nop'),
            ('#include "animate.h"', '__declspec(naked)')):
        check(before in text, 'Stale source control')
        try:
            source_lines(text.replace(before, after, 1))
        except ValueError:
            rejected += 1
        else:
            raise ValueError(f'Accepted changed source at {before}')
    if image:
        scopes = functions(image, True, browser=browser)
        staged = module.read_text('latin1')
        for before, after in (('void NEAR PASCAL __AHSHIFT(void);', ''),
                              ('#include "animate.h"', '#include "animate.h"\n#include "animate.h"'),
                              ('add si, 1', 'inc si')):
            check(before in staged, 'Stale staged source control')
            try:
                check_staged_source(staged.replace(before, after, 1), text)
            except ValueError:
                rejected += 1
            else:
                raise ValueError(f'Accepted changed staged source at {before}')
        for name, label, start, _, _ in SPANS:
            fn = scopes[name]
            altered = bytearray(image)
            altered[fn['file_offset'] + start - fn['offset']] ^= 1
            try:
                audit(cd, bytes(altered), lines, browser, module)
            except ValueError as error:
                check(str(error) == f'Wrong linked bytes for {label}', 'Unrelated rejection')
                rejected += 1
            else:
                raise ValueError(f'Accepted changed {label} bytes')
    return rejected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path, nargs='?', help='Optional linked Borland 3.1 OREGON.EXE')
    parser.add_argument('--original', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN/OREGON.EXE')
    parser.add_argument('--browser', action='store_true', help='Use a Borland -R link')
    parser.add_argument('--module', type=Path, help='Staged ANIMATE.CPP used to build this EXE')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    browser = args.browser
    module = args.module
    if args.image:
        if module is None:
            module = args.image.parent/'ANIMATE.CPP'
        check(not args.image.samefile(args.original), 'Supply a separate rebuilt image')
    for path in SOURCE.parent.rglob('*'):
        if path != SOURCE and path.suffix.lower() in ('.c', '.cpp', '.h', '.hpp', '.inc', '.inl'):
            code = path.read_text('latin1').replace('\\\n', '')
            check(not FORBIDDEN.search(strip_comments(code)), f'Unapproved assembly in {path}')
    text = SOURCE.read_text('latin1')
    lines = source_lines(text)
    cd = args.original.read_bytes()
    image = args.image.read_bytes() if args.image else None
    result = dict(linked=image is not None, spans=audit(cd, image, lines, browser, module))
    for key in ('bytes', 'instructions'):
        result[key] = sum(row[key] for row in result['spans'].values())
    if args.self_test:
        result['controls_rejected'] = self_test(cd, image, text, lines, browser, module)
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
