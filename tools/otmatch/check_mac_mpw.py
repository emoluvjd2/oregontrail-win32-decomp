"""Compare MPW 68K runtime library records with the Macintosh CD without running any tool.

Supply the four unmodified object data forks from Apple E.T.O. #13. This
is a static library comparison. It does not establish the game's compiler.
"""
import argparse
from hashlib import sha256
import os
from pathlib import Path
import struct
import subprocess
import sys

from check_mac_scopes import CD_SHA256, ROOT, jump_table, mac_resources, require, word


def historical_template(name, tree='otmac'):
    """Read a declared input of the archived reconstruction, never the direct build."""
    # Choose the source by workflow, independent of the comparison result.
    # Callers still require the original template and object hashes.
    revision = '3804a4ed4a62166add902931974264e8255628c7'
    require(tree in ('otmac', 'otmac10', 'otmac12') and Path(name).name == name,
            'Invalid historical Mac source')
    print(f'Historical comparison using {tree}/{name} from {revision[:7]}', file=sys.stderr)
    archive = ROOT / 'a' / 'historical' / tree / name
    if archive.is_file():
        return archive.read_bytes().replace(b'\r\n', b'\n')
    try:
        return subprocess.check_output(
            ['git', 'cat-file', 'blob', f'{revision}:src/{tree}/{name}'],
            cwd=ROOT, env={**os.environ, 'GIT_NO_LAZY_FETCH': '1'},
            stderr=subprocess.PIPE)
    except (OSError, subprocess.CalledProcessError) as error:
        raise RuntimeError(
            f'Historical comparison needs {tree}/{name} from {revision[:7]}. '
            'See docs/recovery/mac-build.md or use the period build.'
        ) from error


OBJECTS = {
    'Runtime320.o': '82480c1ba9c2c8b532c45dd7938774af5ff9fb686863094d3f65d08a997f0c5a',
    'Runtime323.o': 'a1a7c3c896049ee145b109d0d16bb40840ea87b46538c4d88ebc4a5a8c11373e',
    'Runtime330.o': 'e9ec095e278a6765dffa87d892f0dab2739ed34fd67435add336b497979e801d',
    'Interface323.o': '4404e3b0a319d5b5e645cf6e624cd707606515c779f8a9c34aca9ffea7ff53af',
}
MAIN = ('%__MAIN', '__CplusInit', 'dtors__Fv', '_RTInit', 'exit', '_RTExit',
        'ULMULTS', 'LDIVTS', 'LMODTS', 'ULMODTS', '__setjmp', 'longjmp')
INIT = ('_DATAINIT', 'uncompress_world', 'get_rl', 'relocate_world', 'ZEROBUFFER')


def longword(raw, offset):
    return struct.unpack_from('>I', raw, offset)[0]


def segment_constants(segment, arrays):
    """Pack complete MPW data initializers as named, segment-local constants."""
    names = tuple(m['name'] for m in arrays)
    require(names and len(set(names)) == len(names) and segment not in names,
            'Invalid names for local segment storage')
    dictionary = bytearray()
    for name in (segment, *names):
        dictionary.append(len(name))
        dictionary.extend(name.encode('ascii'))
    # First and Dictionary records. Symbol 1 is the containing segment.
    result = bytearray(struct.pack('>BBH', 1, 1, 2))
    result.extend(struct.pack('>BBHH', 4, 0, 6+len(dictionary), 1))
    result.extend(dictionary)
    if len(dictionary) % 2:
        result.append(0)
    for symbol, module in enumerate(arrays, 2):
        data = module['content']
        require(module['data'] and not module['refs'] and not module['labels'] and not module['gaps']
                and len(data) == module['data_size'] > 0 and not len(data) % 2, 'Unexpected constant data')
        # One Module and one Contents record per named constant.
        result.extend(struct.pack('>BBHH', 5, 8, symbol, 1))
        result.extend(struct.pack('>BBHI', 8, 8, 8+len(data), 0))
        result.extend(data)
    result.extend(struct.pack('>BB', 2, 0))  # Last record
    decoded = read_object(result)
    require(len(decoded) == len(arrays) and all(
        m['name'] == src['name'] and m['content'] == src['content']
        and m['segment'] == segment and not m['refs'] and not m['labels']
        for m, src in zip(decoded, arrays)), 'Invalid segment storage')
    return bytes(result)


