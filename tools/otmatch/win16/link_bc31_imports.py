"""Select the OMF data-offset relocation for the ANIMATE selector constants.

The release imports __AHSHIFT and __AHINCR as data. BCC's implicit huge
pointer helper uses a loader-resolved offset for __AHSHIFT. When linking
for the CD, express this symbol as a regular offset. TLINK then generates
the additive NE import itself. The file-scope build also binds its typed
selector reference to the SDK spelling before the relocation check.
"""
import struct

from kernel_imports import kernel_imports
from link_dll_omf import Reader
from match_win16 import check, digest, omf_records, word


# Segment-relative OMF LOCAT types and FIXDAT fields emitted here by BCC 3.1.
OFFSET, POINTER, LOADER_OFFSET = 1, 3, 5
GROUP_EXTERNAL, LOCAL_SEGMENT, EXTERNAL = 0x16, 0x54, 0x56
SELECTORS = {'__AHSHIFT': 113, '__AHINCR': 114}


def data_offsets(obj):
    """Return a new link input. Only FIXUPP location types may change."""
    names = [None]
    sites = {key: [] for key in SELECTORS}
    linked = bytearray()
    code = None
    inline = False
    inline_calls = []
    for kind, record in omf_records(obj):
        fields = Reader(record)
        if kind == 0x8c:  # EXTDEF
            while fields.more():
                names.append(fields.name())
                check(fields.index() == 0, 'Unexpected EXTDEF type')
        elif kind == 0xb0:  # COMDEF participates in the external index space.
            name = fields.name()
            check(names == [None] and name == '@Image@GetImagePtr$qv'
                  and fields.index() == 0 and fields.byte() == 1 and fields.byte() == 27
                  and not fields.more(), 'Unexpected ANIMATE inline definition')
            names.append(name)
        elif kind == 0xa0:  # LEDATA
            segment = fields.index()
            if segment == 0x4001:
                # GetImagePtr is a separate, relocation-free 27-byte routine.
                check(names[1:2] == ['@Image@GetImagePtr$qv'] and not inline and
                      fields.u16() == 0 and len(record)-fields.pos == 27,
                      'Invalid ANIMATE inline body')
                inline = True
            else:
                check(segment == 1 and not inline, 'Expected ANIMATE code')
                base = fields.u16()
                code = record[fields.pos:]
        elif kind == 0x9c:  # FIXUPP
            check(code is not None, 'Missing code for ANIMATE fixups')
            changed = bytearray(record)
            while fields.more():
                pos = fields.pos
                loc = fields.byte()
                site = ((loc & 3) << 8) | fields.byte()
                form = (loc >> 2) & 15
                check(loc >> 6 == 3 and form in (OFFSET, POINTER, LOADER_OFFSET),
                      'Unexpected ANIMATE relocation')
                width = 4 if form == POINTER else 2
                check(site+width <= len(code), 'ANIMATE relocation out of bounds')
                frame = fields.byte()
                if frame == LOCAL_SEGMENT:
                    target = fields.index()
                    if names[1:2] == ['@Image@GetImagePtr$qv']:
                        check(form == POINTER and target == 0x4001,
                              'Unexpected ANIMATE inline reference')
                        inline_calls.append(base+site)
                    else:
                        check(form == POINTER and target == 1, 'Unexpected local reference')
                    continue
                if frame == GROUP_EXTERNAL:
                    check(form == OFFSET and fields.index() == 1, 'Expected DGROUP')
                else:
                    check(frame == EXTERNAL, 'Unexpected external reference')
                idx = fields.index()
                check(0 < idx < len(names), 'Unknown ANIMATE external')
                name = names[idx]
                if name not in sites:
                    check(form == POINTER, 'Unknown imported constant')
                    continue
                check(word(code, site) == 0, 'Unexpected selector addend')
                sites[name].append(base+site)
                if name == '__AHSHIFT':
                    check((form, frame) == (LOADER_OFFSET, EXTERNAL), 'Wrong shift relocation')
                    changed[pos] = (loc & 0xc3) | (OFFSET << 2)
                else:
                    check((form, frame) == (OFFSET, GROUP_EXTERNAL), 'Wrong increment relocation')
            record = bytes(changed)
        if kind != 0xa0:
            code = None
        raw = struct.pack('<BH', kind, len(record)+1) + record
        linked.extend(raw)
        linked.append(-sum(raw) & 255)
    check(inline == (names[1:2] == ['@Image@GetImagePtr$qv']),
          'Missing ANIMATE inline body')
    if inline:
        check(sorted(inline_calls) == [0x08dc, 0x0900], 'Unexpected GetImagePtr call sites')
    # Reject a stale or shifted relocation before passing it to TLINK.
    # These are assertions on the caller's sites, never destinations to edit.
    check(sites == {'__AHSHIFT': [0x0955, 0x0e57], '__AHINCR': [0x08ed]},
          'Unexpected ANIMATE selector import sites')
    linked = bytes(linked)
    # Check every other record, including each complete code and data block.
    def other_records(data):
        return [(k, r) for k, r in omf_records(data) if k != 0x9c]
    check(other_records(obj) == other_records(linked), 'Changed non-relocation record')
    return linked, sites


def bind_increment(obj):
    """Restore the SDK spelling in the reference and static declaration only."""
    from link_bc31_names import translate, verify_object

    symbol = '@Kernel@@_AHINCR'
    names = {symbol: '__AHINCR'}
    bound, changes = translate(obj, names)
    check(changes == {('external', symbol): 1, ('static', symbol): 1} and
          verify_object(obj, bound, names) == changes,
          'Invalid KERNEL selector binding')
    return bound


def stage_selectors(folder, *, file_globals=False):
    imports = kernel_imports(folder/'IMPORT.LIB')
    check(all(imports.get(n) == v for n, v in SELECTORS.items()), 'Unexpected KERNEL constants')
    path = folder/'animate.obj'
    obj = path.read_bytes()
    linked, sites = data_offsets(bind_increment(obj) if file_globals else obj)
    path.write_bytes(linked)
    return dict(compiler_object=digest(obj), linker_input=digest(linked), sites=sites)
