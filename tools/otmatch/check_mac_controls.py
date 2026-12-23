"""Build the Page, Picture and Index Control Manager resources with MPW C 3.1."""
from hashlib import sha256
import json
from pathlib import Path
import struct

from check_mac_mpw import ROOT, read_object, require, segment_constants, word
from check_mac_runtime import layout, link_segment, load
from check_mac_scopes import inventory
from mac_mpw_guest import compile_unit


TEMPLATE = '3adf62ae4468ac1b0d561a0589bea9e55aa1bd1d8c6f348218351f3f5b91a4b7'
SOURCE = '2c0e5173035afeab7c0644138bc8a493b08d1fd0d6635b95ff121e16d0ba8f1f'
OBJECT = '6cc53b221a68c3248c5532e753792a2057bd41bc30a19effcdd020eb8c6a935a'
# Each entry point is followed by its helper and any local artwork.
# The same compiled GetColor module belongs in two independent resources.
CONTROLS = {
    8: ('PAGECDEF', 'GetColor'),
    10: ('ICONPUSHBUTTON', 'Pt2Next', 'buttonUp', 'buttonDown'),
    14: ('INDEXCDEF', 'GetColor'),
}


def picture_storage(raw):
    """Put only the two compiled bitmap arrays in the movable Controls segment.

    MPW Link treats ordinary C data as A5 globals. Here it needs local
    addresses. A separate MPW v2 object gives the arrays named segment
    storage. Apple Lib keeps the original code and all its references.
    """
    require(sha256(raw).hexdigest() == OBJECT, 'Unexpected controls.o')
    arrays = [m for m in read_object(raw) if m['data']]
    names = CONTROLS[10][2:]
    require(tuple(m['name'] for m in arrays) == names, 'Wrong Picture arrays')
    require(all(m['data_size'] == 46*6 for m in arrays), 'Unexpected Picture bitmap')
    return segment_constants('Controls', arrays)


def local_references(module, pictures):
    """Make the two picture addresses local to the movable resource.

    MPW C emits an A5 reference for a file-scope array. The Control Manager
    loads the whole CDEF as one handle. Its own constant data uses the same
    PC-relative addressing as local calls, independent of the caller's A5.
    """
    body = bytearray(module['content'])
    refs = []
    seen = set()
    for offset, flags, target, base in module['refs']:
        require(base is None and 2 <= offset <= len(body)-2 and not offset % 2,
                'Invalid control relocation')
        opcode = word(body, offset-2)
        if target in pictures:
            require(target not in seen and flags == 0x90 and opcode == 0x41ed,
                    'Expected one LEA d16(A5),A0 per button image')
            struct.pack_into('>H', body, offset-2, 0x41fa)  # LEA d16(PC),A0
            seen.add(target)
        else:
            require(flags == 0x10 and opcode == 0x4eba, 'Expected PC-relative JSR')
        refs.append((offset, 0x10, target, None))
    require(seen == set(pictures), 'Missing artwork reference')
    return dict(module, refs=refs, content=body)


def link(modules, runtime, number):
    entry, helper, *art = CONTROLS[number]
    first = local_references(modules[entry], art)
    functions = [first, modules[helper]]
    require(not modules[helper]['refs'], 'Expected a self-contained control helper')
    symbols, positions, end = layout(functions, 0, 'Controls')
    images = bytearray()
    for name in art:
        image = modules[name]
        require(image['data'] and not image['refs'] and len(image['content']) == 46*6,
                f'Wrong bitmap {name}')
        symbols[name] = end + len(images)
        images.extend(image['content'])
    start, tail = runtime.cdef_sections[number]
    imports = runtime.cdef_symbols[number]
    require(end + len(images) == start and not symbols.keys() & imports.keys(),
            f'Unexpected CDEF {number} library placement')
    require(all(name in symbols or name in imports for _, _, name, _ in first['refs']),
            f'Missing CDEF {number} symbols. Check the MPW 3.1 libraries.')
    linked = link_segment(positions, {**symbols, **imports}, {}, {})
    return linked + images, tail, symbols