def read_object(raw, *, track_content=False, assembler=False, literal_prefix=''):
    """Read version 2 MPW objects with the observed producer flags."""
    # MPW Asm 3.2.2 writes a different First record from C 3.2.4.
    # Keep the library/C check strict and require explicit Asm input.
    expected = b'\x01\x00\x00\x02' if assembler else b'\x01\x01\x00\x02'
    require(raw[:4] == expected, 'Expected an MPW 68K object')
    fixed = {2: 2, 5: 6, 6: 8, 7: 6, 11: 8}
    # C 3.1 numbers unnamed local initializers down from 12000. Their
    # module has no dictionary entry or declared size. The Contents
    # record carries the complete constant, including its padding.
    next_literal = 12000
    pos = 4
    names = {0: ''}
    modules = []
    module = None
    while pos < len(raw):
        require(pos + 2 <= len(raw), 'Truncated MPW record header')
        tag, flags = raw[pos:pos+2]
        require(2 <= tag <= 11, f'Unexpected record type {tag}')
        if assembler:
            # Only the v2 non-SADE record subset is supported here.
            require(tag in (2, 4, 5, 6, 7, 8, 9, 10), 'Unsupported Asm record')
            require(tag != 4 or flags == 0, 'Unsupported Asm dictionary flags')
            require(tag != 2 or flags == 0, 'Unexpected Asm end flags')
            require(tag < 6 or module is not None, 'Asm record before module')
        require(tag in fixed or pos + 4 <= len(raw), 'Truncated MPW record size')
        size = fixed[tag] if tag in fixed else word(raw, pos+2)
        require(2 <= size <= len(raw)-pos, 'Invalid MPW record size')
        if assembler:
            require(size + size % 2 <= len(raw)-pos, 'Truncated Asm record padding')
            if tag == 4:
                require(size >= 7, 'Truncated Asm dictionary')
            elif tag == 8:
                header = 4 + (4 if flags & 8 else 0) + (2 if flags & 16 else 0)
                require(size >= header, 'Truncated Asm content record')
            elif tag in (9, 10):
                header = 6 if tag == 9 else 8
                step = 4 if flags & 8 else 2
                require(size > header and (size-header) % step == 0,
                        'Malformed Asm reference list')
        record = raw[pos:pos+size]
        pos += size + size % 2
        if tag == 2:
            require(pos == len(raw), 'Trailing MPW records')
            # MPW C may write library names after the last code module.
            # Resolve references once the entire dictionary is available.
            for module in modules:
                if module.get('literal'):
                    require(not module['refs'] and not module['gaps'] and module['content'],
                            'Invalid anonymous MPW initializer')
                    module['data_size'] = len(module['content'])
                if assembler:
                    size = module.get('size')
                    length = len(module['content'])
                    require(size is not None and (length <= size if module['data'] else length == size),
                            'Wrong Asm module extent')
                    require(all(offset < size for offset in module['labels'].values()),
                            'Asm entry outside module')
                    for offset, flags, _, _ in module['refs']:
                        require(offset + (2 if flags & 16 else 4) <= length,
                                'Asm reference outside module')
                refs = []
                for offset, flags, index, other in module['refs']:
                    require(index in names and (other is None or other in names),
                            'Undefined MPW reference')
                    # Distinguish local string constants with empty names.
                    name = names[index] or f'#{index:04x}'
                    refs.append((offset, flags, name, names[other] if other is not None else None))
                module['refs'] = refs
            return modules
        if tag == 4:  # Dictionary
            index = word(record, 4)
            i = 6
            while i < size:
                end = i+1+record[i]
                require(end <= size, 'Truncated symbol')
                if assembler:
                    require(index <= 65535 and index not in names, 'Invalid Asm dictionary id')
                names[index] = record[i+1:end].decode('mac_roman')
                i = end
                index += 1
        elif tag == 5:  # Module
            # For a data module the second word is a length, not a
            # dictionary index. Long sizes can follow in a tag 7 record.
            data = bool(flags & 1)
            if assembler:
                require(word(record, 2) in names and (data or word(record, 4) in names),
                        'Unknown Asm module or segment')
            index = word(record, 2)
            literal = (not assembler and flags == 1 and index == next_literal
                       and index not in names and not word(record, 4))
            if literal:
                names[index] = f'{literal_prefix}#{index:04x}'
                next_literal -= 1
            module = dict(name=names[index], dictionary_id=index,
                          segment='' if data else names.get(word(record, 4), ''),
                          data=data, content=bytearray(), gaps=[], refs=[], labels={})
            if literal:
                module['literal'] = True
            if data:
                module['data_size'] = word(record, 4)
                module['module_flags'] = flags
            modules.append(module)
        elif tag == 6:
            if assembler:
                index = word(record, 2)
                require(index in names and names[index] not in module['labels'],
                        'Unknown or duplicate Asm entry')
            module['labels'][names[word(record, 2)]] = longword(record, 4)
        elif tag == 7:
            if assembler:
                require('size' not in module, 'Duplicate Asm module size')
            module['size'] = longword(record, 2)
        elif tag == 8:
            offset = longword(record, 4) if flags & 8 else 0
            start = 8 if flags & 8 else 4
            count = word(record, start) if flags & 16 else 1
            start += 2 if flags & 16 else 0
            content = module['content']
            require(len(content) <= offset and offset+count*(size-start) <= 65536,
                    'Invalid content extent')
            if offset > len(content):
                module['gaps'].append((len(content), offset))
                content.extend(bytes(offset-len(content)))
            if track_content and start < size:
                # Tests must change the literal at the specified module
                # offset even when MPW splits a procedure between records.
                payload = pos - size - size % 2 + start
                module.setdefault('records', []).append((offset, payload, size-start, count))
            content.extend(record[start:] * count)
        elif tag in (9, 10):  # Symbol reference, or difference between two symbols
            index = word(record, 4)
            other = word(record, 6) if tag == 10 else None
            step = 4 if flags & 8 else 2
            for i in range(8 if tag == 10 else 6, size, step):
                offset = word(record, i) if step == 2 else longword(record, i)
                module['refs'].append((offset, flags, index, other))
    raise ValueError('Missing MPW end record')


