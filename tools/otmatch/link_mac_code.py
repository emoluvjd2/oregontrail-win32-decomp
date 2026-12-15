"""Link the recovered 68000 functions into Macintosh CODE resources.

Use MPW object records, the recovered symbol layout and (optionally) the
Apple libraries for generation. The reference fork is a verification input
only. An incomplete segment yields contiguous fragments, never hole filler.
"""
import argparse
from collections import Counter
from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
import struct

from check_mac_mpw import read_object
from check_mac_mpw_game import (ARITHMETIC, GLOBALS, INTERFACE, OBJECT, OTHER_ENTRIES,
                                QUICKDRAW, SCOPES)
from check_mac_scopes import CD_SHA256, ROOT, inventory, jump_table, mac_resources, require, word


@dataclass(frozen=True)
class Segment:
    name: str
    size: int
    exports: tuple


# Export order is observable in CODE 0. Most exports are in procedure
# order. Main starts with the runtime entry and ends with SDK labels
# that need not be in address order. Integer entries reserve offsets for
# other exports. All addresses include the four-byte segment header.
SEGMENTS = {
    1: Segment('Main', 0x5a84, (
        0x42c6, 'COPYSTRING', 'FrameButton', 'FRAMEDIALOGITEM', 0x0132, 0x014e, 0x0180, 0x01fc,
        'DialogKey', 'ControlSelected', 'DialogItem', 'DialogBounds', 0x04f2, 'SelectRadioButton',
        'ShowWarning', 'BroadcastTrailAction', 'GameRandom', 'FillWagonList', 'EndSession',
        'SetDefaultButton', 'FormatAmount', 'FormatMoney', 'LeaderName', 'OpenDialog',
        'CountFlags', 'APPENDSTRING', 'SAMESTRING', 'REPLACESTRING', 'INSERTSTRING', 0x0d16,
        0x0dc4, 0x0e7e, 'CloseOffscreenPort', 0x0fac, 0x1094, 0x10fc, 'ClearHandle',
        'FILTERDIALOGKEYS', 0x154c, 'UNPACKFIELDS', 'UNPACKRUNS', 'INDEXDELTAS', 'ServiceIdle',
        'QuitApplication', 0x1c8c, 'ReportError', 'ReportFileError', 0x1fd8, 'PktAddFilter',
        'SetSessionValue', 'RemoveHandler', 'SendMessage', 0x2178, 0x241a, 'CustomControl',
        'SetButtonIcon', 0x2b0c, 0x2bde, 'FINISHCOMMAND', 'StopEffect', 'PlayEffect',
        'StartEffect', 'ServiceSound', 0x3234, 'EffectBusy', 'NoTollMoney', 'ContinueAction',
        'ChooseRoute', 'TravelBlocked', 'TimeOutAction', 'ShowTrail', 'TrailAnimation', 0x3f08,
        0x3f9e, 0x4030, 0x4080, 0x441a, 'ULMULT', 'LDIVT', 'LMODT', 'GETHANDLESIZE', 0x485a,
        0x486e, 'PBOPEN', 0x48c0, 'PBWRITE', 0x48e4, 0x48f6, 0x4908, 'FSCLOSE', 0x4934, 0x496a,
        'FLUSHVOL', 0x49cc, 0x4a0a, 0x4a2e, 'RSTFLOCK', 0x4a8c, 0x4ab4, 0x4ac6, 0x4adc, 0x4af2,
        0x4b08, 0x4b1e, 0x4b8a, 0x4bae, 0x4bd2, 0x4c18, 0x4c50, 0x4c64, 0x4ce8, 0x4d9e, 0x4e24,
        0x4e64, 0x4ec2, 0x4f04, 0x50a8, 'HANDTOHAND', 'PTRTOHAND', 'GETINDSTRING', 0x5278, 0x53e2,
        'STRINGTONUM', 'NUMTOSTRING', 'STRIPADDRESS', 0x5718, 0x5748, 0x5742, 0x573c, 0x5736,
        0x5730, 0x5712, 0x570c, 0x5706, 0x5700, 0x5836, 0x586e, 0x59ce, 0x5a12, 0x5a24,
    )),
    2: Segment('About', 0x0c82, (
        0x0004, 0x01f8, 0x09b2, 'EncodeAboutString', 0x0b0c, 0x0b98, 0x0ba0,
    )),
    3: Segment('Init', 0x191e, ('FILTERNAMEFIELD', 0x075e, 'FILTERUNLOCKDIALOG', 0x0b84)),
    4: Segment('Main2', 0x4fc6, (
        0x0142, 'TrailDialog', 0x0418, 0x05c6, 0x06a8, 0x07c8, 'NoticeAction', 'DeathAction',
        'ShowEventPicture', 'EventPicture', 0x0f70, 0x1140, 0x1192, 0x1338, 0x1544, 0x15be,
        0x16ca, 0x17f8, 0x19d0, 0x1c34, 0x1cca, 0x1ce6, 0x1d60, 0x1dae, 0x1dba, 0x1dd6, 0x1e42,
        0x1e70, 'LoadMain2Segment', 'ChoosePace', 'SamePace', 'PaceHelp', 'FinishRafting',
        'ChooseRations', 'SameRations', 'RationsHelp', 'EndCrossing', 'ShowStatus',
        'MonitorStatus', 'DrawThermometer', 'ShowOccupation', 'ShowPartyHealth', 'WagonStatus',
        'ShowSupplies', 'TalkToTraveler', 'BeginTalk', 'TalkOptions', 'TalkToWagon',
        'WriteToWagons', 0x4422, 0x4450, 0x44be, 0x4d0e,
    )),
    5: Segment('Attract', 0x06d8, (0x0004, 0x00e2, 0x0376, 0x052e)),
    6: Segment('Animator', 0x3a40, (
        'InitAnimator', 'ResetSurface', 'StepAnimator', 'CloseAnimator', 'AppendSprite',
        'InsertSprite', 'UnlinkSprite', 'CreateSprite', 'SetFrameRange', 'ReleaseFrames',
        'MONOCHROMEINDEX', 'MakeMask', 'ShiftSprite', 'MoveSprite', 'SetSpriteFrame',
        'ShowSprite', 'HideSprite', 'LoadAnimatorSegment',
    )),
    7: Segment('Main3', 0x247c, (
        'StoreUnavailable', 'SaveJourney', 0x01f2, 'EXCLUDEFILE', 0x09b0, 0x0a46, 0x0bb0, 0x0c4a,
        0x0d1a, 'LoadMain3Segment', 'DisableMenu', 'EnableMenu', 0x0de8, 0x0f94, 0x105a,
        'HANDLEOPENAPPLICATION', 0x111c, 0x12be, 0x1374, 0x1412, 'TrailScene', 'RationsPanel',
        'LandmarkCaption', 'MapPanel', 'UpdateMap', 'RefreshLandmark', 'PacePanel', 'OpenTrail',
        'RaftLanding',
    )),
    8: Segment('Buy', 0x0d48, (
        'BuySupplies', 'NeedFunds', 'NeedOxenOrFood', 'OrderPanel', 'StoreHelp', 'StoreField',
        'DrawPrices', 'DrawStock', 'TooMuch',
    )),
    9: Segment('Config', 0x1214, (
        0x0004, 0x0046, 'LoadConfiguration', 0x01c0, 0x020a, 0x0258, 0x0304, 0x0370, 0x03d6,
        0x0468, 'ResetConfig', 0x095c, 'FindService', 0x1082, 'LoadConfigSegment',
    )),
    10: Segment('Display', 0x46c8, (
        'LoadDisplaySegment', 0x000c, 0x011a, 'EditCommand', 0x032a, 0x05f6, 'FreeImageBuffers',
        'UseItemStyle', 'FindAction', 'QueueAction', 'CloseAction', 'StartTimer', 'StopTimer',
        'CheckTimers', 'TextFits', 'FieldNumber', 'SetDialogKeys', 'ClearDialogKeys',
        'RestoreDialogKeys', 'PressButton', 0x1c8c, 0x1f94, 'ControlItem', 'CONTROLACTION',
        'EditItem', 'PatternItem', 'IconItem', 'DisplayPicture', 'WagonList', 'PictureItem',
        'ChoiceList', 'LabelItem', 'UserItem', 'FindItem', 'SetItemHandler', 'SuspendIndexedItem',
        'ResumeIndexedItem', 'PictureClick', 'SetItemAction', 'SetItemPicture', 'ItemText',
        'SetItemText', 'SelectItemText', 'ApplyItemStyle', 'SetItemFace', 'SetItemSize',
        'SetItemAlignment', 'OpenImages', 'DrawImage', 'DrawImageAt', 'LoadFrames',
        'SetImageDepth', 'DisposeImages', 'KeepImages', 'PurgeImages',
    )),
    11: Segment('Ending', 0x1678, (
        'FinalAction', 'EndingAction', 0x0370, 0x0cf2, 0x1004, 0x1214, 0x147e,
    )),
    12: Segment('Export', 0x0330, (
        'CloseFile', 'InitJournal', 'OpenExport', 'ExportMessages', 'AppendResourceText',
        'AppendJournal', 'WriteExport',
    )),
    13: Segment('Game', 0x028c, ('GameMenu', 'PICTPROC')),
    14: Segment('Hunt', 0x2b2e, (
        'BeginHunt', 0x079e, 0x097a, 0x09b4, 0x0a26, 0x1b78, 0x1f80, 0x27d0, 0x2a8c,
    )),
    15: Segment('Message', 0x301a, (
        'LoadMessageSegment', 'MessageAction', 'JournalPanel', 'ScrollAction', 'ReceiveJournal',
        'ClearJournal', 'FormatMessage', 'SkipMessage', 'NextMsg', 'AppendSupply',
    )),
    16: Segment('Management', 0x194c, (
        0x0174, 0x0a3c, 'DRAWLIST', 0x0bf4, 0x100c, 0x11c2, 0x13d2,
    )),
    17: Segment('Model', 0x46ee, (
        0x0004, 'CopyModel', 'ModelIdle', 'LoadModelSegment', 'InitTravel', 'CloseModel',
        'CheckPartySupplies', 'ReceiveEvent', 'SendPartyEvent', 'ReceiveModel',
        'SendModelCommand', 'ReceiveCommand', 'AcceptSender', 'UpdateWagonWeights',
        'RollTemperature', 'BroadcastPartyEvent',
    )),
    18: Segment('Raft', 0x1d0c, (
        'BeginRafting', 'RaftIntro', 'RaftDialog', 'RaftAction', 'UpdateRaftMarker', 'SteerRaft',
        'SetRaftFrameDelay', 'MoveRock', 'DrawRaftBackground',
    )),
    19: Segment('River', 0x161c, (
        'RiverDialog', 'RiverLosses', 'NoCaulking', 'ShowRiver', 'AnimateRiver',
        'WaitForCrossing', 'CrossingNotice', 'DrawCrossingLosses', 'SendCrossingLosses',
        'FerryCost', 'NoFerry', 'RiverHelp', 'GuideCost',
    )),
    20: Segment('Startup', 0x0e50, (
        'EnterLobby', 'LeaveLobby', 'UpdateLobby', 'ReceiveLobby', 'Welcome', 'SignUp',
        'NameRequired', 'OccupationHelp', 'StartLocalJourney', 'ChooseDeparture',
    )),
    21: Segment('UnPack', 0x0b5e, ('LoadUnPackSegment', 'UnpackImage')),
    22: Segment('SANELIB', 0x0018, (0x0004,)),
    23: Segment('%A5Init', 0x0d20, (0x0004,)),
}

