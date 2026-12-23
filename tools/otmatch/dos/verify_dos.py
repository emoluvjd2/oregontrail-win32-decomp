"""Identify an installed Oregon Trail Deluxe EXE or compare a separate build."""
import argparse
from datetime import date
from hashlib import sha256
from itertools import zip_longest
from pathlib import Path
from struct import unpack_from


DOS_EXES = {
    'dos30': 'defd76fa6851874e3b1255ac5d25b091aeaa18aa490bce735d71c0f8805f98ef',
    'dos301': '4becebd111eceae0dc4b454ddf958477584af6cacaf98afb31ee3b0dc5c8ed52',
    'dosdemo': '82d70ad29ce6bfcbeeb30d828081edfc264ffe1350683af40345e3b3d64d2b3f',
}


def regions(original):
    """Use the known original's offsets even when the new MZ header differs."""
    # DOS loads the bytes after the header up to the end of the last page.
    # A zero remainder means the last page is full. The Borland overlay
    # manager reads the appended FBOV directory and code separately.
    last, pages, _, paragraphs = unpack_from('<4H', original, 2)
    start = paragraphs * 16
    end = (pages - 1) * 512 + (last or 512)
    if original[:2] != b'MZ' or original[end:end+4] != b'FBOV':
        raise ValueError('Expected a DOS MZ image followed by Borland overlays')
    return (('MZ header', 0, start), ('load image', start, end),
            ('FBOV overlays', end, len(original)))


def segment_table(image):
    """The FBOV header points back into the resident part of the file."""
    _, start, end = regions(image)[1]
    if end + 16 > len(image):
        raise ValueError('Truncated FBOV header')
    table, count = unpack_from('<II', image, end + 8)
    if not count or table < start or table + 8 * count > end:
        raise ValueError('Invalid segment table')
    return start, end, table, count


def link_info(image):
    """Read TLINK's original output name and calendar date, ignoring map name residue."""
    _, end, table, count = segment_table(image)
    record = table + 8 * count
    if record + 16 > end:
        raise ValueError('Truncated link information')
    name, day, month, year = unpack_from('<12sBBH', image, record)
    return name.split(b'\0', 1)[0].decode('ascii'), date(year, month, day)


def verify_dos(target, original, output, *, identify=False):
    """Recognize the requested release before measuring any differences."""
    if identify and output is not None:
        raise ValueError('Choose either input identification or build verification')
    try:
        if not original.is_file():
            print(target, 'missing installed OREGON.EXE')
            return False
        reference = original.read_bytes()
        if sha256(reference).hexdigest() != DOS_EXES[target]:
            print(target, 'unrecognized original, check the edition')
            return False
        parts = regions(reference)
        if identify:
            print(target, 'recognized installed OREGON.EXE,', len(reference), 'bytes')
            name, linked = link_info(reference)
            print('Linked as', name, 'on', linked)
            for name, start, end in parts:
                print(name, end - start, 'bytes')
            return True
        if output is None or not output.is_file():
            print(target, 'missing output')
            return False
        if original.samefile(output):
            print(target, 'original and output are the same file')
            return False
        candidate = output.read_bytes()
    except OSError as error:
        print(target, 'cannot read file', error.strerror)
        return False

    # Group differences by original file position. Never realign the code,
    # skip relocation records or ignore bytes beyond the last overlay.
    total = max(0, len(candidate) - len(reference))
    for name, start, end in parts:
        count = sum(a != b for a, b in zip_longest(reference[start:end], candidate[start:end]))
        print(name, end - start, 'bytes,', count, 'differing')
        total += count
    if candidate == reference:
        print(target, 'OREGON.EXE exact,', len(reference), 'bytes')
        return True
    first = next(i for i, (a, b) in enumerate(zip_longest(reference, candidate)) if a != b)
    print(target, total, 'differing bytes, first at', hex(first),
          'length change', len(candidate) - len(reference))
    return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', choices=DOS_EXES)
    parser.add_argument('--original', type=Path, required=True, help='Installed OREGON.EXE')
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--identify', action='store_true', help='Check the original only')
    mode.add_argument('--output', type=Path, help='Rebuilt OREGON.EXE')
    args = parser.parse_args()
    passed = verify_dos(args.target, args.original, args.output, identify=args.identify)
    return 0 if passed else 1


if __name__ == '__main__':
    raise SystemExit(main())