def read_comparison_object(raw):
    """Only for independent candidate objects, never the application build."""
    return read_object(raw, assembler=raw[:4] == b'\x01\x00\x00\x02')


def unpack_globals(code):
    """Decode the CD's A5 initializer up to the separate relocation table."""
    header = longword(code, len(code)-8)
    require(code[-4:] == b'mpwd' and header == 0x1b2, 'Wrong A5 header')
    size, version, encoded, pointers = struct.unpack_from('>4I', code, header)
    require((size, version, encoded, pointers) == (0x372e, 0x10000, 20, 0xb60),
            'Wrong A5 data extent')
    pos, end = header+encoded, header+pointers
    dest = bytearray(size)
    offset = 0

    def run():
        nonlocal pos, repeat
        first = code[pos]
        pos += 1
        if first < 128:
            return first
        if first < 192:
            pos += 1
            return (first & 63) << 8 | code[pos-1]
        if first < 224:
            pos += 2
            return (first & 31) << 16 | word(code, pos-2)
        if first < 240:
            pos += 4
            return longword(code, pos-4)
        value = run()
        repeat = run()
        return value

    while pos < end:
        tag = code[pos]
        pos += 1
        repeat = 1
        length = 2*(tag & 15) or run()
        if length == 0:
            return bytes(dest)
        gap = 2*(tag >> 4) or run()
        require(repeat > 0 and pos+length*repeat <= end and offset+(gap+length)*repeat <= size,
                'Invalid A5 run')
        for _ in range(repeat):
            offset += gap
            dest[offset:offset+length] = code[pos:pos+length]
            pos += length
            offset += length
    raise ValueError('A5 stream has no terminator')


