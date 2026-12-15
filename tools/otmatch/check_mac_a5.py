"""Recover the Mac application's A5 image from named MPW object data modules."""
from hashlib import sha256
import json
from pathlib import Path
import struct

from mac_mpw_guest import compile_unit
from check_mac_mpw import ROOT, read_object, require, unpack_globals
from check_mac_mpw_game import GLOBALS, OBJECT, check_globals


DATA_TEMPLATE = '467bced45012cb0a66f3342e32ed84fe7140cef4673b029b68b734d2d9d7d5d9'
DATA_SOURCE = 'b58bdebbfbefff435f6d4225d53da00d7e5a3a919644dbde8e8311a33935636b'
DATA_OBJECT = '163864536e0a5f34facfd9b3e2337faed4164cb021efd490a7be86de1687f1de'

# A5 displacement, storage size, referring CODE resource, instruction offset
# and opcode. The signed displacement is the first extension word in each
# of these PEA, LEA, MOVE, TST or CMP instructions. Keep independent anchors
# even for adjacent equal initializers.
FIELDS = {
    'pageNumberSpace': (-0x34ae, 4, 4, 0x0648, 0x486d),
    'pageTotalSuffix': (-0x34aa, 8, 4, 0x0670, 0x486d),
    'pageNumber': (-0x349e, 2, 4, 0x0bea, 0x3b40),
    'centeredAlertError': (-0x3486, 16, 1, 0x01a0, 0x486d),
    'getAlertError': (-0x3476, 10, 1, 0x0666, 0x486d),
    'openModalError': (-0x346c, 18, 1, 0x0ac0, 0x486d),
    'reopenModalError': (-0x3458, 18, 1, 0x10b6, 0x486d),
    'configInitFirst': (-0x3446, 12, 3, 0x0a8e, 0x486d),
    'configInitSecond': (-0x343a, 12, 3, 0x0aae, 0x486d),
    'configInitThird': (-0x342e, 12, 3, 0x0aca, 0x486d),
    'configCloseError': (-0x3422, 16, 9, 0x04bc, 0x486d),
    'configCreateError': (-0x3412, 14, 9, 0x050a, 0x486d),
    'configDelayError': (-0x3404, 14, 9, 0x0d4e, 0x486d),
    'configOpenMasterError': (-0x33f6, 12, 9, 0x0e0e, 0x486d),
    'networkZone': (-0x3304, 33, 9, 0x0bd4, 0x486d),
    'networkObject': (-0x32e2, 33, 9, 0x0bce, 0x486d),
    'configEnabled': (-0x32c0, 1, 9, 0x03b6, 0x4a2d),
    'configFile': (-0x32ba, 2, 9, 0x06d4, 0x486d),
    'saveAllocationError': (-0x32b4, 16, 7, 0x015a, 0x486d),
    'savedGameName': (-0x32a4, 12, 7, 0x0180, 0x486d),
    'loadAllocationError': (-0x3298, 16, 7, 0x0240, 0x486d),
    'wrongVersionMessage': (-0x3288, 56, 7, 0x0288, 0x486d),
    'gameCloseError': (-0x3250, 16, 7, 0x039c, 0x486d),
    'getFileError': (-0x3240, 16, 7, 0x070c, 0x486d),
    'putFileError': (-0x322e, 16, 7, 0x07d4, 0x486d),
    'savePrompt': (-0x321e, 24, 7, 0x0814, 0x486d),
    'confirmSavePrompt': (-0x3206, 24, 7, 0x082a, 0x486d),
    'gameFile': (-0x315e, 2, 7, 0x04ac, 0x486d),
    'displayPanels': (-0x314a, 112, 10, 0x2010, 0x41ed),
    'panelOrange': (-0x2f70, 6, 10, 0x2200, 0x486d),
    'exportResourceError': (-0x2ef2, 16, 4, 0x11b2, 0x486d),
    'exportPrompt': (-0x2ee2, 16, 4, 0x11ee, 0x486d),
    'logName': (-0x2ed2, 12, 4, 0x11f2, 0x486d),
    'exportFile': (-0x2e8a, 2, 4, 0x1264, 0x486d),
    'transferStatus': (-0x2e70, 1, 4, 0x1a8a, 0x102d),
    'trailSceneFrames': (-0x2b7e, 36, 1, 0x410a, 0x41ed),
    'huntFirstNameKey': (-0x2952, 4, 7, 0x0abe, 0x486d),
    'huntFirstValueKey': (-0x294e, 4, 7, 0x0acc, 0x486d),
    'huntPartyKey': (-0x294a, 4, 7, 0x0b38, 0x486d),
    'huntAmountKey': (-0x2946, 4, 7, 0x0b46, 0x486d),
    'huntUnitKey': (-0x2942, 4, 7, 0x0b56, 0x486d),
    'huntReturnKey': (-0x293e, 4, 7, 0x0cc0, 0x486d),
    'weightVariation': (-0x281a, 22, 14, 0x28d6, 0x43ed),
    'minimumWeight': (-0x2804, 22, 14, 0x28ca, 0x41ed),
    'animalDelay': (-0x27ee, 22, 14, 0x1fe6, 0x41ed),
    'animalStep': (-0x27d8, 22, 14, 0x1cde, 0x41ed),
    'animalEndFrames': (-0x27c2, 22, 14, 0x2004, 0x41ed),
    'animalStartFrames': (-0x27ac, 22, 14, 0x1ff6, 0x41ed),
    'animalFrameCount': (-0x2796, 22, 14, 0x1f88, 0x47ed),
    'huntGray': (-0x24b2, 6, 14, 0x00b2, 0x43ed),
    'huntBlue': (-0x24ac, 6, 14, 0x005a, 0x43ed),
    'huntWhite': (-0x24a6, 6, 14, 0x012a, 0x43ed),
    'huntGreen': (-0x24a0, 6, 14, 0x0096, 0x43ed),
    'huntYellow': (-0x249a, 6, 14, 0x00c4, 0x43ed),
    'huntMovementPaused': (-0x233c, 1, 14, 0x1dc4, 0x4a2d),
    'huntSeconds': (-0x233a, 12, 14, 0x1600, 0x41ed),
    'paletteToNibble': (-0x2312, 256, 10, 0x4650, 0x47ed),
    'newMenuBarError': (-0x2106, 12, 3, 0x0c44, 0x486d),
    'initError': (-0x20fa, 8, 3, 0x0cb4, 0x486d),
    'allocateWindowError': (-0x20f2, 16, 3, 0x0ce8, 0x486d),
    'getWindowError': (-0x20e2, 14, 3, 0x0d30, 0x486d),
    'dataFilesMissing': (-0x20d4, 30, 3, 0x0ed4, 0x486d),
    'editGetError': (-0x20a4, 24, 16, 0x0410, 0x486d),
    'editReleaseError': (-0x208c, 28, 16, 0x0442, 0x486d),
    'highScoreOpenError': (-0x206e, 12, 16, 0x07f2, 0x486d),
    'highScoreCloseError': (-0x2062, 12, 16, 0x0852, 0x486d),
    'listInstallError': (-0x2056, 14, 16, 0x0ee4, 0x486d),
    'installListError': (-0x2048, 14, 16, 0x0f3c, 0x486d),
    'passwordInstallError': (-0x203a, 12, 16, 0x12ee, 0x486d),
    'networkAlertError': (-0x202e, 13, 16, 0x1352, 0x486d),
    'networkStatusBox': (-0x2016, 8, 16, 0x1544, 0x43ed),
    'networkListBox': (-0x200e, 8, 16, 0x152c, 0x486d),
    'articleText': (-0x1ff2, 6, 7, 0x181a, 0x486d),
    'startupFirst': (-0x1fbe, 14, 3, 0x111c, 0x486d),
    'startupSecond': (-0x1fb0, 14, 3, 0x1166, 0x486d),
    'heapSizeError': (-0x1fa2, 10, 3, 0x1196, 0x486d),
    'memorySizeError': (-0x1f98, 10, 3, 0x11ba, 0x486d),
    'startupThird': (-0x1f8e, 14, 3, 0x11d6, 0x486d),
    'diskReadError': (-0x1f80, 12, 1, 0x1f3c, 0x486d),
    'diskWriteError': (-0x1f74, 12, 1, 0x1f8e, 0x486d),
    'modelInitFourth': (-0x1da6, 12, 3, 0x14b2, 0x486d),
    'modelInitThird': (-0x1d9a, 12, 3, 0x14f4, 0x486d),
    'modelInitFirst': (-0x1d8e, 12, 3, 0x1538, 0x486d),
    'modelInitSecond': (-0x1d82, 12, 3, 0x158c, 0x486d),
    'packetInitFirst': (-0x1c20, 10, 3, 0x15ba, 0x486d),
    'packetInitFourth': (-0x1c16, 10, 3, 0x1608, 0x486d),
    'packetInitFifth': (-0x1c0c, 10, 3, 0x165c, 0x486d),
    'soundResource': (-0x184c, 2, 1, 0x3202, 0xb06d),
    'healthyText': (-0x0c48, 12, 4, 0x463a, 0x486d),
    'healthNameKey': (-0x0c3c, 4, 4, 0x471a, 0x486d),
    'healthValueKey': (-0x0c38, 4, 4, 0x47c4, 0x486d),
    'healthDetailSpace': (-0x0c34, 6, 4, 0x47e4, 0x486d),
    'healthDetailKey': (-0x0c2e, 4, 4, 0x47fa, 0x486d),
    'journeyNameKey': (-0x0c2a, 4, 4, 0x480e, 0x486d),
    'journeyValueSpace': (-0x0c26, 6, 4, 0x482c, 0x486d),
    'journeyValueKey': (-0x0c20, 4, 4, 0x4842, 0x486d),
}


