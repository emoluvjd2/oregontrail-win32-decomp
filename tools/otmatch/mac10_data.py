"""Build Macintosh diskette CODE 21 from MPW objects and the A5 symbol map.

The diskette uses the older, per-module MPW initializer. The later CD
compresses across variable boundaries. Both start with a zero-filled
application world and add A5 to the three runtime pointers at launch.
No application resource or expanded image is an input to this linker.
"""

from check_mac_mpw import read_object, require
from mac10_layout import GLOBALS
import mac10_runtime as runtime


def _declarations(objects, layout):
    """Coalesce common definitions only when every byte agrees.

    Several compilation units declare the same application variables.
    Compiler-generated local constants instead have unit-specific names.
    In particular, equal strings at distinct addresses must stay separate.
    """
    values = {}
    for unit, raw in objects.items():
        seen = set()
        for module in read_object(raw, literal_prefix=unit):
            if not module['data']:
                continue
            name = module['name']
            require(name in layout and name != 'qd' and name not in seen,
                    f'Unexpected data declaration {unit}.{name}')
            seen.add(name)
            value = bytes(module['content'])
            size = layout[name][1]
            require(len(value) == module['data_size'] == size > 0
                    and module['module_flags'] == (1 if module.get('literal') else 9)
                    and not module['labels'] and not module['refs']
                    and not module['gaps'] and 'size' not in module,
                    f'Unexpected MPW data record {unit}.{name}')
            require(values.setdefault(name, value) == value,
                    f'Conflicting initial values for {unit}.{name}')
    missing = layout.keys() - values.keys() - {'qd'}
    require(not missing, 'Missing MPW data declarations ' + ', '.join(sorted(missing)))
    return values


def _literal(spans, start, data):
    """Keep one literal from the first through the last nonzero byte.

    Zeros inside arrays stay present, even where a long run of them
    would be cheaper to skip. A fully zero module needs no record.
    """
    end = len(data.rstrip(b'\0'))
    if end:
        first = len(data) - len(data.lstrip(b'\0'))
        spans.append((start + first, start + end))


def link_storage(objects, libraries, layout=GLOBALS, disk=runtime.DISK10):
    """Return the expanded image, literal spans, pointer sites and unowned gaps.

    Gaps are A5-relative (offset, size) pairs for zero-initialized space
    between known declarations. An odd-sized definition owns its one
    byte of alignment padding. A complete build leaves no gaps.
    """
    symbols, storage, pointers, sizes = runtime.runtime_layout(libraries)
    require(layout.get('qd') == (symbols['qd'], symbols['QUICKDRAW'] - symbols['qd']),
            'QuickDraw globals disagree with MPW 3.1')
    values = _declarations(objects, layout)
    world = bytearray(disk.world_size)
    boundary = len(world) - len(storage)
    spans, gaps = [], []
    cursor = 0
    for name in sorted(values, key=layout.get):
        offset, size = layout[name]
        start = len(world) + offset
        end = start + size
        require(cursor <= start and not start % 2 and end <= boundary,
                f'Unaligned, overlapping or out-of-range A5 storage for {name}')
        if cursor < start:
            gaps.append((cursor - len(world), start - cursor))
        world[start:end] = values[name]
        _literal(spans, start, values[name])
        cursor = end + end % 2
    if cursor < boundary:
        gaps.append((cursor - len(world), boundary - cursor))

    # _IntEnv contains signed displacements to _SAGlbls. The SDK linker
    # has resolved those symbols. The initializer still needs to add A5
    # at each site when the application starts.
    world[boundary:] = storage
    cursor = boundary
    for size in sizes:
        _literal(spans, cursor, world[cursor:cursor+size])
        cursor += size
    return bytes(world), spans, [boundary + site for site in pointers], gaps


def build_init_resource(objects, libraries, layout=GLOBALS, disk=runtime.DISK10):
    """Link the header, _DataInit, ZeroBuffer, game data and '%A5i' trailer."""
    prefix = runtime.build_init_prefix(libraries, disk)
    world, spans, pointers, gaps = link_storage(objects, libraries, layout, disk)
    require(not gaps, f'Unassigned diskette A5 storage {gaps}')
    require(len(prefix) == runtime.STREAM_START and len(spans) == disk.literals and len(pointers) == 3,
            'Incomplete diskette A5 initializer')
    return prefix + runtime.encode_stream(world, spans, pointers)
