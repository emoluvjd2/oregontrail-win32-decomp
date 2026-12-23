"""Compare a Macintosh resource fork with a rebuild or check cross-platform CD evidence.

With --compare, count all differing bytes and identify changes in resources
and saved addresses. Without it, check named 68K segments against the Windows
programs on the CD. Neither operation awards Windows match credit.
"""
import argparse
from collections import defaultdict
from difflib import SequenceMatcher
import hashlib
from pathlib import Path
import struct
import sys

from check_change_dialogs import Image
from recover_rc import pe_resources, require

sys.path.insert(0, str(Path(__file__).resolve().parent/'win16'))
from build_resources import resources
from dump_otwin16_debug import BorlandDebug


def mac_resources(fork, *, rez_output=False, attributes=None, handles=None, name_offsets=None):
    """Read the classic Mac resource map, preserving type, signed ID and name."""
    base, index, data_size, map_size = struct.unpack_from('>4I', fork)
    # Rez leaves the copy at the start of the map blank. Keep the stricter
    # check for original media and for the byte-for-byte reconstruction.
    copy = fork[index:index+16]
    require(16 <= base <= base+data_size <= index and index+map_size == len(fork)
            and (copy == fork[:16] or (rez_output and copy == bytes(16))),
            'Bad resource fork header')
    types, names = struct.unpack_from('>2H', fork, index+24)
    types += index
    names += index
    require(index+28 <= types < names <= len(fork), 'Invalid map tables')
    count = struct.unpack_from('>H', fork, types)[0]+1
    require(types+2+8*count <= names, 'Truncated resource types')
    result = {}
    for i in range(count):
        kind, last, offset = struct.unpack_from('>4sHH', fork, types+2+8*i)
        first = types+offset
        require(types+2+8*count <= first and first+12*(last+1) <= names, 'Bad references')
        for j in range(last+1):
            number, text, entry, handle = struct.unpack_from('>hhII', fork, first+12*j)
            key = kind.decode('mac_roman'), number
            pos = base+(entry & 0xffffff)
            require(key not in result and pos+4 <= base+data_size, 'Invalid resource reference')
            size = struct.unpack_from('>I', fork, pos)[0]
            require(pos+4+size <= base+data_size, 'Truncated resource')
            name = None
            if text != -1:
                require(0 <= text < len(fork)-names, 'Invalid resource name')
                start = names+text
                end = start+1+fork[start]
                require(end <= len(fork), 'Truncated resource name')
                name = fork[start+1:end].decode('mac_roman')
                if name_offsets is not None:
                    name_offsets[key] = text
            result[key] = name, fork[pos+4:pos+4+size]
            if attributes is not None:
                attributes[key] = (entry >> 24, pos)
            if handles is not None and handle:
                handles[key] = handle
    return result


def words(code, offset, *expected):
    """Check Motorola big-endian instruction words and their immediate operands."""
    require(struct.unpack_from(f'>{len(expected)}H', code, offset) == expected,
            f'Unexpected instruction at CODE offset {offset:#06x}')


def win16_segment(exe, number):
    """Read one file-backed segment of the Win16 CD program."""
    ne = struct.unpack_from('<I', exe, 60)[0]
    require(exe[ne:ne+2] == b'NE' and 1 <= number <= struct.unpack_from('<H', exe, ne+28)[0],
            'Invalid NE segment')
    table = ne+struct.unpack_from('<H', exe, ne+0x22)[0]
    sector, size = struct.unpack_from('<HH', exe, table+8*(number-1))
    start = sector << struct.unpack_from('<H', exe, ne+0x32)[0]
    end = start+(size or 65536)
    require(0 < start < end <= len(exe), 'Missing segment data')
    return exe[start:end]