def data_source(world):
    """Restore the two CD messages from their A5 slots for the MPW guest."""
    source = (ROOT/'src/otmac/application_data.c').read_bytes().replace(b'\r\n', b'\n')
    require(sha256(source).hexdigest() == DATA_TEMPLATE, 'Unexpected application data template')
    for name in ('wrongVersionMessage', 'dataFilesMissing'):
        offset, size = FIELDS[name][:2]
        start = len(world) + offset
        slot = world[start:start+size]
        marker = f'CD_MESSAGE({name})'.encode('ascii')
        require(source.count(marker) == 1 and len(slot) == size and 0 < slot[0] < size-1,
                f'Invalid CD message extent for {name}')
        text = slot[1:1+slot[0]]
        require(not any(slot[1+slot[0]:]) and all(32 <= b < 127 and b not in b'"\\' for b in text),
                f'Invalid CD message text for {name}')
        source = source.replace(marker, b'"\\p' + text + b'"')
    require(sha256(source).hexdigest() == DATA_SOURCE, 'Unexpected CD application messages')
    return source


def application_data(directory, kit, data_object, world):
    source = data_source(world)
    raw = data_object.read_bytes() if data_object else compile_unit(
        directory, kit, 'application_data', source, DATA_SOURCE, 4990)
    require(sha256(raw).hexdigest() == DATA_OBJECT, 'Wrong MPW application data object')
    if directory:
        (directory/'application_data.o').write_bytes(raw)
    return read_object(raw)