# No jump slot for these same-segment calls. Retain an address for
# relocation without giving the missing callee any code credit.
LOCAL_IMPORTS = {
    'EDITSTRING': (1, 0x0022),
    'MASKROWS': (6, 0x184e),
    'COPYROWS': (6, 0x2aaa),
    'TRANSFERBITS': (6, 0x323e),
    'CLEARBACKGROUND': (6, 0x3760),
    'EditField': (10, 0x0c96),
    'ReflectRows': (10, 0x3b52),
    'ReducePixels': (10, 0x4640),
    'CreateRock': (18, 0x0f08),
}

# A5 world boundaries and instruction encodings used by the 68000 linker.
JUMP_BASE = 0x20
BELOW_A5 = 0x3730
JSR_PC, JSR_A5 = 0x4eba, 0x4ead
PEA_A5, LEA_A5 = 0x486d, 0x41ed
PUSH_WORD, LOAD_SEG = 0x3f3c, 0xa9f0


def digest(data):
    return sha256(data).hexdigest()


def symbols(runtime):
    """Assign the image's function addresses independently of reference bytes."""
    names = {name: (n, start) for name, n, start in SCOPES}
    require(len(set(names.values())) == len(names) == len(SCOPES), 'Duplicate procedure')

    def define(name, n, start):
        require(names.setdefault(name, (n, start)) == (n, start), f'Conflicting symbol {name}')

    for name, (n, start, _) in OTHER_ENTRIES.items():
        define(name, n, start)
    for name, (n, start) in LOCAL_IMPORTS.items():
        define(name, n, start)
    # Known Apple library labels are useful even with only helpers.o.
    for name, (start, _, _) in INTERFACE.items():
        define(name, 1, start)
    for name, (start, _, _) in ARITHMETIC.items():
        define(name, 1, start+8)
    define('STRINGTONUM', 1, 0x5600)
    if runtime:
        for n, labels in ((1, runtime.main_symbols), (22, runtime.sane_symbols),
                          (23, runtime.init_symbols)):
            for name, offset in labels.items():
                define(name, n, offset)
    return names


