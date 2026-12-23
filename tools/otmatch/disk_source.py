"""Supply diskette prompts and display colors from the player's own game.

The MPW data initializer in CODE 21 stores these fields relative to A5.
Only validated text and four-bit palette indices enter the C compiler.
The linker obtains its program code and initializer from the new objects.
"""

from functools import lru_cache
from hashlib import sha256

from check_mac_mpw import historical_template
from check_mac_scopes import mac_resources, require
import mac10_layout
import mac12_layout
from mac10_runtime import DISK10, DISK12, decode_globals


# The demonstration and the later diskette have the same program.
FORKS = {
    'otmac10': ('8c116a888d3ad6d4b8ab3c3f06a6157be4ae9dff8221ef1b2945df9c3d4183f5',),
    'otmac12': ('2a6d5d1091ba3f469b3d0cc7e3b5791de149340349059ced492a763705b1b216',
                '583a3c137cdfd183d7d3375a7a414ebb06d5ee883e0f7ad624ee34c7c98f3b41'),
}
COMMON = {
    'about': ('registrationCaption', 'releaseUserError', 'changeKeyError', 'updateKeyError'),
    'files': ('savePrompt', 'confirmSavePrompt', 'savedGameName'),
    'main2': ('pageTotalSuffix', 'exportPrompt', 'logName'),
}
MESSAGES = {
    'otmac10': {**COMMON, 'about': COMMON['about'] + ('releaseVersionError',)},
    'otmac12': {
        **COMMON,
        'about': COMMON['about'] + ('setupGetError', 'setupReleaseError',
                                    'personalizeCaption', 'unlockCaption'),
        'files': COMMON['files'] + ('wrongVersionMessage',),
        'management': ('editGetError', 'editReleaseError'),
    },
}

# An inline literal has a compiler-assigned object symbol. Keep the two
# caption locations distinct, just as the compiler does in the application.
LITERALS = {
    'personalizeCaption': 'about#2edf',
    'unlockCaption': 'about#2ede',
    'wrongVersionMessage': 'files#2ee0',
}


@lru_cache(maxsize=3)
def _storage(tree, fork):
    require(tree in FORKS and sha256(fork).hexdigest() in FORKS[tree],
            'Wrong diskette resource fork for the selected source tree')
    if tree == 'otmac10':
        disk, symbols = DISK10, mac10_layout.GLOBALS
    else:
        disk, symbols = DISK12, mac12_layout.GLOBALS
    code = mac_resources(fork)['CODE', 21][1]
    return decode_globals(code, world_size=disk.world_size), symbols


def _message(name, slot):
    if name == 'releaseVersionError':
        # The 1.0 version diagnostic is a C string. All others have a
        # Pascal length byte and at least one trailing zero in storage.
        text = slot.rstrip(b'\0')
        require(len(text) < len(slot), 'Unterminated version diagnostic')
        prefix = b'"'
    else:
        length = slot[0]
        require(0 < length < len(slot) - 1 and not any(slot[1 + length:]),
                f'Invalid Pascal string for {name}')
        text = slot[1:1 + length]
        prefix = b'"\\p'
    require(text and all(32 <= byte < 127 and byte not in b'"\\' for byte in text),
            f'Invalid interface text for {name}')
    return prefix + text + b'"'


def source(tree, unit, fork):
    """Expand the selected .c template in memory, using LF line endings."""
    world, symbols = _storage(tree, fork)
    require(unit.isidentifier(), 'Invalid source unit')
    template = historical_template(f'{unit}.c', tree)
    for name in MESSAGES[tree].get(unit, ()):
        offset, size = symbols[LITERALS.get(name, name)]
        start = len(world) + offset
        slot = world[start:start + size]
        marker = f'DISK_MESSAGE({name})'.encode('ascii')
        require(template.count(marker) == 1 and len(slot) == size,
                f'Invalid diskette message field for {name}')
        template = template.replace(marker, _message(name, slot))
    if unit == 'display':
        offset, size = symbols['paletteToNibble']
        start = len(world) + offset
        table = world[start:start + size]
        marker = b'    DISK_PALETTE(paletteToNibble)'
        require(template.count(marker) == 1 and len(table) == 256 and max(table) < 16,
                'Invalid diskette display palette')
        rows = [b'    ' + b', '.join(b'%2d' % value for value in table[i:i + 16])
                for i in range(0, size, 16)]
        template = template.replace(marker, b',\n'.join(rows))
    require(b'DISK_MESSAGE(' not in template and b'DISK_PALETTE(' not in template,
            f'Unresolved fields in {tree}/{unit}.c')
    return template