def one(modules, name):
    module, = [m for m in modules if m['name'] == name and not m['data']]
    return module


def global_addresses(modules, world):
    # The first initialized strings are two copies of the same Pascal literal.
    require([m.get('size') for m in modules[:2]] == [12, 206], 'Wrong prefix sizes')
    literal = modules[2]['content']
    require(literal == modules[3]['content'] and len(literal) == 42 and world.count(literal) == 2,
            'Unexpected constructor name storage')
    start = world.index(literal) - len(world) - sum(m['size'] for m in modules[:2])
    require(start == -0x258 and modules[0]['labels'] == {'_ArgC': 0, '_ArgV': 4, '_EnvP': 8},
            'Unexpected program arguments')
    # __MyEnv is the last 48 bytes below A5. The intervening standalone
    # globals are not independently sized by this library.
    symbols = {'__MyEnv': -48}
    for m in modules[:9]:
        require(m['data'], 'Expected runtime data module')
        name = m['name'] or f"#{m['dictionary_id']:04x}"
        symbols[name] = start
        size = m.get('size', len(m['content']))
        if m['refs']:
            require(name == '_IntEnv' and sorted(m['refs']) ==
                    [(site, 1, '_SAGlbls', None) for site in (6, 10, 22)], 'Unexpected environment pointers')
        start += size
    require(start == symbols['_SAGlbls'] == -0xee and modules[9]['size'] == 48
            and modules[9]['labels'] == {'__MyEnv': 0}, 'Unexpected runtime data extents')
    offset = symbols['#0001']
    for m in modules[:10]:
        if '__MyEnv' in m['labels']:
            offset = symbols['__MyEnv']
        data = m['content'] or bytes(m.get('size', 0))
        actual = world[len(world)+offset:len(world)+offset+len(data)]
        site = 0
        for i, _, name, _ in sorted(m['refs']):
            require(actual[site:i] == data[site:i] and
                    longword(actual, i) == (symbols[name]+longword(data, i)) & 0xffffffff,
                    'Incorrect runtime data reference')
            site = i+4
        require(actual[site:] == data[site:], 'Incorrect A5 runtime data')
        offset += len(data)
    return symbols