def check(number, raw, expected):
    require(raw == expected, f'CDEF {number} differs from the CD')


def control_source(media):
    """Expand only the two bitmap initializers in the disposable MPW input."""
    # The older single-file comparison hashes the template before expansion.
    # Recreate its original blank line after the two bitmap declarations.
    directory = ROOT / 'src/otmac'
    source = (directory / 'controls.c').read_bytes().replace(b'\r\n', b'\n')
    faces = (directory / 'button_faces.h').read_bytes().replace(b'\r\n', b'\n')
    source = source.replace(b'#include "button_faces.h"', faces + b'\n')
    require(sha256(source).hexdigest() == TEMPLATE, 'Unexpected control template')
    picture = media['CDEF', 10][1]
    for name, start in (('buttonUp', 1256), ('buttonDown', 1532)):
        marker = f'    CD_BITMAP({name})'.encode('ascii')
        image = picture[start:start+46*6]
        require(source.count(marker) == 1 and len(image) == 46*6
                and all((v & 63) == 0 for v in image[5::6]), f'Invalid bitmap for {name}')
        rows = struct.iter_unpack('>3H', image)
        values = b'\n'.join(b'    {0x%04x, 0x%04x, 0x%04x},' % row for row in rows)
        source = source.replace(marker, values)
    require(sha256(source).hexdigest() == SOURCE, 'Unexpected CD control artwork')
    return source


def build_controls(directory, media, libraries, kit, obj, tests):
    source = control_source(media)
    directory.mkdir()
    raw = (obj.read_bytes() if obj else
           compile_unit(directory, kit, 'controls', source, SOURCE, 4592))
    require(sha256(raw).hexdigest() == OBJECT, 'Wrong MPW 3.1 controls object')
    (directory/'controls.o').write_bytes(raw)
    objects = read_object(raw)
    modules = {m['name']: m for m in objects}
    expected = {name for row in CONTROLS.values() for name in row}
    require(len(modules) == len(objects) and modules.keys() == expected and
            not any(m['gaps'] for m in objects), 'Unexpected MPW control modules')
    runtime = load(libraries)
    # The independent static walk reads the names immediately after the RTS
    # or Pascal return. Verify the entry addresses and the complete footers.
    rows, _ = inventory(media)
    entries = {(r['resource'], r['name']): r for r in rows
               if r['kind'] == 'CDEF' and r.get('name')}
    sections = []
    rejected = 0
    for n, names in CONTROLS.items():
        prefix, tail, symbols = link(modules, runtime, n)
        original = media['CDEF', n][1]
        check(n, prefix+tail, original)
        points = {len(prefix)-1, len(original)-1}
        for name in names[:2]:
            row = entries[n, name]
            require(row['start'] == symbols[name], f'Wrong {name} entry')
            points.update([row['start'], row['end']-1, row['end']+1])
        for name in names[2:]:
            points.add(symbols[name])
        for offset, _, _, _ in modules[names[0]]['refs']:
            points.add(offset+1)
        if tests:
            for pos in sorted(points):
                altered = bytearray(prefix+tail)
                altered[pos] ^= 1
                try:
                    check(n, altered, original)
                except ValueError:
                    rejected += 1
                else:
                    raise ValueError(f'CDEF {n} accepted a change at {pos:04x}')
        # Only publish the object contribution here. The runtime's own
        # separately verified section supplies the tail during packaging.
        path = directory/f'CDEF-{n}.bin'
        path.write_bytes(prefix)
        sections.append(dict(id=n, start=0, size=len(prefix), symbols=symbols,
                             references=len(modules[names[0]]['refs']), file=path.name,
                             sha256=sha256(prefix).hexdigest(),
                             complete_sha256=sha256(prefix+tail).hexdigest()))
    report = dict(sections=sections, rejected_changes=rejected)
    (directory/'layout.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print(f'All three MPW 3.1 controls match. {rejected} altered comparisons rejected.')
    return report
