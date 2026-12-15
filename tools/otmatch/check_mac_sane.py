"""Check MPW decimal-to-extended conversions against exact rational rounding."""
import argparse
from fractions import Fraction
from hashlib import sha256
from pathlib import Path
import struct
import tempfile

from check_mac_mpw import read_object
from check_mac_scopes import require
from mac_mpw_guest import compile_unit


# The final pair multiplied by ten lies halfway between consecutive
# representable values. The first rounds down and the second rounds up.
MANTISSAS = (1, -7, 43, 12345678, -987654321, 3689348814741910325, 3689348814741910327)
CASES = [(n, power) for power in range(-27, 28) for n in MANTISSAS]
SOURCE = 'a7b2d164700cad762c2787954eeed1324dc581b303106278d3c0725bc60d8728'


def expected(n, power):
    """Round once to the 64-bit significand of a normal 80-bit SANE value."""
    x = abs(n) * Fraction(10)**power
    exponent = x.numerator.bit_length() - x.denominator.bit_length()
    if x < Fraction(2)**exponent:
        exponent -= 1
    significand = round(x * Fraction(2)**(63-exponent))
    if significand == 1 << 64:
        significand >>= 1
        exponent += 1
    sign = 0x8000 if n < 0 else 0
    return struct.pack('>HQ', sign | (exponent+16383), significand)


def source():
    values = ',\n'.join(f'    {n}e{power}' for n, power in CASES)
    return f'extended decimalTrial[] = {{\n{values}\n}};\n'.encode('ascii')


def verify_decimals(obj):
    modules = read_object(obj)
    require(len(modules) == 1 and modules[0]['data'] and modules[0]['name'] == 'decimalTrial',
            'Unexpected MPW decimal modules')
    data = modules[0]['content']
    require(len(data) == 10*len(CASES), 'Wrong size of MPW extended array')
    for i, (n, power) in enumerate(CASES):
        require(data[i*10:(i+1)*10] == expected(n, power),
                f'Unexpected extended rounding for {n}e{power}')


def check_decimals(kit):
    src = source()
    require(sha256(src).hexdigest() == SOURCE, 'Changed decimal test source')
    with tempfile.TemporaryDirectory(prefix='mpw-decimals-') as path:
        obj = compile_unit(Path(path), kit, 'decimals', src, SOURCE, 3906)
    verify_decimals(obj)
    print(f'{len(CASES)} MPW extended constants match nearest-even rational rounding.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kit', type=Path, required=True)
    check_decimals(parser.parse_args().kit)
