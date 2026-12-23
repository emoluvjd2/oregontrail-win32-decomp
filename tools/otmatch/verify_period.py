"""Compare existing period-tool outputs with known releases. Never run a build."""
import argparse
from hashlib import sha256
from pathlib import Path
from struct import unpack_from

from dos.verify_dos import DOS_EXES, verify_dos
from verify_cd_images import IMAGES, compare_bytes

# The four CD roots have distinct Finder information in the reserved header.
CD_FORKS = {
    '1995': '6e1753f7f4360a44a45fbdfdb10d4be1ba79e7e9fe20fc4b3dc80fd89bb93564',
    '1996': '87d5d7ad0897aa4782e0b65edb645fdbf1c3e172e8edd26cd0ae83968d5c56bf',
    '1997': '833c67b5b21dad4fa7a466958e3b4067f7ec7402e0ba683dca871a1a7594a72c',
    '1999': '411c0c6726fbeb73f4161d5274f20d863c0d135562340728ec4dfc91ae0d7175',
}
FORKS = {
    'mac': tuple(CD_FORKS.values()),
    'mac10': ('8c116a888d3ad6d4b8ab3c3f06a6157be4ae9dff8221ef1b2945df9c3d4183f5',),
    'mac12': ('2a6d5d1091ba3f469b3d0cc7e3b5791de149340349059ced492a763705b1b216',),
    'mac13': ('583a3c137cdfd183d7d3375a7a414ebb06d5ee883e0f7ad624ee34c7c98f3b41',),
}


def mac_differences(original, candidate):
    """Group unequal positions using only the recognized original's layout.

    The whole-file comparison counts a missing or extra tail separately.
    Never follow pointers in a possibly unfinished candidate.
    """
    def count(start, end):
        a, b = original[start:end], candidate[start:end]
        return 0 if a == b else sum(x != y for x, y in zip(a, b))

    data, directory = unpack_from('>II', original)
    # Each type gives a count minus one and an offset from the type list.
    # Each 12-byte reference ends with a four-byte memory handle.
    types = directory + unpack_from('>H', original, directory + 24)[0]
    type_count = unpack_from('>h', original, types)[0] + 1
    handles = 0
    for i in range(type_count):
        entry = types + 2 + i * 8
        last, offset = unpack_from('>hH', original, entry + 4)
        for j in range(last + 1):
            handle = types + offset + j * 12 + 8
            handles += count(handle, handle + 4)

    # These editions have a 78-byte HFS recovery record at offset 48.
    # The map begins with a copy of the header, then a link and file number.
    return {
        'fork header': count(0, 16),
        'HFS file record': count(48, 126),
        'other reserved bytes': count(16, 48) + count(126, data),
        'resource data': count(data, directory),
        'next map pointer': count(directory + 16, directory + 20),
        'file reference': count(directory + 20, directory + 22),
        'saved handles': handles,
        'rest of map': (count(directory, directory + 16)
                        + count(directory + 22, len(original)) - handles),
    }


def check(label, candidate, original=None, digests=(), *, resource_fork=False):
    """Only the known empty Mac data forks have no separate reference file."""
    try:
        if not candidate.is_file():
            print(label, 'missing output')
            return False
        reference = b''
        if original is not None:
            if not original.is_file():
                print(label, 'missing original')
                return False
            if original.samefile(candidate):
                print(label, 'original and output are the same file')
                return False
            reference = original.read_bytes()
            if sha256(reference).hexdigest() not in digests:
                print(label, 'unrecognized original, check the edition')
                return False
        data = candidate.read_bytes()
        result = compare_bytes(reference, data)
    except OSError as error:
        print(label, 'cannot read file', error.strerror)
        return False
    if result['exact']:
        print(label, 'exact,', len(reference), 'bytes')
    else:
        print(label, result['different_bytes'], 'differing bytes, first at',
              hex(result['first_difference']), 'length change', result['length_delta'])
        if resource_fork and result['different_in_common_extent']:
            print('  Differences at shared offsets in the original layout')
            for name, count in mac_differences(reference, data).items():
                if count:
                    print('   ', name, count)
    return result['exact']


def windows(target, out, media):
    win95 = target.startswith('win32')
    platform = 'win32' if win95 else 'win16'
    for part in ('dll', 'exe'):
        if target.endswith('-dll') and part != 'dll':
            continue
        name, digest = IMAGES[('win95_' if win95 else 'win31_') + part]
        filename = Path(name).name
        folder = out / platform
        if not win95:
            folder /= part
        yield check(filename, folder / filename.upper(), media / filename, (digest,))


def mac(target, out, original, digests):
    # A failed run may leave an empty directory alongside a previous success.
    # Never pick a successful run by timestamp or silently use an older one.
    runs = [p for p in (out / target).glob('mpw-*') if p.is_dir()]
    if len(runs) != 1:
        print(target, 'expected one MPW run, found', len(runs), 'under this output folder')
        yield False
        return
    yield check(target + ' resource fork', runs[0] / 'Trail.rsrc', original, digests,
                resource_fork=True)
    yield check(target + ' data fork', runs[0] / 'Trail.data')


def checks(target, args):
    if target == 'all':
        for platform in ('win32', 'win16', 'mac'):
            yield from checks(platform, args)
    elif target == 'cd11':
        out = args.out / 'cd11'
        yield from windows('win16', out, args.cd11 / 'OTWIN')
        yield from mac('mac', out, args.cd11 / 'Macintosh/resource/Oregon Trail CD',
                       (CD_FORKS['1995'],))
    elif target in DOS_EXES:
        yield verify_dos(target, getattr(args, target), args.out / target / 'OREGON.EXE')
    elif target in FORKS:
        yield from mac(target, args.out, getattr(args, target), FORKS[target])
    else:
        yield from windows(target, args.out, args.win32 if target.startswith('win32') else args.win16)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', choices=('all', 'cd11', 'win32', 'win32-dll',
                                           'win16', 'win16-dll', *FORKS, *DOS_EXES))
    parser.add_argument('--out', type=Path, default=Path('a/period'))
    parser.add_argument('--win32', type=Path, default=Path('Sample/Oregon Trail CD/OTWIN32'))
    parser.add_argument('--win16', type=Path, default=Path('Sample/Oregon Trail CD/OTWIN'))
    parser.add_argument('--cd11', type=Path, default=Path('a/media/cd11'))
    for target in DOS_EXES:
        parser.add_argument('--' + target, type=Path, help='Installed DOS OREGON.EXE')
    for target in FORKS:
        parser.add_argument('--' + target, type=Path, default=Path())
    args = parser.parse_args()
    args.dos30 = args.dos30 or Path('a/media/dos30/OREGON.EXE')
    args.dos301 = args.dos301 or Path('a/media/dos301/OREGON.EXE')
    args.dosdemo = args.dosdemo or args.cd11 / 'DOSDEMO/OTDOSD/OREGON.EXE'
    results = list(checks(args.target, args))  # Show every failure in the selected set.
    return 0 if results and all(results) else 1


if __name__ == '__main__':
    raise SystemExit(main())