def check_calendar(mac, exe, win95):
    """Compare the month tables and the two ways of handling February 29."""
    jump, main, model, init = (mac['CODE', n][1] for n in (0, 1, 17, 23))
    days = init[0xb34:0xb40]
    require(list(days) == [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
            and win16_segment(exe, 35)[0xd0:0xe8] == win95.read(0x439cf0, 24)
            == struct.pack('<12h', *days), 'Different initial month lengths')

    # Model indexes the byte table by month - 1. An overflowing day 29
    # survives if the signed division helper returns zero remainder in D0.
    words(model, 0x24b4, 0x49ed, 0xe362, 0x206d, 0xd536, 0x5228, 3)
    words(model, 0x24cc, 0x1228, 2, 0x5341, 0x1234, 0x1000, 0x4881, 0xb240, 0x6c50)
    words(model, 0x24e6, 0x0c40, 29, 0x6612)
    words(model, 0x24f2, 0x3010, 0x7204, 0x4ead, 0x29a, 0x4a80, 0x672e)
    words(jump, 0x29a-0x12, 0x476a, 0x3f3c, 1, 0xa9f0)
    words(main, 0x476e, 0x41fa, 10, 0x327c, 2, 0x4ef0, 0x92fe, 0x6008)
    words(main, 0x4784, 0x4a80, 0x6b14, 0x4a81, 0x6b06, 0x4eba, 0x46)
    words(main, 0x47d4, 0x3f01, 0x4841, 0x4a41, 0x661c, 0x2200, 0x4241, 0x4841, 0x670a)
    words(main, 0x47ee, 0x80df, 0x3200, 0x4240, 0x4840, 0x4e75)
    words(model, 0x251a, 0x0c00, 12, 0x630c, 0x117c, 1, 2)

    # Both Windows NextDay methods wrap month 11 to 0, then write a word
    # to the second month. The two stores are separated by different code.
    next_day = win16_segment(exe, 4)[:0x7b]
    require(next_day[0x38:0x3d] == bytes.fromhex('3d0b00 7e2c')
            and next_day[0x40:0x46] == bytes.fromhex('26c747160000')
            and win95.read(0x4192a8, 12) == bytes.fromhex('663d0b00 7e3d 66c741160000'),
            'Different Windows month rollover')
    require(next_day[0x51:0x5b] == bytes.fromhex('bb0400 99 f7fb 0bd2 7408')
            and win95.read(0x4192c6, 12) == bytes.fromhex('83e003 33c2 2bc2 6685c0 7410'),
            'Different Windows leap year test')
    for i, length in enumerate((28, 29)):
        pos = 0x5b+8*i
        require(next_day[pos:pos+6] == struct.pack('<2sHH', b'\xc7\x06', 0xd2, length)
                and win95.read(0x4192d2+16*i, 9) == struct.pack('<3sIH', b'\x66\xc7\x05', 0x439cf2, length),
                'Different Windows February update')
    print('All 12 initial month lengths agree. January is 1 on Mac and 0 on Windows.')


def check_animal_names(exe):
    """Identify slot 8 independently of the sprite and guidebook evidence."""
    animals = ('buffalo', 'deer', 'rabbit', 'squirrel', 'elk', 'bear', 'pronghorn',
               'goose', 'chicken', 'mallard', 'tumbleweed')
    rates = ('nonexistent', 'very_rare', 'rare', 'common', 'very_common', 'OnlyIfRain')
    expected = {112+i: (name, i) for i, name in enumerate(animals)}
    expected.update({123: ('no_animal', -1), 124: ('animal_types', 11), 126: ('months', 12)})
    expected.update({128+i: (name, i) for i, name in enumerate(rates)})
    records = BorlandDebug(exe).symbol_lines()
    for header, count in (('CONSTANT.H', 26), ('CONSTANTS.H', 5)):
        modules = {}
        for row in records:
            line = row['line']
            if row['source'] != header or line not in expected:
                continue
            seen = modules.setdefault(row['module'], set())
            name, value = expected[line]
            require(line not in seen and row['name'] == name and row['type'] == 'int16'
                    and row['flags'] == 5 and row['scope_id'] is None and not row['public']
                    and (row['segment'] << 16 | row['value']) == value & 0xffffffff,
                    f'Unexpected {header} line {line} in {row["module"]}')
            seen.add(line)
        require(len(modules) == count and all(lines == expected.keys() for lines in modules.values()),
                f'Incomplete {header} animal constants')
    print('31 Win16 symbol lists identify slot 8 as chicken between goose and mallard.')


def check_bird_column(ne, pe):
    """Compare the omitted column in every month of each Windows landmark."""
    active = 0
    for leg in range(18):
        key = 1200 + leg
        small = ne[500, key][1]
        large = pe[500, key, 0x409][1]
        for month in range(1, 13):
            index = (month-1)*11 + 8
            frequency = small[26+index]
            wide, = struct.unpack_from('<H', large, 26+2*index)
            # CODE 14 clears all eleven slots, then initializes slot 8 at +16.
            # The Windows frequency levels differ but the seasons coincide.
            weight = 0
            if leg < 5:
                weight = 15 if 3 < month < 11 else 8
            elif leg == 5:
                weight = 8
            require(frequency == wide == {0: 0, 8: 1, 15: 3}[weight],
                    f'Invalid bird frequency at landmark {key}, month {month}')
            active += frequency > 0
    print(f'Both Windows releases retain {active}/216 positive entries for the omitted bird.')


def check_win95_selection(image, trans):
    """Read the ten stack entries in Hunt::Hunt and follow the frequency test."""
    # VC4 initializes entry 3 with DI, which is zero, and uses immediate
    # operands for the other entries. The monthly row has eleven words.
    require(image.read(0x412355, 2) == b'\x33\xff', 'Missing zero initializer')
    stores = (0x412515, 0x412524, 0x41252d, 0x41253a, 0x41253e,
              0x41254c, 0x412552, 0x412558, 0x412562, 0x412568)
    for i, address in enumerate(stores):
        if i == 3:
            require(image.read(address, 4) == b'\x66\x89\x7d\xde' and trans[i] == 0,
                    'Unexpected fourth animal index')
        else:
            opcode, displacement, value = struct.unpack('<3sbH', image.read(address, 6))
            require(opcode == b'\x66\xc7\x45' and displacement == -40+2*i and value == trans[i],
                    f'Unexpected Win95 animal index {i}')
    push, count, call, rel = struct.unpack('<BBBi', image.read(0x412577, 7))
    require((push, count, call, 0x41257e+rel) == (0x6a, len(trans), 0xe8, 0x40d4f0),
            'Unexpected Win95 animal selection range')
    require(image.read(0x4125d0, 12) == bytes.fromhex('0fbf4c45d8 66833c4a00 7405'),
            'Missing Win95 index lookup and frequency test')


def check_cd(cd, fork):
    mac = mac_resources(fork)
    require(mac['vers', 1][1][6:10] == b'\x031.2', 'Unexpected Macintosh version')
    for number, name in ((14, 'Hunt'), (17, 'Model'), (19, 'River'), (23, '%A5Init')):
        require(mac['CODE', number][0] == name, f'Missing {name} code segment')
    jump, hunt, model, river, init = [mac['CODE', i][1] for i in (0, 14, 17, 19, 23)]
    print(f'Mac 1.2, {len(mac)} resources, {sum(t == "CODE" for t, _ in mac)} CODE segments')
    print('Resource fork SHA-256', hashlib.sha256(fork).hexdigest())

    exe = (cd/'OTWIN/OREGON.EXE').read_bytes()
    win95 = Image(cd/'OTWIN32/Oregon32.exe')
    check_calendar(mac, exe, win95)
    pe = pe_resources(win95.data)[0]
    weather, = [v for (kind, name, _), (_, v) in pe.items() if (kind, name) == (1200, 'WEATHER_1')]
    require(len(weather) == 288 and resources(exe)[1200, 1][1] == weather.ljust(512, b'\0'),
            'Different Windows weather tables')
    # A5-$1D76 and A5-$1D2E are in one literal run of the static initializer.
    words(init, 0xa2a, 0x8114)
    temperatures = bytes(struct.unpack_from('<72h', weather))
    chances = struct.unpack_from('<72h', weather, 144)
    require(init[0xa5c:0xb34] == temperatures+struct.pack('>72h', *chances),
            'Different Mac climate data')
    # The temperature routine returns the quotient before the snow test.
    words(model, 0x2f26, 0x49ed, 0xe28a)
    words(model, 0x2f48, 0x7000, 0x1028, 2, 0x5340)  # Convert month to a zero-based index.
    words(model, 0x2d64, 0x49ed, 0xe2d2)
    words(model, 0x2f6c, 0x7029, 0x2f00, 0x4ead, 0xa2)
    words(model, 0x2f7a, 0xd081, 0x7214, 0x4ead, 0x292)
    words(model, 0x263a, 0x4eba, 0x08e4)
    words(model, 0x2642, 0x1140, 0x22e, 0x4eba, 0x714)
    words(model, 0x2658, 0x1028, 0x22e, 0x0c00, 1, 0x623c)
    words(model, 0x2662, 0x700a, 0x2f00, 0x4ead, 0xa2)
    words(model, 0x266a, 0x0c40, 3, 0x584f, 0x6c16)
    for pos, state, amount in ((0x2676, 6, 640), (0x268c, 5, 160)):
        words(model, pos, 0x117c, state, 0x22d)
        words(model, pos+10, 0x317c, amount, 0x236)
    # The jump table begins at A5+$20. Each callable stub follows an offset word.
    words(jump, 0xa2-0x12, 0x692, 0x3f3c, 1, 0xa9f0)
    words(mac['CODE', 1][1], 0x6ce, 0x81c6, 0x4840)
    words(jump, 0x292-0x12, 0x4746, 0x3f3c, 1, 0xa9f0)
    words(mac['CODE', 1][1], 0x475e, 0x4eba, 0x24, 0x2001, 0x4e75)
    cold = sum(t//20 <= 1 and p > 0 for t, p in zip(temperatures, chances))
    require(min(temperatures) == 10 and cold == 35, 'Unexpected snow threshold coverage')
    print(f'Potential snow at the minimum temperature roll in {cold}/72 Mac zone-month cells and 0/72 Windows cells')

    # Verify that the same depth and width numbers are present on both platforms.
    dll16 = resources((cd/'OTWIN/OREGONSP.DLL').read_bytes())
    dll32 = pe_resources((cd/'OTWIN32/OREGON32.DLL').read_bytes())[0]
    for i, key in enumerate((1201, 1202, 1209, 1212)):
        x = dll16[500, key][1]
        y, = [v for (t, n, _), (_, v) in dll32.items() if (t, n) == (500, key)]
        depth, width = struct.unpack_from('<HH', x, 8)
        require(x[:12] == y[:12], 'Different Windows river records')
        words(model, 0x2ddc+8*i, 0x7c00+depth, 0x3e3c, width)
    words(model, 0x2e10, 0x7219, 0x4ead, 0x292)
    words(model, 0x2e20, 0x1140, 0x22a)
    words(river, 0x5e, 0x1028, 0x22a, 0x48c0, 0x81fc, 2)
    words(river, 0x98, 0x19bc, ord('5'))
    words(river, 0xa8, 0x19bc, ord('0'))
    # The first three items in the crossing dialog point to separate controls.
    crossing = mac['DITL', 8070][1]
    # Pin the complete controls, including their Pascal titles.
    controls = (
        '25a8b549bffa5f9891512c06563deb43371a844cc501a025a4144041874e291f',
        'f26589e3e52119551b0515be3f8054731bc3f0285c4a5527a2d82c1d0b2caf88',
        '3dd2c27b0aef14c74ea56fe93e2dd439f44b703280781429d982c77b7e022651',
    )
    for item, expected in enumerate(controls):
        words(crossing, 14 + 16*item, 0x0702, 8070+item)
        require(hashlib.sha256(mac['CNTL', 8070+item][1]).hexdigest() == expected,
                'Unexpected river option')
    words(river, 0x13c, 0x7002, 0xb06b, 4, 0x6620)
    words(river, 0x164, 0x7003, 0xb06b, 4, 0x6662)
    alerts = {
        8071: '2c77393c2623705a4228b4a46005b0cc5b8c585cbfa7bd66e60cab5db861655f',
        8072: '469aba386944d59d165a0bc7958edcff86cec21da48a449725d5b0dd4d5e3555',
    }
    for pos, cutoff, stub, handler, message, number in (
            (0x14a, 3, 0xcba, 0x4ee, 0x516, 8071), (0x172, 5, 0xcfa, 0x12c6, 0x12ee, 8072)):
        words(river, pos, 0x1028, 0x22a, 0x0c00, cutoff, 0x6410, 0x486d, stub)
        words(jump, stub-0x12, handler-4, 0x3f3c, 19, 0xa9f0)
        words(river, message, 0x203c, 0x010c, number)
        name, text = mac['DITL', number]
        require(hashlib.sha256(text).hexdigest() == alerts[number], 'Unexpected river message')
        print(f'{name} below {cutoff/2:.1f} ft')

    # At A5-$2796 the first word has a zero-filled high byte. A 21-byte
    # literal run supplies the rest. Each value is the last frame index.
    words(hunt, 0xb8a, 0x41ed, 0xd86a, 0x3030, 0, 0x48c0, 0x5280)
    frames = [n+1 for n in struct.unpack('>11H', b'\0'+init[0x63f:0x654])]
    words(hunt, 0x1be6, 0x7e0b, 0x7cff)
    words(hunt, 0x1bfc, 0x5347, 0x4a47, 0x6c08)
    words(hunt, 0x38, 0x206d, 0xd532, 0x1028, 0x238, 0x4880, 0x3a00, 0x7800, 0x1828, 2)
    words(hunt, 0x2fc, 0x4247, 0x760b, 0x2007, 0xd040, 0x4274, 0, 0x5247, 0xb647, 0x6ef2)
    words(hunt, 0x3fa, 0x0c45, 5, 0x6c2a, 0x0c44, 11, 0x6c16, 0x0c44, 3, 0x6f10)
    words(hunt, 0x40c, 0x397c, 15, 16)
    words(hunt, 0x41c, 0x397c, 8, 16)
    words(hunt, 0x42a, 0x0c45, 6, 0x6c0c, 0x397c, 8, 16)
    check_animal_names(exe)
    check_bird_column(dll16, dll32)
    words(hunt, 0x1d74, 0x0c46, 6, 0x584f, 0x6f32, 0x0c46, 10, 0x672c)
    trans = [2, 3, 10, 0, 1, 6, 4, 5, 7, 9]
    data = win16_segment(exe, 35)
    start = 0x156e
    require(data[start:start+40] == struct.pack('<10H', *trans)*2 and
            struct.unpack_from('<10H', data, start+120) == tuple(frames[i] for i in trans)
            and frames[7:10] == [12, 6, 12], 'Unexpected animation mapping')
    check_win95_selection(win95, trans)
    print('Both Windows selection tables omit Mac airborne slot 8, which has six frames.')
    # Resolve the two sprite IDs and follow the stub to the display segment.
    words(hunt, 0xb72, 0xd87c, 9161, 0x3e2e, 0xffe6, 0xde7c, 19161)
    words(hunt, 0xba4, 0x4ead, 0xa52)
    words(jump, 0xa52-0x12, 0x37e4, 0x3f3c, 10, 0xa9f0)
    display = mac['CODE', 10][1]
    kinds = [display[pos:pos+4].decode('ascii') for pos in (0x418e, 0x419e)]
    # Check the entry that names the three bird types without bundling the text.
    require(kinds == ['Ima4', 'Imag'] and hashlib.sha256(mac['WST#', 3151][1]).hexdigest()
            == '7dbf316c980afcd72d0e4b21445a477723091beb8ff00810846588ae35a26992',
            'Unexpected Mac image types or guidebook entry')
    if all((kind, n) not in mac for kind in kinds for n in (9169, 19169)):
        print('The Mac guide mentions prairie chickens. Images 9169 and 19169 are absent from the application fork.')


def map_differences(reference, rebuilt, index):
    """Count each differing map byte once when both maps have the same boundaries."""
    def boundaries(image):
        types, names = struct.unpack_from('>2H', image, index+24)
        types += index
        names += index
        count = struct.unpack_from('>H', image, types)[0] + 1
        first = types + 2 + 8*count
        # The Oregon maps pack twelve-byte references together. Only
        # assign bytes to fields when every slot has exactly one owner.
        ranges = []
        for i in range(count):
            last, offset = struct.unpack_from('>HH', image, types+6+8*i)
            ranges.append((types + offset, 12 * (last + 1)))
        cursor = first
        for start, size in sorted(ranges):
            if start != cursor:
                return None
            cursor += size
        if cursor != names:
            return None
        return types, first, names

    layout = boundaries(reference)
    if not layout or layout != boundaries(rebuilt):
        return None
    types, first, names = layout

    def count(start, end):
        return sum(reference[i] != rebuilt[i] for i in range(start, end))

    # Work in file order. Two references at the same position can
    # describe different resources when their type entries move.
    return {
        'header copy': count(index, index+16),
        'map state and offsets': count(index+16, types),
        'type table': count(types, first),
        'reference fields': sum(count(i, i+8) for i in range(first, names, 12)),
        'saved handles': sum(count(i+8, i+12) for i in range(first, names, 12)),
        'names': count(names, len(reference)),
    }


def report_map_order(expected, actual, original_names, new_names):
    """Compare directory order independently of the order of the data."""
    def positions(label, before, after):
        if set(before) != set(after):
            print(f'{label} differ between files. Skipping the order comparison.')
        elif before:
            same = sum(a == b for a, b in zip(before, after))
            print(f'{label} in the same position: {same}/{len(before)}.')

    # mac_resources visits the type table in file order. A resource's
    # name may be stored in a different order from its directory entry.
    positions('Resource types', list(dict.fromkeys(kind for kind, _ in expected)),
              list(dict.fromkeys(kind for kind, _ in actual)))
    segments = []
    for names in (original_names, new_names):
        offsets = {number: pos for (kind, number), pos in names.items() if kind == 'CODE'}
        if len(set(offsets.values())) != len(offsets):
            print('Some CODE segments share a name entry. Their order is ambiguous.')
            return
        segments.append(sorted(offsets, key=offsets.get))
    positions('CODE name entries', *segments)


def report_handle_steps(original, rebuilt, old_layout, new_layout):
    """Compare address changes in physical file order, independent of heap base."""
    def sequence(handles, layout):
        keys = sorted(handles, key=lambda k: layout[k][1])
        steps = [handles[b] - handles[a] for a, b in zip(keys, keys[1:])]
        return keys, steps

    # Repeated addresses do not identify distinct storage slots. A file
    # can also have no saved handles at all after an editor closes it.
    for handles in (original, rebuilt):
        if len(handles) < 2 or len(set(handles.values())) != len(handles):
            return
    before, left = sequence(original, old_layout)
    after, right = sequence(rebuilt, new_layout)
    if before == after:
        equal = sum(a == b for a, b in zip(left, right))
        print(f'Handle steps between the same resources: {equal}/{len(left)} agree.')
        if equal == len(left):
            return
    # A common sequence can start at different resources in each file.
    # This is for studying the writer. It never changes the match result.
    i, j, count = SequenceMatcher(None, left, right, autojunk=False).find_longest_match(
        0, len(left), 0, len(right))
    if count < 2:
        return
    print(f'Longest shared sequence in file order: {count} handle steps.')
    for side, keys, pos in (('original', before, i), ('rebuilt', after, j)):
        kind, number = keys[pos]
        last, end = keys[pos + count]
        print(f'  {side}  {kind} {number} through {last} {end}')


def report_handles(original, rebuilt):
    """Compare saved addresses by resource, even if the map entries moved."""
    shared = original.keys() & rebuilt.keys()
    shifts = defaultdict(list)
    for key in sorted(shared):
        shifts[rebuilt[key] - original[key]].append(key)
    same = len(shifts.get(0, ()))
    print(f'Nonzero handles by resource: {len(original)} original, '
          f'{len(rebuilt)} rebuilt, {len(shared)} in both, {same} at the same address.')
    for side, keys in (('original', original.keys() - shared),
                       ('rebuild', rebuilt.keys() - shared)):
        if keys:
            names = [f'{kind} {number}' for kind, number in sorted(keys)[:12]]
            if len(keys) > len(names):
                names.append(f'and {len(keys) - len(names)} more')
            print(f'  Saved only in the {side} ({len(keys)})  ' + ', '.join(names))
    if same == len(shared):
        return

    # A change of owners at the same addresses points to allocation order.
    # Require a one-to-one mapping, since duplicate addresses are ambiguous.
    slots = set(original.values())
    if (original.keys() == rebuilt.keys() and len(slots) == len(original)
            and slots == set(rebuilt.values())):
        changed = [key for key in shared if original[key] != rebuilt[key]]
        print(f'Both files use the same addresses. {len(changed)} refer to different resources.')
        owners = {address: key for key, address in original.items()}
        for key in sorted(changed, key=rebuilt.get)[:12]:
            kind, number = owners[rebuilt[key]]
            print(f'  {rebuilt[key]:#010x}  original {kind} {number}, rebuilt {key[0]} {key[1]}')
        if len(changed) > 12:
            print(f'  and {len(changed) - 12} more')

    # A different application heap can move many handles together. A
    # different allocation order can move just a few relative to the rest.
    # Never subtract a common shift from the actual byte comparison.
    largest = max(map(len, shifts.values()))
    if largest * 2 <= len(shared):
        print(f'The {len(shared)} shared handles have {len(shifts)} distinct '
              'address changes. No shift accounts for a majority.')
        return
    print('Saved handle shifts in bytes (rebuilt minus original)')
    for delta, keys in sorted(shifts.items(), key=lambda pair: (-len(pair[1]), pair[0])):
        label = 'handle' if len(keys) == 1 else 'handles'
        line = f'  {delta:+d}  {len(keys)} {label}'
        if len(keys) < largest:
            line += '  ' + ', '.join(f'{kind} {number}' for kind, number in keys)
        print(line)


def compare_forks(original, candidate):
    """Report payload matches separately from names and whole-file identity."""
    require(not original.samefile(candidate), 'Use a separate rebuilt resource fork')
    reference = original.read_bytes()
    rebuilt = candidate.read_bytes()
    original_layout, new_layout = {}, {}
    original_handles, new_handles = {}, {}
    original_names, new_names = {}, {}
    expected = mac_resources(reference, attributes=original_layout, handles=original_handles,
                             name_offsets=original_names)
    actual = mac_resources(rebuilt, rez_output=True, attributes=new_layout, handles=new_handles,
                           name_offsets=new_names)
    missing = expected.keys() - actual.keys()
    extra = actual.keys() - expected.keys()
    changed = sorted(key for key in expected.keys() & actual.keys()
                     if expected[key][1] != actual[key][1])
    renamed = sum(expected[key][0] != actual[key][0] for key in expected.keys() & actual.keys())
    matched = len(expected) - len(missing) - len(changed)
    print(f'Resource payloads identical: {matched}/{len(expected)}. Names changed: {renamed}.')
    shared = expected.keys() & actual.keys()
    flags = sum(original_layout[key][0] != new_layout[key][0] for key in shared)
    offsets = sum(original_layout[key][1] != new_layout[key][1] for key in shared)
    print(f'Changed resource flags: {flags}. Changed offsets: {offsets}.')
    report_map_order(expected, actual, original_names, new_names)
    if original_handles or new_handles:
        report_handles(original_handles, new_handles)
        if original_handles != new_handles:
            report_handle_steps(original_handles, new_handles, original_layout, new_layout)
    for label, keys in [('Missing', sorted(missing)), ('Extra', sorted(extra)), ('Changed', changed)]:
        if keys:
            print(label + ': ' + ', '.join(f'{kind} {number}' for kind, number in keys))
    print(f'Original: {len(reference):,} bytes. Rebuilt: {len(rebuilt):,} bytes.')
    if reference[:16] == rebuilt[:16]:
        # Identical data and map boundaries allow direct byte counts even
        # when two maps list the same resources in different orders.
        start, index, size, _ = struct.unpack_from('>4I', reference)
        if start == 256:
            # On these HFS copies the File Manager stored a catalog snapshot
            # in the middle of the reserved space. Count every byte below.
            catalog = sum(a != b for a, b in zip(reference[48:126], rebuilt[48:126]))
            print(f'Saved file record within the reserved header: {catalog} differing bytes.')
        for label, first, end in (
                ('Reserved header', 16, start), ('Resource data', start, start+size),
                ('Gap before map', start+size, index), ('Resource map', index, len(reference))):
            if first < end:
                count = sum(a != b for a, b in zip(reference[first:end], rebuilt[first:end]))
                print(f'{label}: {count:,} differing bytes.')
        fields = map_differences(reference, rebuilt, index)
        if fields is not None:
            total = sum(a != b for a, b in zip(reference[index:], rebuilt[index:]))
            require(sum(fields.values()) == total, 'Incomplete map comparison')
            print('Map differences by field: ' + ', '.join(
                f'{name} {value:,}' for name, value in fields.items()) + '.')
    different = sum(x != y for x, y in zip(reference, rebuilt)) + abs(len(reference) - len(rebuilt))
    print(f'Differing bytes including any length change: {different:,}.')
    print('Entire resource fork matches.' if reference == rebuilt else 'Resource forks differ.')
    return reference == rebuilt


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cd', type=Path, default=Path(__file__).resolve().parents[2]/'Sample/Oregon Trail CD')
    parser.add_argument('--fork', type=Path, help='Standalone resource fork if the NTFS stream is unavailable')
    parser.add_argument('--compare', type=Path, help='Compare a rebuilt fork with the original, including diskette editions')
    args = parser.parse_args()
    source = args.fork or args.cd/'Oregon Trail CD.exe:AFP_Resource'
    if not source.is_file():
        parser.error('Mac resource fork unavailable. Use --fork with a preserved resource fork.')
    if args.compare is not None:
        sys.exit(0 if compare_forks(source, args.compare) else 1)
    check_cd(args.cd, source.read_bytes())
