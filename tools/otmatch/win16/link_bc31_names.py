"""Bind Win16 C++ publics to their C names before TLINK.

The game has nine free functions and 25 static data members whose clients
use C++ linkage. The CD uses the C spelling for these same symbols. Apply
the ABI change to a private link directory. Never read the CD or the EXE,
and never rewrite the objects emitted by BCC.
"""

from collections import Counter
import re
import struct

from link_dll_omf import Reader
from match_win16 import EVENT_PUBLICS, MEMBER_NAMES, MEMBER_PUBLICS, check, digest, omf_records


EXTDEF, PUBDEF, COMENT = 0x8c, 0x90, 0x88
MEMBERS = b'\x00\xe2'
STATIC, TYPEDEF = 0x60, 0x71
END_CLASS = b'\xc0\x01\x00\x00\x00'
KINDS = ('public', 'external', 'static')


# These classes only collect data shared between compilation units.
STORAGE = {
    'usergame': ('Game', 'StorePrices'),
    'landmark': ('Route',),
    'usermsg': ('Messages',),
    'rndevent': ('Events', 'EventRange'),
    'log': ('Journal',),
    'rivmodel': ('RiverModel',),
    'graves': ('Graveyard',),
    'oregon': ('DisplayMode', 'Playback', 'MidiDevice', 'PlaybackStatus'),
}


# Borland records a compile-time constant and a public storage word
# for each end of the event range. Keep two distinct C++ identifiers
# in RNDEVENT. Only the linker needs the historical public spelling.
EVENT_BOUNDS = {'@EventRange@firstevent': 'firstEventIndex',
                '@EventRange@lastevent': 'lastEventIndex'}


# The grouped link only needs a declaration for each variable read by
# another module. Group related declarations that can appear together
# without moving ordinary types or changing their first use. The same
# group always contains the same fields in the same order.
DATA_GROUPS = {
    'Journey': ('Game', 'Route'),
    'RouteEvents': ('Events', 'Game', 'Route', 'Graveyard'),
    'Party': ('Messages', 'Game'),
    'Burial': ('Graveyard', 'Game'),
    'SaveGame': ('Game', 'Route', 'Journal'),
    'Audio': ('MidiDevice', 'Playback', 'PlaybackStatus'),
    'Raft': ('Game', 'PlaybackStatus'),
    'TrailEvents': ('Events', 'Route', 'Messages', 'Game'),
    'Trail': ('Messages', 'Game', 'Route'),
    'Shop': ('StorePrices', 'Messages', 'Game', 'Route'),
    'TravelUI': ('RiverModel', 'MidiDevice', 'PlaybackStatus', 'DisplayMode'),
    'Wagon': ('Game', 'Route', 'Events', 'DisplayMode'),
    'Daily': ('Messages', 'Route', 'EventRange'),
}

# Each key inside a module identifies the declaration where the group
# belongs. For example, STORE already knows CUserMessage at the Route
# declaration. Moving it to Game would introduce the class too early.
GROUP_AT = {
    'death': {'Graveyard': 'Burial'},
    'graves': {'Game': 'Journey'},
    'hunting': {'Game': 'Journey'},
    'landmark': {'Messages': 'Party'},
    'loadsave': {'Route': 'SaveGame'},
    'mciwrap': {'MidiDevice': 'Audio'},
    'oregon': {'Messages': 'Trail'},
    'rafting': {'Game': 'Raft'},
    'river': {'Game': 'Journey'},
    'rivmodel': {'Messages': 'Trail'},
    'rndevent': {'Messages': 'Trail'},
    'store': {'StorePrices': 'Shop'},
    'travel': {'Messages': 'TrailEvents', 'MidiDevice': 'TravelUI'},
    'trdmodel': {'Messages': 'Trail'},
    'trvbox': {'Events': 'Wagon'},
    'trvdlg': {'Game': 'RouteEvents'},
    'usergame': {'Messages': 'Daily'},
}


def group_for(module):
    return {owner: group for group in GROUP_AT.get(module, {}).values()
            for owner in DATA_GROUPS[group]}


def data_member(module, symbol):
    """The C++ spelling of this cross-module reference in the globals build."""
    _, owner, field = symbol.split('@')
    if module is None and owner == 'Game':
        # LANDMARK.H uses the group selected by its enclosing .CPP.
        group = 'OTWIN_GROUPED'
    elif module is None and owner == 'StorePrices':
        group = 'OTWIN_PRICE_TABLE'
    else:
        group = group_for(module).get(owner, owner)
    return f'@{group}@Data@{field}'


