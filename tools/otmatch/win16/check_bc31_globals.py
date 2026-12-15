"""Verify the second grouped BCC compilation, its OMF inputs and its own debug data."""

import argparse
from collections import Counter
import json
import re
import struct
from pathlib import Path

from check_bc31_link import CD_EXE, check_recovered_debug, compare, compare_raw_tables
from check_bc31_types import GLOBAL_CONSUMERS
from dump_otwin16_debug import BorlandDebug
from link_bc31_imports import bind_increment, data_offsets
from link_bc31_names import (EVENT_BOUNDS, bindings, compiler_globals, consumer_references,
                             file_scope, module_names, owned, storage_counts, translate, validate,
                             verify_object)
from link_dll_omf import Reader
from link_exe import MODULES
from match_win16 import ROOT, check, digest, omf_records
from package_bc31_symbols import NE_SIZE


def check_lines(obj, module, expected, source):
    """Match each compiler PUBDEF and its E1 browser record before any link edits."""
    targets = bindings()
    names = {'_' + n: targets[key] for key, n in owned(module).items()}
    lines = source.splitlines()
    pending = None
    found = {}
    for kind, record in omf_records(obj):
        if kind == 0x90:
            check(pending is None, f'Missing E1 for {pending}')
            fields = Reader(record)
            fields.index()  # group
            fields.index()  # segment
            name = fields.name()
            if name in names:
                check(name not in found, f'Duplicate global {name}')
                pending = name
        elif pending and kind == 0x88 and record.startswith(b'\x00\xe1'):
            fields = Reader(record[2:])
            check(fields.index() > 0 and fields.take(2) == b'\x00\x01',
                  f'Invalid file or type for {pending}')
            found[pending] = (module.upper() + '.CPP', fields.u16())
            line = found[pending][1]
            check(not fields.more() and found[pending] == expected[names[pending]]
                  and 0 < line <= len(lines)
                  and re.search(r'\b' + re.escape(pending[1:]) + r'\b', lines[line-1]),
                  f'Changed definition location for {pending}')
            pending = None
    check(found.keys() == names.keys() and not pending, f'Missing browser record in {module}')
    return found


def check_event_bounds(obj, source, cd):
    """Prove both the source constants and the initialized storage before TLINK."""
    constants = {r['name']: r for r in cd.symbol_lines()
                 if r['module'] == 'RNDEVENT' and r['name'] in ('firstevent', 'lastevent')}
    check(len(constants) == 2, 'Incomplete CD event constants')
    records = list(omf_records(obj))
    offsets = {}
    for kind, record in records:
        if kind == 0x90:
            fields = Reader(record)
            group, segment, name = fields.index(), fields.index(), fields.name()
            if name in ('_firstEventIndex', '_lastEventIndex'):
                check((group, segment) == (1, 2) and name not in offsets,
                      f'Unexpected event storage for {name}')
                offsets[name] = fields.u16()
    check(offsets == {'_firstEventIndex': 0, '_lastEventIndex': 2},
          'Changed RNDEVENT data order')
    blocks = [record[3:] for kind, record in records
              if kind == 0xa0 and record.startswith(b'\x02\x00\x00')]
    check(len(blocks) == 1 and len(blocks[0]) >= 4, 'Missing RNDEVENT data')
    for key, variable in EVENT_BOUNDS.items():
        name = key.rsplit('@', 1)[1]
        row = constants[name]
        value = struct.unpack_from('<H', blocks[0], offsets['_' + variable])[0]
        check(row['flags'] == 5 and row['value'] == value and
              row['source'] == 'RNDEVENT.CPP', f'Invalid event bound {name}')
        declaration = source.splitlines()[row['line'] - 1]
        check(declaration == f'const int {name} = {value}; int {variable} = {name};',
              f'Changed event initializer for {name}')


def check_source(module, before, after):
    # Every data owner also consumes shared state. Preserve the other
    # nine modules verbatim and the line positions in all 33.
    expected = file_scope(module, before)
    check((before != after) == (module.upper() in GLOBAL_CONSUMERS) and expected == after and
          before.count('\n') == after.count('\n'), f'Unexpected source edit in {module}')


