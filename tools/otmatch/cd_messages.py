"""Read the original English interface messages from a local Windows CD.

The two programs use the same messages at different file offsets. The offsets
below refer to the exact CD executables checked by verify_cd_images.py. Both
compilers see literal strings in temporary source copies. An extra header
changes VC4 code generation and Borland's debug header records.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import re

from verify_cd_images import IMAGES


# Each entry gives a name, Win16 offset, Win32 offset and byte count. Preserve
# internal nulls in file selection filters and spaces in the journal formats.
MESSAGES = {
    'AMMO_UNIT': (288167, 234916, 23),
    'AUDIO_MEMORY': (284138, 232092, 132),
    'CLOTHING_UNIT': (288191, 234900, 14),
    'DIALOG_ALLOC': (284770, 230232, 47),
    'DISK_FULL': (290142, 231916, 39),
    'DOS_SPACE_ERROR': (290108, None, 33),
    'DROP_LIMIT': (286843, 233904, 25),
    'DROP_LIMIT_TITLE': (286871, 233880, 20),
    'DROWN_FIVE': (283723, 233064, 35),
    'DROWN_FOUR': (283691, 233068, 31),
    'DROWN_ONE': (283623, 233184, 15),
    'DROWN_THREE': (283663, 233072, 27),
    'DROWN_TWO': (283639, 233076, 23),
    'EPITAPH': (287208, 234040, 10),
    'EVENT_MISSING': (283588, 233036, 25),
    'EXPORT_TITLE': (290310, 232024, 30),
    'FONT_WARNING': (291125, 230776, 325),
    'FOOD_UNIT': (288206, 234884, 13),
    'FRESH_FOOD': (286535, 233752, 16),
    'GUIDE_HEADING': (287361, 231452, 12),
    'IDENT_OPEN': (290910, 230672, 26),
    'IDENT_READ': (290937, 230644, 26),
    'IDENT_REQUIRED': (290964, 230576, 66),
    'INVALID_JOB': (283492, 233348, 29),
    'INVALID_MONTH': (283457, 233312, 34),
    'INVALID_SAVE': (290007, 231764, 55),
    'JOURNAL_ALLOC': (285418, 232424, 49),
    'JOURNAL_DELETE': (285619, 232492, 66),
    'JOURNAL_FULL': (285597, 232676, 21),
    'JOURNAL_RESOURCE': (285708, 232748, 41),
    'JOURNAL_TRIM': (285482, 232560, 114),
    'JOURNAL_WINDOW': (285776, 232700, 37),
    'LEADER_NAME': (284834, 234304, 94),
    'LEGEND_ALLOC': (284588, 235508, 46),
    'LEGEND_COLUMNS': (284524, 235460, 30),
    'LIBRARY_LOAD': (290740, 230500, 40),
    'LOAD_RESOURCE': (285836, 231192, 20),
    'LOAD_TITLE': (289941, 231852, 17),
    'LOCAL_ALLOC': (283222, 229992, 27),
    'LOCAL_ALLOC_PERIOD': (286208, 233632, 28),
    'MAIN_WINDOW': (290674, 230356, 32),
    'NEED_AXLE': (287963, 234512, 77),
    'NEED_TONGUE': (288041, 234424, 84),
    'NEED_WHEEL': (287879, 234592, 83),
    'NO_OXEN': (287689, 234780, 85),
    'NO_STORE': (288598, 235368, 16),
    'PARTY_DROP': (288126, 234960, 19),
    'PARTY_PACE': (288222, 235028, 24),
    'PARTY_RATIONS': (288290, 235104, 34),
    'PARTY_REST': (288370, 235180, 23),
    'PICK_ITEM': (286892, 233932, 22),
    'PRODUCT_TITLE': (283409, 233272, 28),
    'RAFT_ALLOC': (289350, 234228, 43),
    'RAFT_SUCCESS': (289310, 234188, 27),
    'RESOURCE_ACCESS': (290781, 230468, 28),
    'RIVER_DEPTH': (287242, 234052, 25),
    'RIVER_WIDTH': (287222, 234080, 17),
    'ROCK_HIT': (289270, 234160, 15),
    'SAVE_FILTER': (289828, 231888, 26),
    'SAVE_JOURNAL': (290587, 230304, 39),
    'SAVE_TITLE': (290225, 232000, 21),
    'SICK_OX': (287775, 234676, 103),
    'SOLO_DROP': (288146, 234940, 18),
    'SOLO_PACE': (288247, 235004, 23),
    'SOLO_RATIONS': (288325, 235068, 33),
    'SOLO_REST': (288394, 235156, 22),
    'SPACE_ERROR': (None, 231968, 31),
    'STABLE_FOOD': (286514, 233772, 20),
    'TEXT_FILTER': (289882, 232060, 25),
    'TOLL_COST': (286251, 233512, 101),
    'TRADE_SELECTION': (286155, 232344, 37),
    'TRAVEL_ALLOC': (288559, 235328, 37),
    'UNREADABLE_SAVE': (289959, 231820, 30),
    'WAGON_WEIGHT': (286570, 233716, 20),
    'WINDOW_CLASS': (291076, 230728, 34),
}


def literal(data):
    """Emit a narrow C string, even for embedded NULs followed by digits."""
    return '"' + ''.join(chr(b) if 32 <= b < 127 and b not in (34, 92)
                         else f'\\{b:03o}' for b in data) + '"'


def messages(image, platform):
    column = {'win31_exe': 0, 'win95_exe': 1}[platform]
    if sha256(image).hexdigest() != IMAGES[platform][1]:
        raise ValueError(f'Wrong CD executable for {platform} messages')
    result = {}
    for name, record in MESSAGES.items():
        offset, count = record[column], record[2]
        if offset is not None:
            result['OT_TEXT_' + name] = literal(image[offset:offset + count])
    return result


def expand(text, values):
    return re.sub(r'\bOT_TEXT_[A-Z0-9_]+\b', lambda m: values[m[0]], text)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    values = messages(args.image.read_bytes(), 'win95_exe')
    root = Path(__file__).resolve().parents[2]/'src/otwin32'
    for source in root.rglob('*'):
        if not source.is_file() or source.suffix.lower() not in ('.cpp', '.h', '.inl'):
            continue
        dest = args.output/source.relative_to(root)
        data = expand(source.read_bytes().decode('utf8'), values).encode('utf8')
        if not dest.is_file() or dest.read_bytes() != data:
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)


if __name__ == '__main__':
    main()
