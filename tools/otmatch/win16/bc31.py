"""Borland C++ 3.1 large-model Windows runtime for the grouped Win16 link.

Use only the original development kit's data files. The compiler, linker and
resource binder are the same as for the existing BC5 application build.
"""
import struct
import subprocess

from match_win16 import (MESSAGE_CTOR, MESSAGE_INIT, BorlandDebug, check, debug_publics,
                         digest, omf_code, omf_records, word)


# This version of STRING.H declares strchr and strstr with C linkage. In
# later Borland headers the mutable C++ overloads name different functions.
STRING_CALLS = {
    'delay': ('@strchr$qnci', '_strchr', 1),
    'gendlg': ('@strchr$qnci', '_strchr', 3),
    'store': ('@strstr$qncnxc', '_strstr', 1),
}
SDK = {
    'STRING.H': 'db5367c71782d212fa1fa12ded39fa30233e1bf4303cb14a115556a69162f826',
    'C0WL.OBJ': '65890119e56bab142c836429ab0c77909cc73a5809d11f0cf68a50bbea8a31df',
    'CWL.LIB': 'ef63c00e4422cae7db7191b2298db210e18ff25b5a6f05789f10c953b67a7e88',
    'IMPORT.LIB': '752a35c7e444bf93b93d089f29bed188d69668550eebceef638881739fbf8953',
}

# Supply complete CWL members in the order observed in the CD's runtime
# publics and startup tables. Do not depend on TLINK's library search order.
ORDER = """
atexit ctype del dosdfree dosfattr errormsg exit files files2 fmode f_scopy
getdate h_ldiv ioerror isatty longtoa lseek mkname new newf n_lxmul pureerr
rand reada setdate setupio stime unlink vdelf vnewf vprinter _stpcpy atol
chmoda close closea eof fclose fflush flushall fopen fread fseek getc getenv
ltoa1 memcpy memset movedata movmem open opena printf putc read setvbuf
strcat strchr strcmp strcpy strlen strlwr strncat strncpy strrchr strstr
timecvt tzset write writea xfclose xfflush _fsopen fmemcpy fmemset abort
errexit farheap heap ioctl wrealcvt setargv0 setenv setenvrn wcfncptr
suballoc signal asmmem winmem fheap
""".split()


def sdk_file(folder, name):
    raw = (folder / name).read_bytes()
    check(digest(raw) == SDK[name], f'Expected Borland C++ 3.1 {name}')
    return raw


def stage_header(directory, include):
    # Isolate this one SDK header. Keep the checked BC5 Windows SDK and
    # compiler headers, including _defs.h, for all other declarations.
    header = directory / 'string31'
    header.mkdir()
    (header / 'STRING.H').write_bytes(sdk_file(include, 'STRING.H'))
    return header


def check_string_calls(unit, before, after):
    """EXTDEF indices can change order. Compare every decoded fixup instead."""
    old, new, count = STRING_CALLS[unit]
    first, second = {}, {}
    code, calls = omf_code(before, True, storage_bytes=first)
    linked_code, linked_calls = omf_code(after, True, storage_bytes=second)
    check(code == linked_code and first == second, f'Changed code or data in {unit}')
    check(sum(form == 'far' and target == old for _, form, target in calls) == count,
          f'Unexpected string calls in {unit}')
    expected = [(site, form, new if form == 'far' and target == old else target)
                for site, form, target in calls]
    check(expected == linked_calls, f'Changed fixups in {unit}')

    def names(obj):
        return sorted(raw[1:-1].decode('ascii') for kind, raw in omf_records(obj) if kind == 0x8c)

    check(sorted(new if n == old else n for n in names(before)) == names(after),
          f'Changed external names in {unit}')