def verify(root, cd):
    project = root/'globals'
    main, trial = [json.loads((folder/'build.json').read_text()) for folder in (root, project)]
    check(trial['file_globals'] and digest(cd) == CD_EXE ==
          main['original_sha256'] == trial['original_sha256'], 'Unexpected reference or mode')
    for key in ('sources', 'sdk_headers', 'commands'):
        check(main['modules'][key] == trial['modules'][key], f'Changed {key}')
    names = bindings()
    headers = {h.name for h in (root/'modules').glob('*.h')}
    check(headers == {h.name for h in (project/'modules').glob('*.h')}, 'Changed project headers')
    for header in headers:
        expected = (root/'modules'/header).read_bytes()
        if header.lower() == 'landmark.h':
            expected = consumer_references(expected.decode('latin1')).encode('latin1')
        check((project/'modules'/header).read_bytes() == expected, f'Changed header {header}')
    original = BorlandDebug(cd)
    positions = {row['name']: (row['source'], row['line'])
                 for row in original.symbol_lines() if row['name'] in names.values()}
    counts, objects, definitions, locations = Counter(), {}, {}, {}
    for unit in MODULES:
        module = unit.lower()
        sources = [(p/'modules'/(module+'.cpp')).read_text('latin1') for p in (root, project)]
        check_source(module, *sources)
        path = module + '.obj'
        old, new = [(p/'modules'/path).read_bytes() for p in (root, project)]
        check(digest(old) == main['modules']['objects'][module] and
              digest(new) == trial['modules']['objects'][module] and
              (old != new) == (module.upper() in GLOBAL_CONSUMERS), f'Unexpected object change in {unit}')
        direct = compiler_globals(new, module)
        definitions.update(direct)
        if direct:
            locations.update(check_lines(new, module, positions, sources[1]))
        if module == 'rndevent':
            check_event_bounds(new, sources[1], original)
        before = data_offsets(bind_increment(new))[0] if module == 'animate' else new
        after = (project/'link'/path).read_bytes()
        active = module_names(names, direct, module)
        counts.update(storage_counts(verify_object(before, after, active), active))
        if before != after:
            objects[module] = dict(before=digest(before), after=digest(after))
    check(len(locations) == len(definitions) == 25, 'Incomplete owner coverage')
    roles = validate(counts, names, definitions)
    check(trial['link']['name_bindings'] == dict(names=names, counts=roles, objects=objects,
                                                 compiler_globals=definitions),
          'Unexpected name bindings')
    for name in ('C0WL.OBJ', 'IMPORT.LIB', 'CWL.LIB', 'link.rsp', 'oregon.def', 'oregon.res'):
        check((root/'link'/name).read_bytes() == (project/'link'/name).read_bytes(),
              f'Changed linker input {name}')
    data = (project/'link/OREGON.EXE').read_bytes()
    check(data[:NE_SIZE] == cd[:NE_SIZE] and digest(data) == trial['image']['sha256']
          and main['globals']['image'] == trial['image'], 'Stale or changed image')
    debug = BorlandDebug(data, command_link=True, browser_link=True)
    references = Counter()
    for kind, index, public in debug.members[1:]:
        if kind == 0x60 and debug.names[index] in names.values():
            check(0 < public <= debug.public_count and debug.symbols[public][0] == index,
                  'Missing public for a static data member')
            references[debug.names[index]] += 1
    check(references == Counter({names[k]: n for k, n in roles['static'].items()}),
          'Changed member references')
    report = compare(cd, data, browser=project/'modules')
    check_recovered_debug(report, file_globals=True)
    check(report['same_address_and_bytes'] == 545, 'Changed function in global build')
    check(json.loads(json.dumps(report)) == json.loads((project/'linked.json').read_text()),
          'Stale compiler globals report')
    return positions, original


