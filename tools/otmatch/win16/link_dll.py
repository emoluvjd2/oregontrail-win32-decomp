"""Link OREGONSP from Borland objects using the CD's NE conventions.

This writer handles the three segments, single KERNEL import module and
movable WEP export in OREGON.DEF. RLINK binds the resource file separately.
Only the Borland DOS stub comes from a new TLINK build. No CD file is input.
"""

from hashlib import sha256
import re
import struct

from match_win16 import check


# The two one-byte linker fields in the CD header. They are independent of
# the application's target Windows version (3.0) and the compiler version.
CD_VERSION = (5, 10)
WINDOWS_30 = 0x0300
SECTOR_SHIFT = 9
SECTOR = 1 << SECTOR_SHIFT
STUB_SHA256 = '79b722857b58dbb3cf18ba773022c550959271881aab196fdaae37f919769ddb'


def dos_stub(control):
    """Use the standard DOS stub supplied by the installed Borland linker."""
    offset = struct.unpack_from('<I', control, 60)[0]
    check(control[offset:offset+2] == b'NE' and sha256(control[:offset]).hexdigest() == STUB_SHA256,
          'Unexpected TLINK stub')
    return control[:offset]


def name_record(name, ordinal):
    raw = name.encode('ascii')
    return bytes([len(raw)]) + raw + struct.pack('<H', ordinal)


def encode_dll(stub, definition, linked, version):
    """Write the unbound DLL from segment images and resolved OMF symbols."""
    match = re.fullmatch(
        r"LIBRARY (\w+) DESCRIPTION '([^']+)' EXETYPE WINDOWS "
        r"CODE PRELOAD MOVEABLE DISCARDABLE DATA PRELOAD FIXED SINGLE "
        r"HEAPSIZE (\d+) EXPORTS WEP @1 RESIDENTNAME", ' '.join(definition.split()))
    check(match is not None, 'Unsupported OREGONSP module definition')
    library, description, heap = match.groups()
    check(set(linked.segments) == set(linked.relocations) == {1, 2, 3},
          'Expected startup, LibMain and DGROUP segments')
    cs, ip = linked.entry
    wep_segment, wep = linked.symbols['WEP']
    check(linked.symbols['LibEntry'] == linked.entry and cs == wep_segment == 1
          and max(ip, wep) < len(linked.segments[1]) and linked.symbols['LIBMAIN'] == (2, 0),
          'Unexpected entry points')

    # Resident names include the library name at ordinal zero. Imports use
    # a module-reference index into the length-prefixed name table.
    resident = name_record(library, 0) + name_record('WEP', 1) + b'\0'
    module_refs = struct.pack('<H', 1)
    imports = b'\0\x06KERNEL'
    # One movable entry, exported with a shared data segment. INT 3F is the
    # movable-entry marker in the NE table. The trailing word ends the table.
    entries = struct.pack('<6BHH', 1, 0xff, 3, 0xcd, 0x3f, wep_segment, wep, 0)
    nonresident = name_record(description, 0) + b'\0'
    segment_table = 0x40
    resource_table = segment_table + 8 * len(linked.segments)
    resident_table = resource_table  # no resources until RLINK
    module_table = resident_table + len(resident)
    import_table = module_table + len(module_refs)
    entry_table = import_table + len(imports)
    names_offset = len(stub) + entry_table + len(entries)

    header = bytearray(64)
    struct.pack_into('<2sBBHH', header, 0, b'NE', *version, entry_table, len(entries))
    # Library, single data instance, 8086. No private stack for this DLL.
    struct.pack_into('<8H', header, 12, 0x8009, 3, int(heap), 0, ip, cs, 0, 0)
    struct.pack_into('<8HI', header, 28, 3, 1, len(nonresident), segment_table, resource_table,
                     resident_table, module_table, import_table, names_offset)
    struct.pack_into('<HHHB', header, 48, 1, SECTOR_SHIFT, 0, 2)
    struct.pack_into('<H', header, 62, WINDOWS_30)

    table = bytearray()
    body = bytearray()
    for number in (1, 2, 3):
        offset = names_offset + len(nonresident) + len(body)
        padding = -offset % SECTOR
        body.extend(bytes(padding))
        segment = linked.segments[number]
        fixups = linked.relocations[number]
        check(0 < len(segment) < 65536 and fixups, 'Expected a relocated NE segment')
        # Both code segments are movable and discardable. DGROUP is fixed,
        # shared and writable. All three have relocation records.
        flags = 0x0d61 if number == 3 else 0x1d50
        table.extend(struct.pack('<4H', (offset+padding) // SECTOR, len(segment), flags, len(segment)))
        body.extend(segment)
        body.extend(struct.pack('<H', len(fixups)))
        for fixup in fixups:
            body.extend(struct.pack('<BBHHH', *fixup))
    return b''.join((stub, header, table, resident, module_refs, imports, entries, nonresident, body))


def link_cd_dll(directory, objects):
    """Generate both versions from the same objects. Only the stub is reused."""
    from kernel_imports import kernel_imports
    from link_dll_omf import link_dll

    control = (directory/'VENDOR.DLL').read_bytes()
    definition = (directory/'OREGON.DEF').read_text(encoding='ascii')
    stub = dos_stub(control)
    inputs = {name.upper()+'.OBJ': (directory/(name.upper()+'.OBJ')).read_bytes()
              for name in objects}
    check(len(inputs) == len(objects), 'Repeated DLL object')
    linked = link_dll(inputs, kernel_imports(directory/'IMPORT.LIB'))
    text = (directory/'OREGON.MAP').read_text(encoding='cp437')
    sections = text.split('Publics by Value')
    check(len(sections) == 2, 'Missing TLINK public symbol listings')
    for section in sections:
        rows = re.findall(r'^ +([0-9A-F]{4}):([0-9A-F]{4}) +(?:idle +)?(\S+) *$', section, re.M)
        publics = {name: (int(segment, 16), int(offset, 16)) for segment, offset, name in rows}
        check(len(rows) == len(publics) and publics == linked.symbols,
              'OMF symbols disagree with the TLINK map')
    # The control includes every segment, all fixups, names and inter-segment
    # padding. Do not issue a release image if this link diverges from TLINK.
    version = struct.unpack_from('<BB', control, len(stub)+2)
    check(encode_dll(stub, definition, linked, version) == control,
          'OMF link differs from unbound TLINK DLL')
    return encode_dll(stub, definition, linked, CD_VERSION)


def verify_bound_link(directory):
    """Require RLINK to preserve everything except the chosen linker version."""
    control = (directory/'TLINK.DLL').read_bytes()
    product = (directory/'OREGON.DLL').read_bytes()
    offset = len(dos_stub(control)) + 2
    original = (directory/'VENDOR.DLL').read_bytes()
    check(product[:offset] == control[:offset] and product[offset+2:] == control[offset+2:]
          and product[offset:offset+2] == bytes(CD_VERSION)
          and control[offset:offset+2] == original[offset:offset+2],
          'Unexpected RLINK difference')
    return dict(control_sha256=sha256(control).hexdigest(),
                control_version=list(control[offset:offset+2]), version=list(CD_VERSION),
                stub_sha256=STUB_SHA256, unbound_sha256=sha256(original).hexdigest(),
                release_sha256=sha256((directory/'RELEASE.DLL').read_bytes()).hexdigest())