def make_jump_table(names):
    """Allocate the segments' contiguous slots and emit LoadSeg records."""
    headers = {}
    slots = {}
    table = bytearray()
    for number, segment in SEGMENTS.items():
        headers[number] = struct.pack('>HH', len(table), len(segment.exports))
        for export in segment.exports:
            if isinstance(export, str):
                require(export in names and names[export][0] == number,
                        f'Unknown or misplaced export {export}')
                start = names[export][1]
            else:
                start = export
            target = number, start
            require(4 <= start < segment.size and start % 2 == 0 and target not in slots,
                    f'Invalid export in {segment.name} at {start:#x}')
            # The first word is the code offset. Calls enter at the following
            # instruction, which pushes the segment number before LoadSeg.
            slots[target] = JUMP_BASE + len(table) + 2
            table.extend(struct.pack('>4H', start-4, PUSH_WORD, number, LOAD_SEG))
    for name, (n, start, expected) in OTHER_ENTRIES.items():
        require(slots.get((n, start)) == expected, f'Changed import slot for {name}')
    prefix = struct.pack('>4I', JUMP_BASE+len(table), BELOW_A5, len(table), JUMP_BASE)
    return prefix + table, headers, slots


def data_map(modules):
    """Link data symbols at the recovered A5 addresses. No initializer is synthesized."""
    require([m['name'] for m in modules] == list(GLOBALS), 'Unexpected global definitions')
    storage = dict(GLOBALS, qd=QUICKDRAW)
    limit = -BELOW_A5
    for address, size in sorted(storage.values()):
        require(limit <= address < address+size <= 0, 'Invalid or overlapping A5 storage')
        limit = address+size
    for module in modules:
        name = module['name']
        size = storage[name][1]
        require(module['data'] and module['module_flags'] == 9 and module['data_size'] == size
                and len(module['content']) in (0, size) and not module['gaps']
                and not module['refs'] and not module['labels'] and 'size' not in module,
                f'Unrecognized data records for {name}')
    return storage