def self_test(root, positions, original, cd):
    """Check rejection on private copies even with valid OMF checksums."""
    rejected = 0

    def reject(fn, *args):
        nonlocal rejected
        try:
            fn(*args)
        except ValueError:
            rejected += 1
            return
        raise ValueError('Accepted a damaged globals build')

    module = 'usergame'
    before, after = [(p/'modules/usergame.cpp').read_text('latin1')
                     for p in (root, root/'globals')]
    reject(check_source, module, before, before)
    reject(check_source, module, before, after + '\n')
    reject(check_source, module, before, after.replace('Daily::Data::', 'Daily::'))
    reject(check_source, module, before, after.replace('} Data;', '} Copy;'))
    reject(check_source, 'travel', before, after)
    reject(file_scope, module, before.replace('Game::usergame', 'Game::other'))
    test = '/* Game::usergame */ "Game::usergame" CUserGame::usergame // Game::usergame\n'
    check(file_scope(module, test + before) == test + after, 'Changed an unrelated spelling')
    obj = (root/'globals/modules/usergame.obj').read_bytes()
    reject(compiler_globals, obj, 'graves')
    reject(check_lines, obj, module, {**positions, '_usergame': ('USERGAME.CPP', 1)}, after)
    staged = (root/'globals/link/usergame.obj').read_bytes()
    active = module_names(bindings(), compiler_globals(obj, module), module)
    verify_object(obj, staged, active)
    # A different module can read the same public through another class.
    # Its spelling must not reverse the binding for this consumer.
    reject(verify_object, obj, staged, module_names(bindings(), compiler_globals(obj, module),
                                                    'trdmodel'))
    for name, previous, substitution in (
            ('animate', 'static LPWORD _AHINCR', 'static WORD _AHINCR'),
            ('animate', '(unsigned)&Kernel::Data::_AHINCR', '(unsigned)Kernel::Data::_AHINCR'),
            ('graves', 'OTWIN_GROUPED Journey', 'OTWIN_GROUPED Game'),
            ('death', 'Burial::Data::grave', 'Graveyard::Data::grave'),
            ('loadsave', 'SaveGame::Data::usergame', 'Game::Data::usergame'),
            ('oregon', 'Trail::Data::landmark', 'Route::Data::landmark'),
            ('store', '#define OTWIN_PRICE_TABLE Shop', '#define OTWIN_PRICE_TABLE StorePrices'),
            ('store', 'class CSupplyList; class CUserMessage;', 'class CUserMessage;'),
            ('store', 'Shop::Data::landmark', 'Trail::Data::landmark'),
            ('trdmodel', '#define OTWIN_PRICE_TABLE StorePrices', '#define OTWIN_PRICE_TABLE Shop'),
            ('travel', '#define OTWIN16_TRAIL_EVENTS', '#define OTWIN16_ROUTE_EVENTS'),
            ('travel', 'TrailEvents::Data::landmark', 'Route::Data::landmark'),
            ('trvbox', 'Wagon::Data::currentevent', 'Events::Data::currentevent'),
            ('trvdlg', 'RouteEvents::Data::grave', 'Graveyard::Data::grave'),
            ('trvdlg', '#define OTWIN16_ROUTE_EVENTS', '#define OTWIN16_OTHER'),
            ('trvdlg', 'RouteEvents::Data::currentevent', 'Events::Data::currentevent'),
            ('mciwrap', 'Audio::Data::Main::working', 'Main::working'),
            ('mciwrap', 'typedef ::Main Main;', 'typedef ::Window Main;'),
            ('mciwrap', 'Audio::Data::mci_open', 'Wave::Data::mci_open')):
        path = Path('modules') / (name + '.cpp')
        source = (root/path).read_text('latin1')
        generated = (root/'globals'/path).read_text('latin1')
        check(previous in generated, f'Missing reference in {name}')
        reject(check_source, name, source, generated.replace(previous, substitution))

    # A new directive or declaration in the store's header block
    # must survive staging or stop the build.
    store = (root/'modules/store.cpp').read_text('latin1')
    for inserted in ('#pragma option -O', 'int salePrice;'):
        include = '#include "usergame.h"'
        reject(file_scope, 'store', store.replace(include, inserted + '\n' + include, 1))

    # The original SDK, a repeated binding and the wrong KERNEL name
    # cannot stand in for the single typed increment reference.
    imported = (root/'globals/modules/animate.obj').read_bytes()
    reject(bind_increment, (root/'modules/animate.obj').read_bytes())
    reject(bind_increment, bind_increment(imported))
    reject(bind_increment, translate(imported, {'@Kernel@@_AHINCR': '@Kernel@@_AHSTEP'})[0])

    # Damage a compiler definition, source line, and data, one at a time.
    start, count = 0, 0
    for kind, data in omf_records(obj):
        end = start + len(data) + 4
        if kind == 0x90 and b'_usergame' in data:
            offset = start + 3 + data.index(b'_usergame')
        elif count == 1 and kind == 0x88 and data.startswith(b'\x00\xe1'):
            offset = end - 2
        elif count == 2 and kind == 0xa0:
            offset = end - 2
        else:
            start = end
            continue
        changed = bytearray(obj)
        changed[offset] ^= 1
        changed[end-1] = -sum(changed[start:end-1]) & 255
        if count == 0:
            reject(compiler_globals, bytes(changed), module)
        elif count == 1:
            reject(check_lines, bytes(changed), module, positions, after)
        else:
            reject(verify_object, bytes(changed), staged, active)
        count += 1
        start = end
    check(count == 3, 'Missing object mutation')
    # Change a scope's first symbol index in the raw bytes while
    # keeping the resolved comparisons fixed. Exercise the table check.
    report = json.loads((root/'globals/linked.json').read_text())
    image = bytearray((root/'globals/link/oregon.exe').read_bytes())
    debug = BorlandDebug(image, command_link=True, browser_link=True)
    image[debug.spans['scopes'][0]] ^= 1
    report['raw_tables'] = compare_raw_tables(original, debug, cd, image)
    reject(lambda: check_recovered_debug(report, file_globals=True))

    folder = root/'globals/modules'
    events = (folder/'rndevent.obj').read_bytes()
    text = (folder/'rndevent.cpp').read_text('latin1')
    reject(check_event_bounds, events, text.replace('= firstevent;', '= lastevent;'), original)
    reject(check_event_bounds, events, text.replace('= lastevent;', '= firstevent;'), original)
    reject(check_lines, events, 'rndevent', positions, text.replace('firstEventIndex', 'other'))
    start = 0
    for kind, record in omf_records(events):
        end = start + len(record) + 4
        if kind == 0xa0 and record.startswith(b'\x02\x00\x00'):
            for offset in (0, 2):
                changed = bytearray(events)
                changed[start+6+offset] ^= 1
                changed[end-1] = -sum(changed[start:end-1]) & 255
                reject(check_event_bounds, bytes(changed), text, original)
            break
        start = end
    else:
        raise ValueError('Missing event bounds mutation')
    print(f'Rejected {rejected} incorrect sources, assignments, records and link inputs.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path, help='Parent of the globals build')
    parser.add_argument('--original', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN/OREGON.EXE')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    cd = args.original.read_bytes()
    positions, original = verify(args.build, cd)
    print('BCC defined 25 globals on their recorded lines. All 33 link inputs verified.')
    if args.self_test:
        self_test(args.build, positions, original, cd)


if __name__ == '__main__':
    main()
