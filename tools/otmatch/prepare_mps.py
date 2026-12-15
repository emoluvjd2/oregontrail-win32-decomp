"""Apply the local MPW extended precision rounding change to a clean mps checkout."""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path

UPSTREAM = '6726360f8ce780ea044716547efc246be7607ea056600a006e5e4916a28f5be3'
PATCHED = '4ef81f850f1f05c0cdd41f111870c7c1563b6d863b500ffa7095f07d348d7ffa'

ROUND_EXTENDED = b"""\t// A final extended result needs no sticky low bit for later narrowing.
\t// Every 19-digit significand and every 10^n for 0 <= n <= 27 fits
\t// exactly in the 64-bit significand. Round once in the requested format.
\tif toExtended && !truncatedNonzero && decimalExp >= -27 && decimalExp <= 27 &&
\t\tgetFPState()&0x6060 == 0 {
\t\tf := Float{sign, 0x403e, decimalMant}
\t\tif decimalExp < 0 {
\t\t\treturn reenter2(0x0006, f, exp10(decimalExp)) // FDIVX
\t\t}
\t\treturn reenter2(0x0004, f, exp10(decimalExp)) // FMULX
\t}
"""


def transform(data):
    if sha256(data).hexdigest() != UPSTREAM:
        raise ValueError('Expected the unmodified sane.go version listed in the MPW build notes')
    lines = data.splitlines(keepends=True)
    # Pass the target format from the conversion opcode to the decimal routine.
    # Source line numbers refer only to the verified version above.
    lines[172] = lines[172].replace(b')', b', opword&0x3800 == 0)')
    lines[1000] = lines[1000].replace(b')', b', toExtended bool)')
    lines.insert(1064, ROUND_EXTENDED)
    result = b''.join(lines)
    if sha256(result).hexdigest() != PATCHED:
        raise ValueError('Unexpected mps transformation')
    return result


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='sane.go in the local mps build directory')
    path = parser.parse_args().source
    path.write_bytes(transform(path.read_bytes()))