OWNERS = {k.split('@')[1] for k in MEMBER_PUBLICS}
DATA_DECL = re.compile(r'^struct (' + '|'.join(sorted(OWNERS)) + r') \{([^{}]*)\};$', re.M)


def owned(module):
    """C++ member to ordinary file-scope identifier, in the defining module only."""
    owners = STORAGE.get(module, ())
    return {key: EVENT_BOUNDS.get(key, value[1:]) for key, value in MEMBER_PUBLICS.items()
            if key.split('@')[1] in owners}


# Never change a quoted string, a comment, or another class with a similar name.
# The grouping step has already resolved the Win16 project includes.
QUALIFIED = re.compile(
    r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|'
    r'(?<![\w:])(?P<member>\w+::\w+)\b', re.S)
PRIVATE_DECL = re.compile(r'^struct (\w+) \{ (?:static [\w *]+(?:\[\d*\])?; )+\};$', re.M)


def event_storage(text):
    """Group each event index with the constant that initializes it."""
    for key, variable in EVENT_BOUNDS.items():
        name = MEMBER_PUBLICS[key][1:]
        constant = re.compile(r'^const int ' + name + r' = \d+;$', re.M)
        definition = f'int {variable} = ::{name};'
        check(text.count(definition) == 1 and len(constant.findall(text)) == 1,
              f'Unexpected event bound declaration for {name}')
        text = text.replace(definition, '')
        text = constant.sub(lambda m: m[0] + ' ' + definition.replace('::', ''), text)
    return text


def consumer_references(text, module=None):
    """Qualify only references to the 25 known variables."""
    if module is None:
        text = text.replace('#ifdef OTWIN16_STORE_PRICES_H', '#ifdef OTWIN_PRICE_TABLE')
    members = {k[1:].replace('@', '::'): data_member(module, k)[1:].replace('@', '::')
               for k in MEMBER_PUBLICS}
    if module == 'mciwrap':
        members['Main::working'] = 'Audio::Data::Main::working'
    return QUALIFIED.sub(lambda m: members.get(m['member'], m[0]), text)


def audio_declarations(text, bodies):
    """Keep Main between the playback status and wave parameters.

    The MIDI routines set Main::working while waiting for the device.
    Use the application type here so BCC visits it at the same point
    as in the CD, before the final wave parameter type.
    """
    wave = 'static tagMCI_WAVE_OPEN_PARMS mci_open;'
    path = 'static char exe_path[];'
    playback = bodies['Playback']
    check(playback.count(wave) == playback.count(path) == 1, 'Changed MCIWRAP fields')
    declarations = list(DATA_DECL.finditer(text))
    check([m[1] for m in declarations] == ['Playback', 'MidiDevice', 'PlaybackStatus'] and
          all(text[a.end():b.start()] == '\n' for a, b in zip(declarations, declarations[1:])),
          'Changed MCIWRAP declaration layout')
    playback = ' '.join(playback.replace(wave, '').replace(path, '').split())
    audio = f"""struct Audio {{ typedef struct {{ {path} {bodies['MidiDevice']}
    {playback}
    {bodies['PlaybackStatus']} typedef ::Main Main; {wave} }} Data; }};"""
    return text[:declarations[0].start()] + audio + text[declarations[-1].end():]


def selector_declaration(text):
    """Import KERNEL.114 with the LPWORD type shared with Image's palette."""
    defs = '#include <segdefs.h>'
    sdk = '#pragma option -A\n#include <segdos.h>\n#pragma option -A-'
    step = 'unsigned int ahincr = __SegIncr;'
    check(all(text.count(item) == 1 for item in (defs, sdk, step)),
          'Changed ANIMATE selector declaration')
    # The older SDK has LPWORD but no selector macro. The later SDK
    # declares the increment as unsigned and adds DOS.H to the debug
    # sources. Use the same typed reference as the shared game data.
    return (text.replace(defs, '// Windows supplies the selector step as the offset of a KERNEL import.')
            .replace(sdk, 'struct Kernel {\n    typedef struct { static LPWORD _AHINCR; } Data;\n};')
            .replace(step, 'unsigned int ahincr = (unsigned)&Kernel::Data::_AHINCR;'))