def relocate(module, number, start, names, storage, slots, uses):
    """Resolve MPW word references. Only cross-segment calls change addressing mode."""
    name = module['name']
    code = bytearray(module['content'])
    cursor = 0
    totals = Counter()
    for site, flags, symbol, other in sorted(module['refs']):
        require(other is None and 2 <= site <= len(code)-2 and site % 2 == 0 and site >= cursor,
                f'Invalid relocation in {name} at {site:#x}')
        addend = word(code, site)
        if symbol in storage:
            base, size = storage[symbol]
            # MPW may take the address just past a record then read
            # through it using a predecrement operation.
            require(flags == 0x90 and addend <= size, f'Bad A5 reference to {symbol} in {name}')
            value = base + addend
            kind = 'data'
        else:
            require(symbol in names, f'Unresolved symbol {symbol} in {name}')
            require(cursor <= site-2 and addend == 0, f'Bad function reference in {name}')
            target = names[symbol]
            operation = word(code, site-2)
            if flags == 0x90:
                require(operation in (PEA_A5, LEA_A5) and target in slots,
                        f'Invalid callback {symbol} in {name}')
                kind = 'callback'
                value = slots[target]
            else:
                require(flags == 0x10 and operation == JSR_PC, f'Invalid JSR in {name}')
                if target[0] == number:
                    kind = 'local'
                    value = target[1] - (start + site)
                else:
                    require(target in slots, f'Missing jump slot for {symbol}')
                    kind = 'cross'
                    struct.pack_into('>H', code, site-2, JSR_A5)
                    value = slots[target]
            uses[symbol] += 1
        require(-32768 <= value <= 32767, f'Word overflow in {name} at {site:#x}')
        struct.pack_into('>h', code, site, value)
        totals[kind] += 1
        cursor = site + 2
    return bytes(code), totals