def library_members(data):
    """Walk a page-aligned OMF library from LIBHDR to LIBEND."""
    page = word(data, 1) + 3
    check(data[0] == 0xf0 and page == 16, 'Unexpected CWL.LIB header')
    pos = page
    members = {}
    while pos < len(data) and data[pos] == 0x80:  # THEADR
        start = pos
        name = data[pos+4:pos+4+data[pos+3]].decode('ascii').lower()
        check(name not in members, f'Duplicate CWL member {name}')
        while True:
            kind, length = struct.unpack_from('<BH', data, pos)
            pos += 3 + length
            check(length > 0 and pos <= len(data), f'Truncated CWL member {name}')
            if kind == 0x8a:  # MODEND, including the original checksum
                break
        members[name] = data[start:pos]
        pos = (pos + page - 1) // page * page
    check(pos < len(data) and data[pos] == 0xf1 and len(members) == 623,
          'Unexpected CWL.LIB directory')
    return members


def stage_runtime(directory, order):
    sdk_file(directory, 'C0WL.OBJ')
    sdk_file(directory, 'IMPORT.LIB')
    members = library_members(sdk_file(directory, 'CWL.LIB'))
    checksums = {}
    for name in ORDER:
        path = directory / (name + '.obj')
        check(name in members and not path.exists(), f'Missing or conflicting member {name}')
        raw = members[name]
        list(omf_records(raw))  # Validate every record checksum before passing it to TLINK.
        path.write_bytes(raw)
        checksums[name] = digest(raw)
        order.append(name)
    return dict(string_header_sha256=SDK['STRING.H'], members=checksums)


# Reconstruct two contiguous parts of the CD's OREGON module. The original
# split objects remain checked independently in the modules directory.
OREGON_GROUPS = (('oregon', 'mainwin'), ('winframe', 'ident', 'menus'))


def contributions(objects):
    """Concatenate segment extents and public offsets, retaining all initialized data."""
    lengths = [0, 0, 0, 0]
    data = bytearray()
    publics = {}
    references = set()
    for obj in objects:
        sizes = [0]
        emitted = [0, 0, 0]
        for kind, raw in omf_records(obj):
            if kind == 0x98:  # SEGDEF, CODE / _DATA / _BSS
                index = len(sizes)
                check(raw[:1] == b'\x48' and raw[3:] == bytes((2*index, 2*index+1, 1)),
                      'Unexpected OREGON segment')
                sizes.append(word(raw, 1))
            elif kind == 0x90:
                name = raw[3:-3].decode('ascii')
                segment = raw[1]
                check(segment in (1, 2, 3) and raw[2] == len(name) and name not in publics,
                      'Invalid OREGON public')
                publics[name] = (segment, lengths[segment] + word(raw, len(raw)-3))
            elif kind == 0x8c:
                references.add(raw[1:-1].decode('ascii'))
            elif kind == 0xa0:
                segment = raw[0]
                check(segment in (1, 2) and word(raw, 1) == emitted[segment],
                      'Unexpected OREGON code or data gap')
                emitted[segment] += len(raw)-3
                if segment == 2:
                    data.extend(raw[3:])
            else:
                check(kind in (0x80, 0x88, 0x96, 0x9a, 0x94, 0x9c, 0x8a),
                      f'Unexpected OREGON record {kind:#x}')
        check(len(sizes) == 4 and sizes[:3] == emitted, 'Incomplete OREGON code or data')
        lengths = [total+size for total, size in zip(lengths, sizes)]
    return lengths, data, publics, references - publics.keys()


def combine_oregon(directory, order, compiler, flags):
    """Avoid four inter-object alignment bytes without changing the inputs to match_win16."""
    work = directory / 'combined'
    work.mkdir()
    result = {}
    for units in OREGON_GROUPS:
        first = units[0]
        pos = order.index(first)
        check(order[pos:pos+len(units)] == list(units), 'Unexpected OREGON link order')
        source = work / (first + '.cpp')
        lines = []
        for unit in units:
            # These are reconstructed CPU settings, as in the individual builds.
            # The first part starts on -2, the window methods all use -3.
            if unit == 'mainwin':
                lines.append('#pragma option -3')
            lines.append(f'#include <{unit}.cpp>')
        source.write_text('\n'.join(lines)+'\n', encoding='ascii')
        subprocess.run([compiler, *flags[first], source], cwd=work, check=True)
        joined = (work / (first+'.obj')).read_bytes()
        parts = [(directory / (unit+'.obj')).read_bytes() for unit in units]
        expected = contributions(parts)
        check(contributions([joined]) == expected, f'Unexpected joined layout for {first}')
        sizes, data, publics, _ = expected
        result[first] = dict(units=units, flags=flags[first], code_bytes=sizes[1],
                             data_bytes=len(data), data_sha256=digest(data), bss_bytes=sizes[3],
                             functions=sum(segment == 1 for segment, _ in publics.values()),
                             source_sha256=digest(source.read_bytes()), obj_sha256=digest(joined))
        (directory / (first+'.obj')).write_bytes(joined)
        order[pos:pos+len(units)] = [first]
    return result