def shop_declarations(text, fields):
    """Declare the store's four inputs before the inline price calculation.

    GetCost uses the price array. BCC emits that array in CD order only
    before USERGAME.H. Preserve the order of first mentions of the
    classes whose definitions come from the subsequent headers.
    """
    first = text.index('#ifndef OTWIN16_STORE_PRICES_H')
    last = text.index('#include "landmark.h"', first)
    before = text[first:last]
    # Preserve the includes and reject unrecognized declarations or
    # directives instead of dropping them with the two old guards.
    expected = ['#ifndef OTWIN16_STORE_PRICES_H', '#define OTWIN16_STORE_PRICES_H',
                'StorePrices', '#endif', '#include "usergame.h"', '#include "constant.h"',
                '#ifndef OTWIN16_GAMEVARS_H', 'Game', '#endif']
    lines = DATA_DECL.sub(lambda m: m[1], before).splitlines()
    check([s for s in lines if s.strip() and not s.startswith('//')] == expected,
          'Changed store declarations')
    members = '\n'.join('        ' + item + ';' for item in fields.rstrip(';').split('; '))
    shop = f"""// USERGAME.CPP owns the base prices in cents.
// GetCost applies the multiplier for the current stop.
#define OTWIN_PRICE_TABLE Shop
class CSimTime; class CUserGame;
class CLandmark;
class Main; class Window;
class RaisedPanel; class OTStaticText; class DIBObj;
class CBtnClass; class CBtnGroupClass;
class CSupplyList; class CUserMessage;

struct Shop {{
    typedef struct {{
{members}
    }} Data;
}};

#include "usergame.h"
#include "constant.h"

"""
    check(before.count('\n') == shop.count('\n'), 'Changed store declaration lines')
    return text[:first] + shop + text[last:]


def file_scope(module, text):
    """Build ordinary definitions and typed references on their original lines.

    Nesting the typedef avoids a file symbol and browser definition.
    Borland omits the anonymous structure's tag from its string table.
    The typedef remains available in C++ as Owner::Data.
    """
    if module == 'animate':
        return selector_declaration(text)
    if module in STORAGE:
        text = define_globals(module, text)
    groups = GROUP_AT.get(module, {})
    owners = group_for(module)
    bodies = {m[1]: ' '.join(re.sub(r'//[^\n]*', '', m[2]).split())
              for m in DATA_DECL.finditer(text)}
    check(owners.keys() <= bodies.keys(), f'Missing shared data in {module}')
    if 'Game' in bodies:
        group = owners.get('Game', 'Game')
        text = text.replace('#define OTWIN_GROUPED 1', '#define OTWIN_GROUPED ' + group)
        # These consumers need no inline hunting or river accessors.
        # STORE and TRDMODEL select the price accessor separately.
        if module in ('death', 'loadsave', 'oregon', 'store', 'trvbox'):
            text = omit_guard(text, 'OTWIN16_GAMEVARS_H')
    if module == 'mciwrap':
        text = audio_declarations(text, bodies)
    elif module == 'store':
        text = shop_declarations(text, ' '.join(bodies[key] for key in DATA_GROUPS['Shop']))
    elif module == 'trdmodel':
        text = text.replace('#define OTWIN16_STORE_PRICES_H',
                            '#define OTWIN_PRICE_TABLE StorePrices')

    def collect(match):
        owner, body = match.groups()
        if owner not in owners:
            return 'struct ' + owner + ' { typedef struct {' + body + '} Data; };'
        result = ''
        if owner in groups:
            group = groups[owner]
            # Travel needs CLandmark before the event group and
            # the party pointer before the inline river accessors.
            if group in ('RouteEvents', 'TrailEvents'):
                flag = 'ROUTE_EVENTS' if group == 'RouteEvents' else 'TRAIL_EVENTS'
                return '#define OTWIN16_' + flag + '\n' * match[0].count('\n')
            fields = ' '.join(bodies[key] for key in DATA_GROUPS[group])
            # Some class definitions follow the new group.
            fields = re.sub(r'static (CGrave|CUserGame|CUserMessage|CLandmark)\b',
                            r'static class \1', fields)
            result = 'struct ' + group + ' { typedef struct { ' + fields + ' } Data; };'
        return result + '\n' * match[0].count('\n')

    return consumer_references(DATA_DECL.sub(collect, text), module)