def span(start, end):
    return dict(start=start, end=end, size=end-start)


def extent(start, data):
    return dict(**span(start, start+len(data)), sha256=digest(data))


def filename(number):
    return f'CODE-{number:02d}.bin'


def assemble(number, fields, images, fragments):
    """Collect adjacent ranges. Missing bytes must stay visible in the result."""
    segment = SEGMENTS[number]
    ranges = []
    gaps = []
    cursor = 0
    for start, body in sorted(fields.items()):
        require(cursor <= start < start+len(body) <= segment.size,
                f'Overlap or overflow in {segment.name} at {start:#x}')
        if start > cursor:
            gaps.append(span(cursor, start))
        if not ranges or start > cursor:
            ranges.append((start, bytearray()))
        ranges[-1][1].extend(body)
        cursor = start + len(body)
    if cursor < segment.size:
        gaps.append(span(cursor, segment.size))
    runs = []
    for start, body in ranges:
        if gaps:
            path = f'fragments/CODE-{number:02d}-{start:04x}.bin'
            fragments[path] = bytes(body)
        else:
            path = filename(number)
            images[number] = bytes(body)
        runs.append(dict(file=path, **extent(start, body)))
    return dict(number=number, name=segment.name, size=segment.size, complete=not gaps,
                sha256=digest(images[number]) if not gaps else None, gaps=gaps, runs=runs,
                body_bytes=sum(r['size'] for r in runs)-4)


def link_runs(obj, runtime=None):
    """Return complete images, a JSON-compatible map and partial range files."""
    require(obj[4:19] == b'\x03\x00\x00\x0fCVers=3.2.4', 'Expected MPW C 3.2.4')
    modules = read_object(obj)
    code = modules[:len(SCOPES)]
    require(len(code) == len(SCOPES), 'Incomplete MPW object')
    storage = data_map(modules[len(SCOPES):])
    names = symbols(runtime)
    table, headers, slots = make_jump_table(names)
    fields = {n: {0: header} for n, header in headers.items()}
    functions = {n: [] for n in SEGMENTS}
    libraries = {n: [] for n in SEGMENTS}
    uses = Counter()
    relocations = Counter()
    provided = set()
    for module, (name, number, start) in zip(code, SCOPES):
        require(module['name'] == name and module['segment'] == SEGMENTS[number].name
                and not module['data'] and not module['labels'] and not module['gaps']
                and 'size' not in module and start >= 4 and start % 2 == 0,
                f'Unexpected module for {name}')
        body, counts = relocate(module, number, start, names, storage, slots, uses)
        require(len(body) % 2 == 0, f'Odd code length in {name}')
        relocations.update(counts)
        fields[number][start] = body
        functions[number].append(dict(name=name, **extent(start, body),
                                      relocations=dict(counts), verified=False))
        provided.add((number, start))

    if runtime:
        for slot, target in runtime.stubs.items():
            require(slots.get(target) == slot, f'Library slot mismatch at {slot:#x}')
        for number, start, data, labels in (
            (1, 0x42c6, runtime.main_code, runtime.main_symbols),
            (22, 4, runtime.sane_code, runtime.sane_symbols),
            (23, 4, runtime.init_code, runtime.init_symbols),
        ):
            require(start not in fields[number], 'Library and game modules overlap')
            fields[number][start] = data
            libraries[number].append(extent(start, data))
            provided.update((number, offset) for offset in labels.values()
                            if start <= offset < start + len(data))

    images = {0: table}
    fragments = {}
    segments = []
    for number in SEGMENTS:
        row = assemble(number, fields[number], images, fragments)
        row['functions'] = sorted(functions[number], key=lambda f: f['start'])
        row['libraries'] = libraries[number]
        row['game_bytes'] = sum(f['size'] for f in row['functions'])
        row['library_bytes'] = sum(lib['size'] for lib in row['libraries'])
        require(row['game_bytes'] + row['library_bytes'] == row['body_bytes'],
                f'Inconsistent coverage in CODE {number}')
        segments.append(row)

    # Import addresses are known even where implementations are missing.
    # A complete segment can call into one of those missing implementations.
    imports = [dict(name=name, number=names[name][0], start=names[name][1],
                    references=count, slot=slots.get(names[name]))
               for name, count in sorted(uses.items()) if names[name] not in provided]
    reserved = [dict(slot=slot, number=n, start=start)
                for (n, start), slot in slots.items() if (n, start) not in provided]
    report = dict(object_sha256=digest(obj), runtime=runtime is not None,
                  jump_table=dict(file=filename(0), slots=len(slots), reserved=reserved,
                                  size=len(table), sha256=digest(table)),
                  segments=segments, relocations=dict(relocations), missing_bodies=imports,
                  verified=False)
    return images, report, fragments