def compare(resources, runtime, interface):
    stubs = jump_table(resources)
    code = {i: resources['CODE', i][1] for i in (1, 23)}
    symbols = global_addresses(runtime, unpack_globals(code[23]))
    # The application entry is the local call at 4302 in the CD. The A5
    # header address is also recorded before the final 'mpwd' marker.
    addresses = {'main': 0x17b4, '_A5Init3': longword(code[23], len(code[23])-8)}
    require(stubs[0x22] == (1, 0x42c6), 'Incorrect launch target')
    for name in ('GETHANDLESIZE', 'C2PSTR', 'P2CSTR'):
        m = one(interface, name)
        require(not m['refs'] and not m['gaps'] and code[1].count(m['content']) == 1,
                f'Unresolved library reference {name}')
        addresses[name] = code[1].index(m['content'])

    ordered = []
    for segment, names, start, end in [(1, MAIN, 0x42c6, 0x484c), (23, INIT, 4, 0x1b0)]:
        for name in names:
            m = one(runtime, name)
            require(m['segment'] == ('Main' if segment == 1 else '%A5Init'),
                    f'Wrong segment for {name}')
            require(m['gaps'] == ([(87, 88)] if name == '_DATAINIT' else []),
                    f'Unexpected uninitialized content in {name}')
            addresses[name] = start
            for local, delta in m['labels'].items():
                addresses[local] = start+delta
            ordered.append((segment, start, m))
            start += len(m['content'])
        require(start == end, f'Wrong runtime layout in CODE {segment}')

    references = 0
    for segment, pos, m in ordered:
        body, owner = m['content'], m['name']
        actual = code[segment][pos:pos+len(body)]
        cursor = 0
        for i, flags, target, other in sorted(m['refs']):
            require(flags in (0x10, 0x90) and cursor <= i <= len(body)-2, 'Unexpected reference')
            references += 1
            if target == '_DataInit':
                # MPW Link changed the PC-relative call into a jump-table call.
                require(owner == '_RTInit' and i == 18 and flags == 0x10
                        and word(body, i-2) == 0x4eba and word(actual, i-2) == 0x4ead
                        and actual[cursor:i-2] == body[cursor:i-2], 'Incorrect cross-segment call')
                delta, = [stub for stub, loc in stubs.items() if loc == (23, addresses[target])]
            else:
                require(body[cursor:i] == actual[cursor:i], f'Different fixed bytes in {owner}')
                if other:
                    delta = addresses[target] - addresses[other]
                elif flags == 0x10:
                    delta = addresses[target] - (pos+i)
                elif target == 'dtors__Fv':
                    delta, = [stub for stub, loc in stubs.items() if loc == (1, addresses[target])]
                else:
                    delta = symbols[target]
            require(word(actual, i) == (word(body, i)+delta) & 0xffff,
                    f'Wrong reference from {owner}+{i:#x} to {target}')
            cursor = i+2
        require(actual[cursor:] == body[cursor:], f'Incorrect end of {owner}')
    return references


def run(args):
    fork = args.fork.read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Wrong application fork')
    resources = mac_resources(fork)
    libraries = {}
    for name, digest in OBJECTS.items():
        data = (args.objects / name).read_bytes()
        require(sha256(data).hexdigest() == digest, f'Unexpected {name} data fork')
        libraries[name] = read_object(data)
    runtime = libraries['Runtime323.o']
    interface = libraries['Interface323.o']
    refs = compare(resources, runtime, interface)
    require(refs == 83, 'Unexpected code reference count')
    print(f'MPW 3.2.3 checks {refs} references across {len(MAIN)+len(INIT)} modules.')
    print('Main 42c6..484c, 1414 bytes. A5Init 0004..01b0, 428 bytes including one zero gap.')
    for key, names in [('Runtime320.o', ('ULMULTS', 'LDIVTS', 'ULMODTS')),
                       ('Runtime330.o', ('__CplusInit', 'dtors__Fv'))]:
        pairs = [(name, len(one(libraries[key], name)['content']),
                  len(one(runtime, name)['content'])) for name in names]
        require(all(a != b for _, a, b in pairs), 'Missing version distinction')
        print(key, ', '.join(f'{name} {a} vs {b}' for name, a, b in pairs))
    if args.self_test:
        for segment, offset in [(1, 0x42c6), (1, 0x4304), (1, 0x44b3), (1, 0x44b4),
                                (1, 0x484c), (23, 0x22), (23, 0x1b2)]:
            changed = resources.copy()
            name, data = changed['CODE', segment]
            damaged = bytearray(data)
            damaged[offset] ^= 1
            changed['CODE', segment] = name, bytes(damaged)
            try:
                compare(changed, runtime, interface)
            except ValueError:
                continue
            raise ValueError(f'Undetected corruption at CODE {segment} offset {offset:x}')
        print('Seven corruption controls passed.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('objects', type=Path)
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--self-test', action='store_true')
    run(parser.parse_args())