def check_accesses(resources):
    for name, (offset, size, number, pc, op) in FIELDS.items():
        code = resources['CODE', number][1]
        require(struct.unpack_from('>Hh', code, pc) == (op, offset), f'Wrong A5 access to {name}')


def check_values(spans, game, world):
    for row in spans:
        lo = row['start']
        hi = lo+row['size']
        require(game[lo:hi] == world[lo:hi], f"Incorrect global {row['name']}")


def self_test(resources, spans, image, world):
    """Corrupt each new global's access and its object value separately."""
    rejected = 0
    for row in spans:
        if row['object'] != 'application_data.o':
            continue
        name = row['name']
        _, _, number, pc, _ = FIELDS[name]
        title, raw = resources['CODE', number]
        damaged = bytearray(raw)
        damaged[pc+3] ^= 1
        altered = dict(resources)
        altered['CODE', number] = title, bytes(damaged)
        bad_image = bytearray(image)
        bad_image[row['start']] ^= 1
        for fn, args in ((check_accesses, (altered,)), (check_values, (spans, bad_image, world))):
            try:
                fn(*args)
            except ValueError:
                rejected += 1
            else:
                raise ValueError(f'Undetected change to {name}')
    require(rejected == 2*len(FIELDS), 'Incomplete application data controls')
    return rejected