def link(obj, runtime=None):
    """Link without reading the application. Return only complete resources and the map."""
    images, report, _ = link_runs(obj, runtime)
    return images, report


def verify(images, report, resources, fragments=None):
    """Compare linked ranges and check that each game procedure fills a CD extent."""
    report['verified'] = False
    require(set(n for kind, n in resources if kind == 'CODE') == {0, *SEGMENTS},
            'Unexpected CODE inventory')
    require([s['number'] for s in report['segments']] == list(SEGMENTS),
            'Incomplete link map')
    require(set(images) == {0, *(s['number'] for s in report['segments'] if s['complete'])},
            'Unexpected complete segments')
    require(resources['CODE', 0] == (None, images[0])
            and report['jump_table']['sha256'] == digest(images[0]), 'Changed CODE 0')
    # Check headers and jump targets even where only partial bodies are linked.
    stubs = jump_table(resources)
    rows, _ = inventory(resources)
    entries = {(r['resource'], r['start']): r for r in rows if r['kind'] == 'CODE'}
    for missing in report['missing_bodies']:
        target = missing['number'], missing['start']
        require(target in entries, f'Missing reference evidence for {missing["name"]}')
        if missing['slot'] is not None:
            require(stubs[missing['slot']] == target, f'Incorrect import slot for {missing["name"]}')

    game = set()
    expected_parts = set()
    for segment in report['segments']:
        number = segment['number']
        name, original = resources['CODE', number]
        require(name == segment['name'] and len(original) == segment['size'],
                f'Changed CODE {number} name or length')
        if segment['complete']:
            require(not segment['gaps'] and segment['sha256'] == digest(original)
                    and images[number] == original, f'Changed complete CODE {number}')
        cursor = 0
        gaps = []
        for run in segment['runs']:
            a, b, path = run['start'], run['end'], run['file']
            require(cursor <= a < b <= len(original) and b-a == run['size']
                    and run['sha256'] == digest(original[a:b]), f'Changed CODE {number} at {a:#x}')
            if cursor < a:
                gaps.append(span(cursor, a))
            if not segment['complete']:
                expected_parts.add(path)
                if fragments is not None:
                    require(fragments.get(path) == original[a:b], f'Changed {path}')
            cursor = b
        if cursor < len(original):
            gaps.append(span(cursor, len(original)))
        require(segment['runs'][0]['start'] == 0 and segment['runs'][0]['end'] >= 4
                and gaps == segment['gaps'] and segment['complete'] == (not gaps)
                and segment['body_bytes'] + 4 + sum(g['size'] for g in gaps) == len(original),
                f'Incomplete CODE {number} ranges')
        for func in segment['functions']:
            a, b = func['start'], func['end']
            entry = entries.get((number, a))
            require(entry and entry.get('end') == b and entry['sha256'] == func['sha256']
                    and func['size'] == b-a and any(r['start'] <= a < b <= r['end']
                                                     for r in segment['runs']),
                    f'Wrong procedure extent for {func["name"]}')
            game.add((func['name'], number, a))
        for lib in segment['libraries']:
            a, b = lib['start'], lib['end']
            require(lib == extent(a, original[a:b]), f'Changed CODE {number} library range')
    require(game == set(SCOPES), 'Procedure inventory differs')
    require(fragments is None or set(fragments) == expected_parts, 'Unexpected fragments')
    for segment in report['segments']:
        for func in segment['functions']:
            func['verified'] = True
    report['verified'] = True
    return report


