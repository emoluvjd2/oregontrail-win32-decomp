"""Preserve the supplied release symbols in a separate Win16 distribution copy.

This is packaging, never a compiler or function match. Use TDSTRIP -s on a
disposable copy of the original in DOS, or use extract below without modifying
the original. The package command accepts a standalone TDS, not a reference EXE.
The TLINK output keeps its own symbols for debugging the reconstructed sources.
"""
import argparse
import json
from pathlib import Path
import struct

from check_bc31_link import CD_EXE
from dump_otwin16_debug import BorlandDebug
from match_win16 import check, digest


# The end of the NE image is followed by the 16-byte NB02 directory, a
# standalone Borland FB52 symbol file, then the eight-byte NB02 trailer.
NE_SIZE = 4_119_552
NE_SHA = 'd6b0567874d1cfb30d8b73cc8dcf0cded03f1692e837fdf6b80d088bfcdd16b2'
TDS_SHA = 'c0fd0bca242297b7401f30cad322c6402fdead60a60d69f65066c94672fc270f'
DIRECTORY = b'NB02' + b'\xff'*12


def release_symbols(data):
    check(digest(data) == CD_EXE, 'Expected the Windows 3.1 CD executable')
    db = BorlandDebug(data)
    check(db.start == NE_SIZE and data[db.start:db.start+16] == DIRECTORY,
          'Unexpected release symbol directory')
    check(len(db.symbol_lines()) == 10815, 'Incomplete release browser information')
    result = data[db.start+16:-8]
    check(digest(result) == TDS_SHA, 'Release symbols differ from TDSTRIP output')
    return result


def package(linked, tds):
    """Bind historical symbol data only after every non-debug byte matches."""
    check(digest(tds) == TDS_SHA, 'Expected the standalone CD symbol file')
    check(digest(linked[:NE_SIZE]) == NE_SHA, 'Different linked NE image')
    signature, size = struct.unpack_from('<4sI', linked, len(linked)-8)
    check(signature == b'NB02' and size == len(linked)-NE_SIZE and
          linked[NE_SIZE:NE_SIZE+16] == DIRECTORY, 'Unexpected linked symbol directory')
    header_end = NE_SIZE + len(DIRECTORY)
    result = linked[:header_end] + tds + struct.pack('<4sI', signature, len(tds)+24)
    check(digest(result) == CD_EXE, 'Release copy differs from the CD')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    extract = commands.add_parser('extract', help='Read only the original debug symbol payload')
    extract.add_argument('original', type=Path)
    extract.add_argument('symbols', type=Path, help='New standalone .tds path')
    bind = commands.add_parser('package', help='Create a separate copy with the CD symbols')
    bind.add_argument('build', type=Path, help='build_bc31.py output with build.json')
    bind.add_argument('symbols', type=Path, help='Original OREGON.TDS extracted separately')
    args = parser.parse_args()
    if args.command == 'extract':
        check(args.symbols.suffix.lower() == '.tds', 'Expected a .tds output path')
        symbols = release_symbols(args.original.read_bytes())
        with args.symbols.open('xb') as f:
            f.write(symbols)
        print(f'Extracted {len(symbols):,} debug bytes from the CD into {args.symbols}')
        return

    build = json.loads((args.build/'build.json').read_text())
    linked = (args.build/'link/oregon.exe').read_bytes()
    check(build['original_sha256'] == CD_EXE and build['image']['sha256'] == digest(linked)
          and build['image']['exact_before_debug'] and
          build['linked']['same_address_and_bytes'] == build['linked']['scopes'] == 545,
          'Need a verified 545-function link matching the full NE image')
    symbols = args.symbols.read_bytes()
    result = package(linked, symbols)
    output = args.build/'release'
    output.mkdir()
    (output/'OREGON.EXE').write_bytes(result)
    report = dict(rebuilt_ne_bytes=NE_SIZE, rebuilt_ne_sha256=NE_SHA,
                  linker_sha256=digest(linked), generated_debug_bytes=len(linked)-NE_SIZE,
                  generated_file_exact=linked == result,
                  preserved_cd_symbols=str(args.symbols), preserved_tds_bytes=len(symbols),
                  preserved_tds_sha256=digest(symbols), packaged_sha256=digest(result),
                  packaged_bytes=len(result))
    (output/'symbols.json').write_text(json.dumps(report, indent=2)+'\n')
    print(f'{output / "OREGON.EXE"} matches the CD with {len(symbols):,} preserved symbol bytes.')
    print('The independent compiler-generated debug information remains in link/OREGON.EXE.')


if __name__ == '__main__':
    main()
