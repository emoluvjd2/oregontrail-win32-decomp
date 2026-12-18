"""Link the recovered 68000 functions into Macintosh CODE resources.

Use MPW object records, the recovered symbol layout and (optionally) the
Apple libraries for generation. The reference fork is a verification input
only. An incomplete segment yields contiguous fragments, never hole filler.
"""
import argparse
from collections import Counter
from dataclasses import dataclass
from functools import partial
from hashlib import sha256
import json
from pathlib import Path
import struct

import mac_callback_entries
import mac_pixel_tables
import mac_routines
from check_mac_a5 import DATA_OBJECT, FIELDS, PALETTE_SCOPES, application_layout, palette_modules
from check_mac_mpw import read_object
from check_mac_runtime import A5_SIZE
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
        0x42c6, 'COPYSTRING', 'FrameButton', 'FRAMEDIALOGITEM', 'CautionMessage', 'CenterDialog', 'ShowCenteredDialog', 'CenterDialogBounds',
        'DialogKey', 'ControlSelected', 'DialogItem', 'DialogBounds', 'ShowNote', 'SelectRadioButton',
        'ShowWarning', 'BroadcastTrailAction', 'GameRandom', 'FillWagonList', 'EndSession',
        'SetDefaultButton', 'FormatAmount', 'FormatMoney', 'LeaderName', 'OpenDialog',
        'CountFlags', 'APPENDSTRING', 'SAMESTRING', 'REPLACESTRING', 'INSERTSTRING', 'TRIMSPACES',
        'ResolveFile', 'OpenOffscreenPort', 'CloseOffscreenPort', 'StartupAlert', 'OpenStartupDialog', 'AllocateHandle', 'ClearHandle',
        'FILTERDIALOGKEYS', 'ConfigCompletion', 'UNPACKFIELDS', 'UNPACKRUNS', 'EXPANDPALETTEINDICES', 'ServiceIdle',
        'QuitApplication', 'RELEASERESERVE', 'ReportError', 'ReportFileError', 'PACKETRETRACE', 'PktAddFilter',
        'SetSessionValue', 'RemoveHandler', 'SendMessage', 'StopPackets', 'LoadControlImages', 'CustomControl',
        'SetButtonIcon', 'RestDialog', 'InvalidRestDays', 'FINISHCOMMAND', 'StopEffect', 'PlayEffect',
        'StartEffect', 'ServiceSound', 'EndDialogInteraction', 'EffectBusy', 'NoTollMoney', 'ContinueAction',
        'ChooseRoute', 'TravelBlocked', 'TimeOutAction', 'ShowTrail', 'TrailAnimation', 'ScrollTrailGround',
        'ScrollTrailSky', 'AnimateTrailWagon', 'AdvanceLandmark', 0x441a, 'ULMULT', 'LDIVT', 'LMODT', 'GETHANDLESIZE', 0x485a,
        0x486e, 'PBOPEN', 0x48c0, 'PBWRITE', 0x48e4, 0x48f6, 0x4908, 'FSCLOSE', 0x4934, 0x496a,
        'FLUSHVOL', 'CREATE', 'FSDELETE', 0x4a2e, 'RSTFLOCK', 0x4a8c, 0x4ab4, 0x4ac6, 0x4adc, 0x4af2,
        0x4b08, 0x4b1e, 0x4b8a, 0x4bae, 0x4bd2, 0x4c18, 0x4c50, 0x4c64, 0x4ce8, 0x4d9e, 0x4e24,
        0x4e64, 0x4ec2, 0x4f04, 0x50a8, 'HANDTOHAND', 'PTRTOHAND', 'GETINDSTRING', 0x5278, 0x53e2,
        'STRINGTONUM', 'NUMTOSTRING', 'STRIPADDRESS', 0x5718, 0x5748, 0x5742, 0x573c, 0x5736,
        0x5730, 0x5712, 0x570c, 0x5706, 0x5700, 0x5836, 0x586e, 0x59ce, 0x5a12, 0x5a24,
    )),
    2: Segment('About', 0x0c82, (
        0x0004, 0x01f8, 0x09b2, 'EncodeAboutString', 0x0b0c, 0x0b98, 0x0ba0,
    )),
    3: Segment('Init', 0x191e, ('FILTERNAMEFIELD', 'UnlockDialog', 'FILTERUNLOCKDIALOG', 'InitializeApplication')),
    4: Segment('Main2', 0x4fc6, (
        'SaveGameColors', 'TrailDialog', 'PageIndex', 'DrawPageNumber',
        'DrawPageText', 'DrawPageTitle', 'NoticeAction', 'DeathAction',
        'ShowEventPicture', 'EventPicture', 'DrawEventPicture', 'ExitGame',
        'ExportTrailLog', 'RestoreJourney', 'RequestQuit', 'SaveBeforeExit',
        'SaveBeforeQuit', 'SaveAfterTravel', 'ChooseRestoredWagon', 'InsertScore',
        'SaveScores', 'ReadScores', 'GetScore', 'ScoreCount',
        'OpenScoreFile', 'DeleteScore', 'RemoveScore', 'QualifyingRank',
        'LoadMain2Segment', 'ChoosePace', 'SamePace', 'PaceHelp',
        'FinishRafting', 'ChooseRations', 'SameRations', 'RationsHelp',
        'EndCrossing', 'ShowStatus', 'MonitorStatus', 'DrawThermometer',
        'ShowOccupation', 'ShowPartyHealth', 'WagonStatus', 'ShowSupplies',
        'TalkToTraveler', 'BeginTalk', 'TalkOptions', 'TalkToWagon',
        'WriteToWagons', 'BeginTrade', 'TradeRefused', 'TradeAction',
        'RequestTrade',
    )),
    5: Segment('Attract', 0x06d8, (0x0004, 0x00e2, 0x0376, 0x052e)),
    6: Segment('Animator', 0x3a40, (
        'InitAnimator', 'ResetSurface', 'StepAnimator', 'CloseAnimator', 'AppendSprite',
        'InsertSprite', 'UnlinkSprite', 'CreateSprite', 'SetFrameRange', 'ReleaseFrames',
        'MONOCHROMEINDEX', 'MakeMask', 'ShiftSprite', 'MoveSprite', 'SetSpriteFrame',
        'ShowSprite', 'HideSprite', 'LoadAnimatorSegment',
    )),
    7: Segment('Main3', 0x247c, (
        'StoreUnavailable', 'SaveJourney', 'LoadJourney', 'EXCLUDEFILE', 'HuntResults', 'DrawHuntResults', 'HuntBadWeather', 'HuntNearTown',
        'HuntNoBullets', 'LoadMain3Segment', 'DisableMenu', 'EnableMenu', 'ProcessMenu', 'InstallAppleEvents', 'ProcessAppleEvents',
        'HANDLEOPENAPPLICATION', 'HANDLEOPENDOCUMENTS', 'HANDLEPRINTDOCUMENTS', 'HANDLEQUITAPPLICATION', 'ClearAppleAction', 'TrailScene', 'RationsPanel',
        'LandmarkCaption', 'MapPanel', 'UpdateMap', 'RefreshLandmark', 'PacePanel', 'OpenTrail',
        'RaftLanding',
    )),
    8: Segment('Buy', 0x0d48, (
        'BuySupplies', 'NeedFunds', 'NeedOxenOrFood', 'OrderPanel', 'StoreHelp', 'StoreField',
        'DrawPrices', 'DrawStock', 'TooMuch',
    )),
    9: Segment('Config', 0x1214, (
        'UnlockScores', 'LoadScores', 'LoadConfiguration', 'SetConfigMode',
        'LockScores', 'RefreshScores', 'RefreshConfiguration', 'CloseConfig',
        'WriteScores', 'WriteConfiguration', 'ResetConfig', 'ProcessConfigRequest',
        'FindService', 'ConfigFailure', 'LoadConfigSegment',
    )),
    10: Segment('Display', 0x46c8, (
        'LoadDisplaySegment', 'PrepareDisplay', 'InitializeDisplay', 'EditCommand', 'DisplayEvent', 'HideDisplay', 'FreeImageBuffers',
        'UseItemStyle', 'FindAction', 'QueueAction', 'CloseAction', 'StartTimer', 'StopTimer',
        'CheckTimers', 'TextFits', 'FieldNumber', 'SetDialogKeys', 'ClearDialogKeys',
        'RestoreDialogKeys', 'PressButton', 'WindowItem', 'PanelItem', 'ControlItem', 'CONTROLACTION',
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
        'BeginHunt', 'HuntIntro', 'CloseHunt', 'HuntDialog', 'HuntPanel', 'DrawHuntScene', 'MoveAnimal', 'MoveHuntMarker', 'UpdateHuntScenery',
    )),
    15: Segment('Message', 0x301a, (
        'LoadMessageSegment', 'MessageAction', 'JournalPanel', 'ScrollAction', 'ReceiveJournal',
        'ClearJournal', 'FormatMessage', 'SkipMessage', 'NextMsg', 'AppendSupply',
    )),
    16: Segment('Management', 0x194c, (
        'FILTERCHANGEPASSWORD', 'LEGENDCELL', 'DRAWLIST', 'FILTERLEGENDLIST',
        'ManagementMenu', 'FILTERPASSWORD', 'FILTERTIMEOPTIONS',
    )),
    17: Segment('Model', 0x46ee, (
        'MODELRETRACE', 'CopyModel', 'ModelIdle', 'LoadModelSegment', 'InitTravel', 'CloseModel',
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
    'ReducePixels': (10, 0x4640),
    'CreateRock': (18, 0x0f08),
}

# A5 world boundaries and instruction encodings used by the 68000 linker.
JUMP_BASE = 0x20
JSR_PC, JSR_A5 = 0x4eba, 0x4ead
PEA_A5, LEA_A5 = 0x486d, 0x41ed
LEA_PC = 0x41fa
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


def make_jump_table(names, world_size=A5_SIZE):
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
    # MPW Link reserves whole longwords below A5. The initializer
    # stores the actual size, which need only be word aligned.
    below = (world_size + 3) & ~3
    prefix = struct.pack('>4I', JUMP_BASE+len(table), below, len(table), JUMP_BASE)
    return prefix + table, headers, slots


def data_map(modules):
    """Link data symbols at the recovered A5 addresses. No initializer is synthesized."""
    require([m['name'] for m in modules] == list(GLOBALS), 'Unexpected global definitions')
    storage = dict(GLOBALS, qd=QUICKDRAW)
    limit = -A5_SIZE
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


def relocate(module, number, start, names, storage, slots, uses, *, indexed_bases=False,
             pixel_layout=mac_pixel_tables.LAYOUT):
    """Resolve MPW word references. Only cross-segment calls change addressing mode."""
    name = module['name']
    code = bytearray(module['content'])
    cursor = 0
    totals = Counter()
    for site, flags, symbol, other in sorted(module['refs']):
        require(other is None and 2 <= site <= len(code)-2 and site % 2 == 0 and site >= cursor,
                f'Invalid relocation in {name} at {site:#x}')
        addend = word(code, site)
        if symbol in pixel_layout:
            # MPW Asm supplies the addend for each named field. The
            # displacement is relative to its own word on the 68000.
            n, address, size, sites = pixel_layout[symbol]
            operation = word(code, site-2)
            require(mac_routines.TABLES.get(name) == symbol and n == number
                    and flags == 0x10 and cursor <= site-2 and addend < size
                    and any(pc == start+site-2 and offset == addend
                            and operation == LEA_PC | (reg << 9) for pc, reg, offset in sites),
                    f'Invalid local table reference to {symbol} in {name}')
            value = address + addend - (start + site)
            kind = 'table'
        elif symbol in storage:
            base, size = storage[symbol]
            # For an indexed expression such as party.names[i-1], MPW
            # can put the negative bias into LEA before adding i*16.
            # The bias is signed and the resulting address is a base,
            # not a direct load from before the object's storage.
            if indexed_bases and addend >= 0x8000:
                addend -= 0x10000
                require(-size <= addend and word(code, site-2) & 0xf1ff == LEA_A5,
                        f'Bad indexed base for {symbol} in {name}')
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
                # SetGrowZone requires a direct load into A1. All
                # other callbacks use a stack argument or a load into A0.
                grow_zone = (name, site, symbol) == ('MECCStartUp', 0x152, 'RELEASERESERVE')
                allowed = (0x43ed,) if grow_zone else (PEA_A5, LEA_A5)
                require(operation in allowed and target in slots,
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


def linked_scopes(report):
    # Only a verified second object may supply the local pixel converter.
    value = report.get('data_object_sha256')
    require(value in (None, DATA_OBJECT), 'Unexpected palette object identity')
    scopes = SCOPES + PALETTE_SCOPES if value else SCOPES
    entries = report.get('callback_object_sha256')
    require(entries in (None, mac_callback_entries.OBJECT), 'Unexpected callback object identity')
    if entries:
        scopes += mac_callback_entries.SCOPES
    routines = report.get('routine_objects')
    if routines is not None:
        require(routines == mac_routines.OBJECTS and report.get('table_object_sha256') == mac_pixel_tables.OBJECT,
                'Unexpected string or graphics object identities')
        scopes += mac_routines.SCOPES
    return scopes


def library_sections(runtime):
    if runtime:
        yield 1, 0x42c6, runtime.main_code, runtime.main_symbols
        yield 22, 4, runtime.sane_code, runtime.sane_symbols
        yield 23, 4, runtime.init_code, runtime.init_symbols


def link_runs(obj, runtime=None, data_obj=None, table_obj=None, callback_obj=None, routines=None):
    """Return complete images, a JSON-compatible map and partial range files."""
    require(obj[4:19] == b'\x03\x00\x00\x0fCVers=3.2.4', 'Expected MPW C 3.2.4')
    modules = read_object(obj)
    code = modules[:len(SCOPES)]
    require(len(code) == len(SCOPES), 'Incomplete MPW object')
    storage = data_map(modules[len(SCOPES):])
    scopes = SCOPES
    if data_obj is not None:
        routine, palette = palette_modules(data_obj)
        require(palette['name'] not in storage, 'Duplicate palette data')
        if runtime:
            # All application and runtime modules are present. Derive the
            # displacements used in code from the same packing as CODE 23.
            records = modules[len(SCOPES):] + [palette]
            storage = application_layout(records, len(runtime.a5_data))
            storage['qd'] = QUICKDRAW
        else:
            storage[palette['name']] = FIELDS[palette['name']][:2]
        code.append(routine)
        scopes += PALETTE_SCOPES
    if callback_obj is not None:
        code.extend(mac_callback_entries.modules(callback_obj))
        scopes += mac_callback_entries.SCOPES
    if routines is not None:
        require(table_obj is not None, 'Graphics routines require pixel_tables.o')
        code.extend(mac_routines.modules(routines))
        scopes += mac_routines.SCOPES
    names = symbols(runtime)
    world_size = -min(address for address, _ in storage.values())
    require(world_size == A5_SIZE, 'Wrong extent below A5')
    table, headers, slots = make_jump_table(names, world_size)
    fields = {n: {0: header} for n, header in headers.items()}
    functions = {n: [] for n in SEGMENTS}
    libraries = {n: [] for n in SEGMENTS}
    uses = Counter()
    relocations = Counter()
    provided = set()
    for module, (name, number, start) in zip(code, scopes):
        require(module['name'] == name and module['segment'] == SEGMENTS[number].name
                and not module['data'] and not module['labels'] and not module['gaps']
                and 'size' not in module and start >= 4 and start % 2 == 0,
                f'Unexpected module for {name}')
        body, counts = relocate(module, number, start, names, storage, slots, uses)
        require(len(body) % 2 == 0, f'Odd code length in {name}')
        relocations.update(counts)
        require(start not in fields[number], f'Duplicate procedure at {number}:{start:#x}')
        fields[number][start] = body
        functions[number].append(dict(name=name, **extent(start, body),
                                      relocations=dict(counts), verified=False))
        provided.add((number, start))

    if runtime:
        for slot, target in runtime.stubs.items():
            require(slots.get(target) == slot, f'Library slot mismatch at {slot:#x}')
        for number, start, data, labels in library_sections(runtime):
            require(start not in fields[number], 'Library and game modules overlap')
            fields[number][start] = data
            libraries[number].append(extent(start, data))
            provided.update((number, offset) for offset in labels.values()
                            if start <= offset < start + len(data))

    tables = {n: [] for n in SEGMENTS}
    if table_obj is not None:
        for name, number, start, data in mac_pixel_tables.tables(table_obj):
            require(start not in fields[number], f'Duplicate table at {number}:{start:#x}')
            fields[number][start] = data
            tables[number].append(dict(name=name, **extent(start, data)))

    images = {0: table}
    fragments = {}
    segments = []
    for number in SEGMENTS:
        row = assemble(number, fields[number], images, fragments)
        row['functions'] = sorted(functions[number], key=lambda f: f['start'])
        row['libraries'] = libraries[number]
        row['tables'] = sorted(tables[number], key=lambda t: t['start'])
        row['table_bytes'] = sum(t['size'] for t in row['tables'])
        row['game_bytes'] = sum(f['size'] for f in row['functions'])
        row['library_bytes'] = sum(lib['size'] for lib in row['libraries'])
        require(row['game_bytes'] + row['library_bytes'] + row['table_bytes'] == row['body_bytes'],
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
    if data_obj is not None:
        report['data_object_sha256'] = digest(data_obj)
    if table_obj is not None:
        report['table_object_sha256'] = digest(table_obj)
    if callback_obj is not None:
        report['callback_object_sha256'] = digest(callback_obj)
    if routines is not None:
        report['routine_objects'] = {name: digest(data) for name, data in routines.items()}
    return images, report, fragments


def link(obj, runtime=None):
    """Link without reading the application. Return only complete resources and the map."""
    images, report, _ = link_runs(obj, runtime)
    return images, report


def verify_inputs(report, obj, runtime, data_obj, table_obj, stubs, callback_obj, routines):
    """Recount unresolved references from the pinned objects and the CD slots."""
    require(report['object_sha256'] == digest(obj) == OBJECT, 'Wrong helpers object')
    require(report['runtime'] == (runtime is not None), 'Wrong library status')
    for key, raw, pin in (('data_object_sha256', data_obj, DATA_OBJECT),
                          ('table_object_sha256', table_obj, mac_pixel_tables.OBJECT),
                          ('callback_object_sha256', callback_obj, mac_callback_entries.OBJECT)):
        require(report.get(key) == (digest(raw) if raw is not None else None)
                and report.get(key) in (None, pin), f'Wrong object identity for {key}')
    code = read_object(obj)[:len(SCOPES)]
    if data_obj is not None:
        code.append(palette_modules(data_obj)[0])
    if callback_obj is not None:
        code.extend(mac_callback_entries.modules(callback_obj))
    require(report.get('routine_objects') == (None if routines is None else mac_routines.OBJECTS),
            'Wrong string or graphics inputs')
    if routines is not None:
        code.extend(mac_routines.modules(routines))
    provided = {(n, pc) for _, n, pc in linked_scopes(report)}
    libraries = {n: [] for n in SEGMENTS}
    for n, start, body, labels in library_sections(runtime):
        libraries[n].append(extent(start, body))
        provided.update((n, pc) for pc in labels.values() if start <= pc < start + len(body))
    slots = {target: slot for slot, target in stubs.items() if target not in provided}
    reserved = [dict(slot=slot, number=n, start=pc) for (n, pc), slot in slots.items()]
    table = report['jump_table']
    require(table['reserved'] == reserved and table['slots'] == len(stubs)
            and table['size'] == 16 + 8 * len(stubs), 'Wrong jump slot inventory')
    names = symbols(runtime)
    counts = Counter(name for m in code for _, _, name, _ in m['refs']
                     if name in names and names[name] not in provided)
    missing = [dict(name=name, number=names[name][0], start=names[name][1],
                    references=count, slot=slots.get(names[name]))
               for name, count in sorted(counts.items())]
    require(report['missing_bodies'] == missing, 'Wrong unresolved references')
    return libraries


def verify_partition(segment):
    """Every byte belongs to one header, function, library, table or gap."""
    number = segment['number']
    parts = [span(0, 4), *segment['gaps']]
    for group, total in (('functions', 'game_bytes'), ('tables', 'table_bytes'),
                         ('libraries', 'library_bytes')):
        parts.extend(segment[group])
        require(sum(r['size'] for r in segment[group]) == segment[total],
                f'Wrong {total} in CODE {number}')
    cursor = 0
    for part in sorted(parts, key=lambda r: r['start']):
        require(part['start'] == cursor < part['end'] == cursor + part['size'],
                f'Gap or overlap in CODE {number} at {cursor:#x}')
        cursor = part['end']
    require(cursor == segment['size'], f'Incomplete ownership in CODE {number}')


def verify(images, report, resources, fragments=None, *, obj, runtime=None,
           data_obj=None, table_obj=None, callback_obj=None, routines=None):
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
    libraries = verify_inputs(report, obj, runtime, data_obj, table_obj, stubs, callback_obj, routines)
    for segment in report['segments']:
        verify_partition(segment)
        require(segment['libraries'] == libraries[segment['number']], 'Wrong library ownership')
    rows, _ = inventory(resources)
    entries = {(r['resource'], r['start']): r for r in rows if r['kind'] == 'CODE'}
    for missing in report['missing_bodies']:
        target = missing['number'], missing['start']
        require(target in entries, f'Missing reference evidence for {missing["name"]}')
        if missing['slot'] is not None:
            require(stubs[missing['slot']] == target, f'Incorrect import slot for {missing["name"]}')

    game = set()
    expected_parts = set()
    table_id = report.get('table_object_sha256')
    if table_id:
        mac_pixel_tables.check_references(resources)
    layout = mac_pixel_tables.LAYOUT if table_id else {}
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
        expected_tables = []
        for label, (n, start, size, _) in layout.items():
            if n != number:
                continue
            end = start + size
            require(any(r['start'] <= start < end <= r['end'] for r in segment['runs']),
                    f'Missing linked data for {label}')
            expected_tables.append(dict(name=label, **extent(start, original[start:end])))
        require(segment['tables'] == expected_tables, f'Incorrect tables for CODE {number}')
        for func in segment['functions']:
            a, b = func['start'], func['end']
            entry = entries.get((number, a))
            require(entry and entry.get('end'), f'Missing CD procedure at {number}:{a:#x}')
            if func['name'] == 'CLEARBACKGROUND':
                # Both local fills return to this frame. The CD scanner
                # splits them at the direct calls. Own all three complete
                # intervals as one module, including its alternate entry.
                require((number, a, entry['end']) == (6, 0x3760, 0x38e2)
                        and entry.get('alternate_entries') == [0x3764],
                        'Wrong background entry points')
                for pc, caller, limit in ((0x38e2, 0x38d2, 0x397e), (0x397e, 0x38cc, 0x3a38)):
                    entry = entries.get((number, pc))
                    require(entry and entry.get('end') == limit and entry['stub'] is None
                            and entry['direct_calls'] == [caller], 'Wrong background fill boundary')
            end = entry['end']
            if 'pixel_table' in entry:
                # The CD inventory groups each routine with its trailing
                # table. The linker owns them separately and exactly once.
                label = entry['pixel_table']
                require(label == mac_routines.TABLES.get(func['name'])
                        and any(t['name'] == label and t['start'] == b and t['end'] == end
                                for t in expected_tables), f'Wrong table after {func["name"]}')
                end = entry['code_end']
            require(end == b and func['sha256'] == digest(original[a:b])
                    and func['size'] == b-a and any(r['start'] <= a < b <= r['end']
                                                   for r in segment['runs']),
                    f'Wrong procedure extent for {func["name"]}')
            game.add((func['name'], number, a))
        for lib in segment['libraries']:
            a, b = lib['start'], lib['end']
            require(lib == extent(a, original[a:b]), f'Changed CODE {number} library range')
    expected = linked_scopes(report)
    require(game == set(expected)
            and sum(len(s['functions']) for s in report['segments']) == len(expected),
            'Procedure inventory differs')
    require(not any((entry['name'], entry['number'], entry['start']) in game
                    for entry in report['missing_bodies']), 'Resolved import marked as missing')
    require(set(fragments or {}) == expected_parts, 'Unexpected fragments')
    for segment in report['segments']:
        for func in segment['functions']:
            func['verified'] = True
    report['verified'] = True
    return report


def self_test(obj, runtime, images, report, fragments, resources,
              data_obj=None, table_obj=None, callback_obj=None, routines=None):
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

    # Independently linked MPW trials span both sides of the rounding
    # boundary. The actual game size alone cannot distinguish the rule.
    for size, expected in ((0x372c, 0x372c), (0x372e, 0x3730),
                           (0x3730, 0x3730), (0x3732, 0x3734)):
        table, _, _ = make_jump_table(symbols(runtime), size)
        require(struct.unpack_from('>I', table, 4)[0] == expected, 'Wrong CODE 0 reservation')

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

    # A valid A0 load is wrong for the grow-zone hook. Conversely an A1
    # load at an ordinary callback must fail even with a valid jump slot.
    for label, caller, opcode in (
        ('grow-zone register', 'MECCStartUp', LEA_A5),
        ('unexpected A1 callback', 'other', 0x43ed),
    ):
        module = dict(name=caller, content=bytes(0x150) + struct.pack('>HH', opcode, 0),
                      refs=[(0x152, 0x90, 'RELEASERESERVE', None)])
        reject(label, relocate, module, 3, 0x1094,
               {'RELEASERESERVE': (1, 0x1c8c)}, {}, {(1, 0x1c8c): 0x182}, Counter())

    def altered(n, pos):
        name, data = resources['CODE', n]
        return {**resources, ('CODE', n): (name, damage(data, pos))}

    check = partial(verify, obj=obj, runtime=runtime, data_obj=data_obj,
                    table_obj=table_obj, callback_obj=callback_obj, routines=routines)
    reject('helpers identity', check, images, dict(report, object_sha256=None), resources, fragments)
    reject('runtime status', check, images, dict(report, runtime=not report['runtime']),
           resources, fragments)
    missing = report['missing_bodies']
    if missing:
        reject('missing import', check, images, dict(report, missing_bodies=missing[1:]),
               resources, fragments)
        changed = [dict(missing[0], references=missing[0]['references']+1), *missing[1:]]
        reject('import count', check, images, dict(report, missing_bodies=changed),
               resources, fragments)
    jump = report['jump_table']
    if jump['reserved']:
        changed = dict(jump, reserved=jump['reserved'][1:])
        reject('reserved slot', check, images, dict(report, jump_table=changed), resources, fragments)
    first, *other = report['segments']
    for key in ('game_bytes', 'library_bytes', 'table_bytes'):
        changed = dict(first, **{key: first[key]+1})
        reject(key, check, images, dict(report, segments=[changed, *other]), resources, fragments)
    changed = dict(first, gaps=[span(0, 4), *first['gaps']])
    reject('overlapping owners', check, images, dict(report, segments=[changed, *other]),
           resources, fragments)

    reject('jump table', check, images, dict(report), altered(0, 22), fragments)
    complete = next(s for s in report['segments'] if s['complete'] and s['functions'])
    n = complete['number']
    reject('segment header', check, images, dict(report), altered(n, 0), fragments)
    reject('segment end', check, {**images, n: damage(images[n], len(images[n])-1)},
           dict(report), resources, fragments)
    if fragments:
        path = max(fragments, key=lambda p: len(fragments[p]))
        reject('partial code', check, images, dict(report), resources,
               {**fragments, path: damage(fragments[path], len(fragments[path])-1)})

    # Feed a changed instruction all the way through the linker. Object
    # hashes and fork hashes are deliberately not gates for this exercise.
    module = next(m for m in read_object(obj) if not m['data'] and not m['refs']
                  and obj.count(m['content']) == 1)
    pos = obj.index(module['content'])
    if data_obj is not None:
        reject('missing palette unit', check, images, dict(report, data_object_sha256=None),
               resources, fragments)
        reject('wrong palette unit', link_runs, obj, runtime, damage(data_obj, 32))
        reject('second palette fetch', check, images, dict(report), altered(10, 0x4685), fragments)
    if table_obj is not None:
        reject('missing table identity', check, images, dict(report, table_object_sha256=None),
               resources, fragments)
        reject('wrong pixel object', link_runs, obj, runtime, data_obj, damage(table_obj, 32))
        for label, (n, start, size, sites) in mac_pixel_tables.LAYOUT.items():
            reject(label, check, images, dict(report), altered(n, start+size-1), fragments)
            for pc, _, _ in sites:
                reject(f'{label} at {pc:#x}', mac_pixel_tables.check_references, altered(n, pc+3))
    if callback_obj is not None:
        reject('missing callback identity', check, images, dict(report, callback_object_sha256=None),
               resources, fragments)
        reject('changed callback object', link_runs, obj, runtime, data_obj, table_obj,
               damage(callback_obj, 32))
        for name, number, start in mac_callback_entries.SCOPES:
            reject(name, check, images, dict(report), altered(number, start), fragments)
    if routines is not None:
        reject('missing routine identities', check, images, dict(report, routine_objects=None),
               resources, fragments)
        reject('missing pixel tables', link_runs, obj, runtime, data_obj, None, callback_obj, routines)
        for filename, data in routines.items():
            reject(filename, mac_routines.modules, {**routines, filename: damage(data, 32)})
        for name, number, start in mac_routines.SCOPES:
            reject(name, check, images, dict(report), altered(number, start), fragments)
        for module, (name, n, start) in zip(mac_routines.modules(routines), mac_routines.SCOPES):
            for site, _, label, _ in module['refs']:
                for operand in (site-2, site+1):
                    bad = dict(module, content=damage(module['content'], operand))
                    reject(f'{label} at {start+operand:#x}', relocate, bad, n, start, {}, {}, {}, Counter())
    damaged, changed_map, parts = link_runs(damage(obj, pos), runtime, data_obj, table_obj,
                                            callback_obj, routines)
    # Keep the original provenance so the byte comparison itself is exercised.
    changed_map['object_sha256'] = report['object_sha256']
    reject('changed object instruction', check, damaged, changed_map, resources, parts)
    return rejected


def build_code(game_object, root, fork_path, runtime_dir=None, data_object=None,
               table_object=None, tests=False, callback_object=None, routines_dir=None):
    """Write the linked ranges and return the verified map for packaging."""
    obj = game_object.read_bytes()
    require(digest(obj) == OBJECT, 'Wrong MPW object')
    runtime = None
    if runtime_dir:
        from check_mac_runtime import load
        runtime = load(runtime_dir)
    data_obj = data_object.read_bytes() if data_object else None
    table_obj = table_object.read_bytes() if table_object else None
    callback_obj = callback_object.read_bytes() if callback_object else None
    routines = ({name: (routines_dir/name).read_bytes() for name in mac_routines.OBJECTS}
                if routines_dir else None)
    images, report, fragments = link_runs(obj, runtime, data_obj, table_obj, callback_obj, routines)

    fork = fork_path.read_bytes()
    require(digest(fork) == CD_SHA256, 'Wrong Macintosh application resource fork')
    resources = mac_resources(fork)
    verify(images, report, resources, fragments, obj=obj, runtime=runtime,
           data_obj=data_obj, table_obj=table_obj, callback_obj=callback_obj, routines=routines)
    report['reference_sha256'] = CD_SHA256
    if tests:
        report['rejected_changes'] = self_test(obj, runtime, images, report, fragments, resources,
                                               data_obj, table_obj, callback_obj, routines)
        print(f"{len(report['rejected_changes'])} linker corruption checks passed.")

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
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--object', type=Path, required=True, help='Verified MPW C helpers.o')
    parser.add_argument('--data-object', type=Path, help='MPW application_data.o with ReducePixels')
    parser.add_argument('--callbacks-object', type=Path, help='MPW Asm system entries')
    parser.add_argument('--routines-dir', type=Path, help='MPW Asm string and graphics objects')
    parser.add_argument('--table-object', type=Path, help='MPW pixel_tables.o data modules')
    parser.add_argument('--runtime-dir', type=Path, help='Runtime323.o and Interface323.o folder')
    parser.add_argument('--output-dir', type=Path, required=True, help='New directory for CODE images')
    parser.add_argument('--fork', type=Path,
                        default=ROOT/'Sample/Oregon Trail CD/Oregon Trail CD.exe:AFP_Resource')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    build_code(args.object, args.output_dir, args.fork, args.runtime_dir,
               args.data_object, args.table_object, args.self_test, args.callbacks_object, args.routines_dir)


if __name__ == '__main__':
    main()