def self_test(obj, runtime, images, report, fragments, resources):
    """Reject altered link inputs, output and reference bytes in memory."""
    rejected = []

    def reject(label, check, *args):
        try:
            check(*args)
        except ValueError:
            rejected.append(label)
            return
        raise ValueError(f'Accepted damaged {label}')

    def damage(data, pos):
        return data[:pos] + bytes([data[pos] ^ 1]) + data[pos+1:]

    # Reject invalid relocation forms before accessing the reference image.
    for label, site, flags, symbol, other in (
        ('undefined callee', 2, 0x10, 'missingSymbol', None),
        ('odd offset', 1, 0x10, 'callee', None),
        ('oversized offset', 4, 0x10, 'callee', None),
        ('difference reference', 2, 0x10, 'callee', 'other'),
        ('relocation type', 2, 0x11, 'callee', None),
        ('missing jump slot', 2, 0x10, 'cross', None),
        ('PC-relative overflow', 2, 0x10, 'far', None),
        ('callback opcode', 2, 0x90, 'callee', None),
    ):
        module = dict(name='test', content=struct.pack('>HH', JSR_PC, 0),
                      refs=[(site, flags, symbol, other)])
        reject(label, relocate, module, 1, 4,
               {'callee': (1, 20), 'cross': (2, 8), 'far': (1, 0xffff)}, {}, {}, Counter())

    def altered(n, pos):
        name, data = resources['CODE', n]
        return {**resources, ('CODE', n): (name, damage(data, pos))}

    reject('jump table', verify, images, dict(report), altered(0, 22), fragments)
    complete = next(s for s in report['segments'] if s['complete'] and s['functions'])
    n = complete['number']
    reject('segment header', verify, images, dict(report), altered(n, 0), fragments)
    reject('segment end', verify, {**images, n: damage(images[n], len(images[n])-1)},
           dict(report), resources, fragments)
    if fragments:
        path = max(fragments, key=lambda p: len(fragments[p]))
        reject('partial code', verify, images, dict(report), resources,
               {**fragments, path: damage(fragments[path], len(fragments[path])-1)})

    # Feed a changed instruction all the way through the linker. Object
    # hashes and fork hashes are deliberately not gates for this exercise.
    module = next(m for m in read_object(obj) if not m['data'] and not m['refs']
                  and obj.count(m['content']) == 1)
    pos = obj.index(module['content'])
    damaged, changed_map, parts = link_runs(damage(obj, pos), runtime)
    reject('changed object instruction', verify, damaged, changed_map, resources, parts)
    return rejected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object', type=Path, required=True, help='Verified MPW C helpers.o')
    parser.add_argument('--runtime-dir', type=Path, help='Runtime323.o and Interface323.o folder')
    parser.add_argument('--output-dir', type=Path, required=True, help='New directory for CODE images')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    obj = args.object.read_bytes()
    require(digest(obj) == OBJECT, 'Wrong MPW object')
    runtime = None
    if args.runtime_dir:
        from check_mac_runtime import load
        runtime = load(args.runtime_dir)
    images, report, fragments = link_runs(obj, runtime)

    fork = args.fork.read_bytes()
    require(digest(fork) == CD_SHA256, 'Wrong Macintosh application resource fork')
    resources = mac_resources(fork)
    verify(images, report, resources, fragments)
    report['reference_sha256'] = CD_SHA256
    if args.self_test:
        report['rejected_changes'] = self_test(obj, runtime, images, report, fragments, resources)
        print(f"{len(report['rejected_changes'])} linker corruption checks passed.")

    root = args.output_dir
    root.mkdir(parents=True)
    for n, data in images.items():
        (root/filename(n)).write_bytes(data)
    if fragments:
        (root/'fragments').mkdir()
        for file, data in fragments.items():
            (root/file).write_bytes(data)
    (root/'link.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    print('Complete CODE resources:', ', '.join(map(str, images)))
    print(f'{sum(map(len, images.values())):,} bytes in complete resources, '
          f'{sum(map(len, fragments.values())):,} bytes in {len(fragments)} partial ranges.')
    print(f"{len(report['missing_bodies'])} called functions need implementations. "
          f"{len(report['jump_table']['reserved'])} jump slots still lack bodies.")
    print(root/'link.json')


if __name__ == '__main__':
    main()