def segment(image, number):
    ne = struct.unpack_from('<I', image, 60)[0]
    entry = ne + word(image, ne+0x22) + 8*(number-1)
    start = word(image, entry) << word(image, ne+0x32)
    end = start + word(image, entry+2)
    check(word(image, entry+4) & 0x100 and 0 < start < end <= len(image)-2,
          f'Unexpected segment {number} extent or flags')
    count = word(image, end)
    check(end+2+8*count <= len(image), f'Truncated segment {number} fixups')
    records = [struct.unpack_from('<BBHHH', image, end+2+8*i) for i in range(count)]
    return start, image[start:end], records


def position(symbols, name, number):
    item, = symbols[name]
    check(item['segment'] == number, f'Wrong segment for {name}')
    return item['value']


def verify_runtime(original, image, symbols, msginit):
    """Compare the stored bytes and all segment-one loader records separately."""
    cd = debug_publics(BorlandDebug(original))
    code_publics = data_publics = 0
    for name, rows in cd.items():
        for row in rows:
            offset = row['value']
            if row['segment'] == 1:
                check(position(symbols, name, 1) == offset, f'Wrong runtime address for {name}')
                code_publics += 1
            elif row['segment'] == 35 and (0x2144 <= offset < 0x2702 or offset >= 0x2e0c):
                check(position(symbols, name, 35) == offset, f'Wrong runtime data for {name}')
                data_publics += 1
    check(code_publics == 148 and data_publics == 29, 'Incomplete CD runtime public coverage')

    start, expected, reference = segment(original, 1)
    linked, actual, records = segment(image, 1)
    check(start == linked and len(expected) == len(actual) == 15703,
          'Wrong runtime file offset or length')
    check(expected == actual, 'Unexpected runtime code difference')
    entry = (3, 0, 0xa8, 34, position(cd, 'WINMAIN', 34))
    target = (3, 0, 0xa8, 34, position(symbols, 'WINMAIN', 34))
    check(len(reference) == 28 and reference.count(entry) == 1 and
          [target if row == entry else row for row in reference] == records,
          'Incorrect startup or runtime fixups')

    _, data, pointers = segment(original, 35)
    _, built, fixups = segment(image, 35)
    check(len(data) == 0x2eb0 and len(built) == len(data) and data[:0x56] == built[:0x56]
          and data[0x2144:] == built[0x2144:], 'Incorrect startup or runtime data')
    code, _ = omf_code(msginit, True, storage_bytes={})
    init = position(symbols, MESSAGE_CTOR, 6) + sum(map(len, code.values())) - len(code[MESSAGE_INIT])
    expected_pointers = []
    for mode, action, site, number, dest in pointers:
        if site < 0x2144:
            continue
        if site == 0x26e0:  # Local USERMSG static constructor, first _INIT_ entry.
            check(number == 6 and dest == 0xdfd, 'Incorrect CD USERMSG entry')
            dest = init
        expected_pointers.append((mode, action, site, number, dest))
    check(len(expected_pointers) == 10 and
          [r for r in fixups if r[2] >= 0x2144] == expected_pointers,
          'Incorrect runtime data or startup pointers')
    return dict(file_offset=start, code_publics=code_publics, data_publics=data_publics,
                code_bytes=len(actual), matching_bytes=len(actual),
                code_exact=expected == actual, fixups=len(records), fixups_exact=records == reference,
                matching_fixups=sum(a == b for a, b in zip(reference, records)),
                cd_winmain=entry[-1], linked_winmain=target[-1])
