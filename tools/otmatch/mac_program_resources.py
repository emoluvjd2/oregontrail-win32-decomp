"""Recover the classic application resource catalogue from the linked units.

The Rez source lists the executable resources. The CD supplies media only
to the catalogue builder. List order, physical order and Pascal string
order are independent in a classic Macintosh resource fork.
"""
from dataclasses import dataclass, replace
from hashlib import sha256
import re

from check_mac_runtime import CONTROL_SIZES
from check_mac_scopes import ROOT, require
from mac_mpw_guest import compile_unit
from mac_resource_fork import Entry, PROGRAM


SOURCE = '8b67cdbfef60fc33c33bc00aa6805b337767195ce3e3cd26341d786f81205391'
FLAGS = {'locked': 0x10, 'preload': 0x04, 'purgeable': 0x20}
READ = re.compile(r"""read '(CODE|CDEF|LDEF)' \((\d+)(?:, "([^"]+)")?((?:, [a-z]+)*)\) "([^"]+)";""")


@dataclass(frozen=True)
class Declaration:
    key: tuple
    name: str | None
    attributes: int
    filename: str
    statement: str


def declarations():
    """The same read statements drive the portable build and Apple's Rez."""
    source = (ROOT/'src/otmac/program.r').read_bytes().replace(b'\r\n', b'\n')
    require(sha256(source).hexdigest() == SOURCE, 'Changed application resource source')
    items = {}
    for line in re.sub(r'/\*.*?\*/', '', source.decode('ascii'), flags=re.S).splitlines():
        if not line.strip():
            continue
        match = READ.fullmatch(line)
        require(match, f'Invalid program resource declaration {line}')
        kind, number, name, flags, filename = match.groups()
        key = kind, int(number)
        expected = f'CODE-{key[1]:02d}.bin' if kind == 'CODE' else f'{kind}-{number}.bin'
        require(key not in items and filename == expected, f'Wrong input file for {key}')
        attributes = sum(FLAGS[flag] for flag in flags.split(', ')[1:])
        items[key] = Declaration(key, name, attributes, filename, line)
    return items


def insert_after(order, anchor, group):
    at = order.index(anchor) + 1
    order[at:at] = group


def application_catalog(assets, program, ledger):
    """Merge program groups between named media records, using no CD program entries."""
    media = {e.key: e for e in assets}
    require(len(media) == len(assets) and not any(k[0] in PROGRAM for k in media),
            'Expected distinct non-program assets')
    # Lengths for partial resources describe the target layout only.
    # Missing bytes never go into a resource or a linked-byte count.
    sizes = {('CODE', 0): ledger['jump_table']['size'], ('LDEF', 1): 6}
    sizes.update({('CDEF', n): size for n, size in CONTROL_SIZES.items()})
    for segment in ledger['segments']:
        key = ('CODE', segment['number'])
        require(program[key].name == segment['name'], 'CODE segment name differs from Rez source')
        sizes[key] = segment['size']
    require(program.keys() == sizes.keys(), 'Resource declarations disagree with the linker')

    records = list(media)
    payloads = [e.key for e in sorted(assets, key=lambda e: e.data_order)]
    strings = [e.key for e in sorted(assets, key=lambda e: e.name_order) if e.name is not None]
    controls = [key for key in program if key[0] == 'CDEF']
    code = [key for key in program if key[0] == 'CODE']
    definition = [('LDEF', 1)]
    # The controls appear together in the reference list. Their data
    # and names have two insertion points because Picture was separate.
    insert_after(records, ('CNTL', 6033), controls)
    insert_after(records, ('MECC', 2), definition)
    insert_after(records, ('PTHN', 200), code)
    insert_after(payloads, ('CNTL', 6010), controls[:2])
    insert_after(payloads, ('icl4', 133), controls[2:])
    insert_after(payloads, ('MECC', 3), definition)
    insert_after(payloads, ('STR#', 2113), code)
    insert_after(strings, ('CNTL', 6010), controls[:2])
    insert_after(strings, ('DITL', 6191), controls[2:])
    # CODE 0 is anonymous. Main precedes the remaining segment names,
    # which the linker wrote in reverse segment order.
    strings.extend([code[1], *reversed(code[2:])])
    positions = {key: i for i, key in enumerate(payloads)}
    names = {key: i for i, key in enumerate(strings)}
    entries = {**media, **{key: Entry(key, d.attributes, d.name, -1, -1, sizes[key])
                           for key, d in program.items()}}
    require(len(entries) == len(records) == len(positions) and set(records) == set(positions)
            and set(names) == {k for k, e in entries.items() if e.name is not None},
            'Missing resource or name position')
    return [replace(entries[k], data_order=positions[k], name_order=names.get(k, -1))
            for k in records]


def compare_dump(raw, selected, linked):
    """Check every resource in the mps output, including names and attributes."""
    lines = iter(raw.decode('mac_roman').splitlines())
    for d in selected:
        kind, number = d.key
        fields = [str(number)]
        if d.name is not None:
            fields.append(f'"{d.name}"')
        fields.extend(flag for flag, bit in FLAGS.items() if d.attributes & bit)
        expected = f"data '{kind}' ({', '.join(fields)}) {{"
        require(next((line for line in lines if line), None) == expected,
                f'Unexpected Rez attributes or order for {d.key}')
        data = bytearray()
        for line in lines:
            if line == '};':
                break
            match = re.fullmatch(r'\s*\$"([A-F0-9 ]+)"\s+/\*.*\*/\s*', line)
            require(match, f'Invalid resource dump for {d.key}')
            data.extend(bytes.fromhex(match[1]))
        else:
            raise ValueError(f'Unterminated resource {d.key}')
        require(data == linked[d.key], f'Apple Rez changed {d.key}')
    require(not any(lines), 'Unexpected additional Rez output')


def check_rez(work, kit, program, linked):
    """Ask Apple Rez to compile only the linked, complete resources."""
    selected = [d for d in program.values() if d.key in linked]
    require(len(selected) == len(linked) > 0, 'No matching Rez inputs')
    source = ''.join(d.statement + '\n' for d in selected).encode('ascii')
    files = {d.filename: linked[d.key] for d in selected}
    dump = compile_unit(work, kit, 'program', source, sha256(source).hexdigest(),
                        None, payloads=files)
    compare_dump(dump, selected, linked)
    print(f"Apple Rez verified {len(selected)} program resources, "
          f"{sum(map(len, linked.values())):,} bytes.")