def omit_guard(text, guard):
    directive = '#define ' + guard + '\n'
    check(text.count(directive) == 1, f'Unexpected guard for {guard}')
    return text.replace(directive, '\n')


def define_globals(module, text):
    """Give BCC real global definitions. Keep all consumers' typed declarations."""
    fields = {key[1:].replace('@', '::'): name for key, name in owned(module).items()}
    found = set()

    def unqualify(match):
        name = match['member']
        if name not in fields:
            return match[0]
        found.add(name)
        return fields[name]

    def omit_private(match):
        owner = match[1]
        if owner not in STORAGE[module]:
            return match[0]
        names = re.findall(r'(\w+)(?:\[\d*\])?;', match[0])
        check({owner+'::'+n for n in names} ==
              {k for k in fields if k.startswith(owner+'::')}, 'Unexpected private declaration')
        return ''

    result = QUALIFIED.sub(unqualify, text)
    check(found == fields.keys(), f'Missing storage definition in {module}')
    if module == 'rndevent':
        result = event_storage(result)
    if module == 'usergame':
        # These two guards enable optional LANDMARK.H accessors. USERGAME
        # calls neither. Do not import a second, incomplete price array
        # through GetCost when the table is defined in this module.
        for guard in ('OTWIN16_GAMEVARS_H', 'OTWIN16_STORE_PRICES_H'):
            result = omit_guard(result, guard)
    return PRIVATE_DECL.sub(omit_private, result)


def compiler_globals(obj, module):
    """Identify the ordinary file-scope globals defined by BCC before binding."""
    direct = owned(module)
    names = set(MEMBER_PUBLICS.values()) | {'_' + n for n in EVENT_BOUNDS.values()}
    actual = Counter()
    for kind, record in omf_records(obj):
        if kind != PUBDEF:
            continue
        fields = Reader(record)
        group, segment = fields.index(), fields.index()
        name = fields.name()
        if name in names:
            check(group == 1 and segment in (2, 3), f'Unexpected data segment for {name}')
            actual[name] += 1
    check(actual == Counter('_'+n for n in direct.values()),
          f'Unexpected compiler globals in {module}')
    return direct


def bindings():
    """Derive each spelling from the identifier. Check the entire typed signature."""
    names = {}
    for symbol, expected in {**MEMBER_PUBLICS, **EVENT_PUBLICS}.items():
        # @Owner@variable or @function$q<argument types>
        field = symbol.rsplit('@', 1)[-1].split('$', 1)[0]
        check(expected == '_' + field, f'Not a C name for {symbol}')
        names[symbol] = '_' + field
    check(len(names) == len(set(names.values())) == 34, 'Missing or ambiguous C names')
    return names


def rename_record(kind, data, spellings, seen):
    """Read name fields by OMF record kind. Retain all indexes and offsets."""
    reader = Reader(data)
    changes = []

    def symbol(role):
        start = reader.pos
        source = reader.name()
        target = spellings.get(source)
        if target is None:
            check(source not in spellings.values(), f'Conflicting {role} {source}')
            return
        identifier = target.encode('ascii')
        changes.append((start, reader.pos, bytes([len(identifier)]) + identifier))
        seen[role, source] += 1
        return source

    if kind in (EXTDEF, PUBDEF):
        # These BCC objects have one symbol per record with no type
        # index here. Borland records the type in a separate COMENT.
        if kind == PUBDEF:
            group, segment = reader.index(), reader.index()
            check(segment != 0, 'Unexpected absolute PUBDEF')
            name = symbol('public')
            reader.u16()
            if name:
                function = name in EVENT_PUBLICS or name in EVENT_PUBLICS.values()
                expected = {(0, 1)} if function else {(1, 2), (1, 3)}
                check((group, segment) in expected,
                      f'Unexpected definition segment for {name}')
        else:
            symbol('external')
        check(reader.index() == 0 and not reader.more(), 'Unexpected BCC symbol record')
    elif kind == COMENT and data.startswith(MEMBERS + bytes([STATIC])):
        # Borland stores a static member's public name as its reference
        # to the linker symbol. A nested type alias has no linker
        # name. Preserve its spelling and type index verbatim.
        reader.take(len(MEMBERS) + 1)
        if symbol('static'):
            reader.index()
            while reader.more() and data[reader.pos] in (STATIC, TYPEDEF):
                if reader.byte() == TYPEDEF:
                    check(reader.name() in ('Main', 'CLandmark'), 'Unrecognized nested type')
                else:
                    check(symbol('static'), 'Unrecognized static member')
                reader.index()
            check(reader.take(len(END_CLASS)) == END_CLASS and not reader.more(),
                  'Unexpected static member class layout')
    for start, end, name in reversed(changes):
        data = data[:start] + name + data[end:]
    return data