def place(image, base, bindings, modules, provenance, spans):
    """Place only complete object data modules. Reject overlapping definitions."""
    require(list(bindings) == [m['name'] for m in modules], 'Wrong data module order')
    for m in modules:
        name = m['name']
        offset, size = bindings[name]
        require(m['data'] and m['module_flags'] == 9 and m['data_size'] == size
                and not m['labels'] and not m['refs'] and not m['gaps'] and 'size' not in m,
                f'Unexpected data module {name}')
        start = base+offset
        require(0 <= start < start+size <= len(image), f'Invalid global extent {name}')
        content = m['content']
        require(len(content) in (0, size), f'Partial initial value {name}')
        image[start:start+size] = content or bytes(size)
        spans.append(dict(name=name, start=start, offset=offset, size=size,
                          initialized=bool(content), object=provenance))


def holes(spans, size):
    cursor = 0
    for row in sorted(spans, key=lambda item: item['start']):
        require(cursor <= row['start'], f"Overlapping global {row['name']}")
        if cursor < row['start']:
            yield cursor, row['start']
        cursor = row['start']+row['size']
    if cursor < size:
        yield cursor, size


def compare(runtime, resources, game_object, directory=None, kit=None, data_object=None, test=False):
    """Resolve the A5 data region from objects, then check its source coverage."""
    from check_mac_runtime import A5_SIZE, build_init_resource

    raw = game_object.read_bytes()
    require(sha256(raw).hexdigest() == OBJECT, 'Unexpected MPW application object')
    modules = [m for m in read_object(raw) if m['data']]
    check_globals(resources, modules)
    game = bytearray(A5_SIZE-len(runtime.a5_data))
    spans = []
    place(game, A5_SIZE, GLOBALS, modules, 'helpers.o', spans)
    init = resources['CODE', 23][1]
    world = unpack_globals(init)
    have_extra = kit is not None or data_object is not None
    if have_extra:
        extra = application_data(directory, kit, data_object, world)
        check_accesses(resources)
        # MPW emits file-level definitions in reverse declaration order.
        bindings = {name: FIELDS[name][:2] for name in reversed(FIELDS)}
        require(not bindings.keys() & GLOBALS.keys(), 'Duplicate MPW data name')
        place(game, A5_SIZE, bindings, extra, 'application_data.o', spans)

    # Unclaimed bytes remain zero, as in the MPW decompressor's freshly
    # cleared A5 image. A whole-image match does not prove their ownership.
    check_values(spans, game, world)
    gaps = [dict(offset=a-A5_SIZE, size=b-a, nonzero=sum(v != 0 for v in world[a:b]))
            for a, b in holes(spans, len(game))]
    built = build_init_resource(runtime, bytes(game))
    report = dict(game_size=len(game), runtime_size=len(runtime.a5_data),
                  declarations=len(spans), covered=sum(row['size'] for row in spans),
                  initialized=sum(row['size'] for row in spans if row['initialized']),
                  unowned=sum(g['size'] for g in gaps),
                  missing_nonzero=sum(g['nonzero'] for g in gaps), exact=built == init)
    require(report['covered']+report['unowned'] == len(game), 'Incomplete A5 inventory')
    if have_extra:
        require(report['missing_nonzero'] == 0 and report['exact'], 'Incomplete CODE 23 build')
        report.update(code23_bytes=len(built), code23_sha256=sha256(built).hexdigest())
        if test:
            report['rejected_changes'] = self_test(resources, spans, game, world)
        if directory:
            (directory/'CODE-23-complete.bin').write_bytes(built)
    if directory:
        inventory = dict(**report, globals=spans, gaps=gaps)
        (directory/'application-data.json').write_text(json.dumps(inventory, indent=2)+'\n',
                                                       encoding='utf-8')
    return report