def translate(obj, names):
    """Reserialize only the records whose name field changed, with fresh checksums."""
    seen = Counter()
    result = bytearray()
    offset = 0
    for kind, payload in omf_records(obj):
        end = offset + len(payload) + 4
        replacement = rename_record(kind, payload, names, seen)
        if replacement == payload:
            result.extend(obj[offset:end])
        else:
            record = struct.pack('<BH', kind, len(replacement) + 1) + replacement
            result.extend(record)
            result.append(-sum(record) & 255)
        offset = end
    return bytes(result), seen


def verify_object(original, staged, names):
    """Reverse only the name fields. Every byte, including all fixups, must return."""
    undo = {value: key for key, value in names.items()}
    restored, changes = translate(staged, undo)
    check(restored == original, 'Link input changed outside name binding')
    counts = Counter({(role, undo[name]): n for (role, name), n in changes.items()})
    # Each module declares just the shared state it defines or uses.
    for member in names:
        if member in EVENT_PUBLICS or not member.startswith('@'):
            continue
        check(counts['static', member] == counts['public', member] + counts['external', member],
              f'Unpaired static member declaration for {member}')
    return counts


def module_names(names, direct, module=None):
    """Bind ordinary globals only if their C spelling differs from the public."""
    active = {}
    for symbol, public in names.items():
        if symbol in direct:
            continue
        if module is not None and symbol in MEMBER_PUBLICS:
            # Borland mangles the anonymous struct with an empty
            # component. The nested typedef is only a source name.
            symbol = data_member(module, symbol).replace('@Data@', '@@')
        active[symbol] = public
    for key, identifier in direct.items():
        if '_' + identifier != names[key]:
            check(key in EVENT_BOUNDS and identifier == EVENT_BOUNDS[key],
                  f'Unexpected alias for {key}')
            active['_' + identifier] = names[key]
    check(len(active) == len(set(active.values())), 'Ambiguous public name')
    return active


def storage_counts(changes, active):
    """Count references to each storage variable across the different groups."""
    return Counter({(role, MEMBER_NAMES[active[symbol]] if '@@' in symbol else symbol): n
                    for (role, symbol), n in changes.items()})


def validate(counts, names, direct=None):
    by_role = {role: Counter({name: count for (key, name), count in counts.items()
                              if key == role}) for role in KINDS}
    direct = direct or {}
    public = module_names(names, direct).keys()
    check(by_role['public'] == Counter(public), 'Missing or duplicate C public')
    check(by_role['external'].keys() == names.keys() and by_role['external'].total() == 85,
          'Unexpected C linkage references')
    expected = Counter({member: by_role['external'][member] + (member not in direct)
                        for member in MEMBER_PUBLICS})
    check(by_role['static'] == expected and expected.total() == 101 - len(direct),
          'Unexpected C linkage member references')
    return by_role


def stage_names(folder, modules, *, file_globals=False):
    names = bindings()
    counts = Counter()
    objects = {}
    definitions = {}
    for module in modules:
        path = folder/(module + '.obj')
        original = path.read_bytes()
        direct = compiler_globals(original, module) if file_globals else {}
        definitions.update(direct)
        active = module_names(names, direct, module if file_globals else None)
        staged, changes = translate(original, active)
        check(changes == verify_object(original, staged, active), 'Non-reversible name binding')
        counts.update(storage_counts(changes, active))
        if changes:
            path.write_bytes(staged)
            objects[module] = dict(before=digest(original), after=digest(staged))
    result = dict(names=names, objects=objects, counts=validate(counts, names, definitions))
    if file_globals:
        check(definitions.keys() == MEMBER_PUBLICS.keys() and len(definitions) == 25,
              'Expected 25 compiler-defined globals')
        result['compiler_globals'] = definitions
    return result
