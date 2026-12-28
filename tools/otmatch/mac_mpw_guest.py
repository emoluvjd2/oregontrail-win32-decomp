"""Run the Apple MPW tools for the comparisons on the simulated Mac."""
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import tempfile

from check_mac_mpw import historical_template


KIT = {
    'AppleEvents.h': '25af0e68b22b1c8e16066a2556afb84720841d9f37d659465240cecc59306c9d',
    'AppleTalk.h': '6afc0a6fd2acef64b1d89313b82eece92ee3d1d21f19b34c26b56b390bdc2e38',
    'C.rsrc': '72b769f0e648f609b1a13e27399eaea721df884b6a75004f957447affa815d0c',
    'Controls.h': 'b93046e3836acf88473cb025e556ec8ca66db635ea15fbd06107408079945d9a',
    'Dialogs.h': '5ebd9c1266e6d02cc40675d0fa8c8970fbf587a14c6ca8b610913bd479702181',
    'EPPC.h': '3968952ff7bef17a2f7896cc9989d67f33f3874274b50623a75521a774eac46e',
    'Events.h': 'ccab0082ae4fe8222983371e20b550e45e1b139a13bdc302a53400a248f468e8',
    'Files.h': '9451563f9e8e7e129538346238c2456ab0271b1a1e92e6efb0c7417431ba30a1',
    'Lists.h': 'b2feefede74dac29f8d858adf23e8d210343db5889696ca3a61fcd83ace9a438',
    'Memory.h': '19c382ac133719c76ab4f56a064e64d2b982d4402775cb090f0f919034e63ad9',
    'Menus.h': 'de7d9690d76d7e3785ceeb8322ac93461caf2e7bd96fb35ed50e65f44901875a',
    'Notification.h': '8b5b8a6a7f42a31384542f769687314c524a256d999617c89537b9e71c85801a',
    'OSUtils.h': '59bc4b9f482eb967f7c9536f9128c9b9169dd471b1436d83a2a1b3f3cb7d2f8e',
    'PPCToolBox.h': 'e59e28355dcaa1fe701913ab144d41200ec7db1c3af04364df84b362b6a003b7',
    'Processes.h': '1b28686fb21a561edcb62476b369d979ed139ce1a4aac365316a4223c3c3bef5',
    'QDOffscreen.h': '06d4f22106076dd79bd242190befb34fe044c1f000543772d1eee3e5955dab0f',
    'Quickdraw.h': '24e470963c4993952a386c72a1750b5a8c7ba57e8f1646b7b87a3c135fd2f1bc',
    'Resources.h': 'bce583a8d4faf84fdaca870bff84a9032204a757a8921545297858dfded184b1',
    'Retrace.h': '2dee930fb4bf604ef88ed73e3342cf75a59296881774eba4f4f7f29129d3d72f',
    'SegLoad.h': '55b414215a49f8b42bba6b39504a5561b14f54f900ecd1a56881b00f3a1c6437',
    'TextEdit.h': '3afc1b900163939d610df1f8ce8f7adf7c18d626777761ab7f7dd3f53af30c32',
    'ToolUtils.h': 'ee21e6d0b990353e5917f68cc99ff4c8d54c002719745f2669060cce531b2c01',
    'ToolServer.rsrc': 'cead3a66ad0528c8770d7087a2b806556455102f08ff42194bf7d7ddbef5b16c',
    'Types.h': '04e65a67711155be8c5fb6eef4d5ecf90e23c20593554a81ba6cc6af43caa11b',
    'Windows.h': '35175ba0bf14bf49acf333c0eecf4609216e8443b15d263a51a478c33e8d1897',
}
SOURCE = '240a1baece63bdc9a1ae8f202b055321699816c6710f31c11490789542427781'


# The main game unit needs more interfaces than the application data.
GAME_KIT = dict(KIT)
GAME_KIT.update({
    'DiskInit.h': 'dc42886e840e4a2d6802ac3f1dcf5fb39421e522ec20c92652afdd24ffae0cb6',
    'Power.h': '1e22b43eef3cde50d3cae8b17bff2f10424a64ffa13d6edc6fb2b41a948dcab5',
    'Aliases.h': 'a8df19770e276a52b7ffceb6cc04eb4074c71e336cec3b00ac145ec497b9eac9',
    'GestaltEqu.h': 'bba04ef21e75d4f4a13e79d031065fe32f214cafd957cf0402d633ca88f40759',
    'Errors.h': 'dc7b1d020e39d69d2b54f24c558fa84b777ae80f62f9f271e8d655c31197fd75',
    'Desk.h': '43dcb0fb1062e54b9c58c16cf2000bda77116a5cd0d737b6f00d2acbd12e0871',
    'StandardFile.h': '2a9d32afca5a15b4adcd0725faa34310d783360980a4c215e98be4885f79c964',
    'Fonts.h': '66eaffd75d327c24eaa758e56248c26fa3cf45555f8b8cc29d819ab951c2e943',
    'OSEvents.h': '0d8440053a0abf8ecfc3bf8f61ef50aa55f0caa4a743d7c150dd20e677b783a9',
    'Scrap.h': '32dbf2a4ca42c81be4ab58634d11aef16f6f650a294770089f8f0e42b0452d09',
    'Sound.h': 'e17157a6565700d8a4c0f23cf37c8e2b79d7751a3676cd38adbd037d9f4c03f2',
    'Traps.h': '3e3c99e8b8064c3735cb74f90e494ccba7869bbb4725d7064ab7445a4eead162',
    'Palettes.h': '2f3676842a4114bac9c3207cd9f4df367f3bf37afe6171db32d66afe31e6ef9e',
})


# The older MPW controls carry MacsBug names and use the earlier Toolbox ABI.
# Keep their compiler and headers separate from the main application kit.
CONTROL_KIT = {
    'ToolServer.rsrc': KIT['ToolServer.rsrc'],
    'C.rsrc': '555cf3b2979a92829fa93e5d68f5ac856cb6af3c25f7f008935e2379d402f923',
    'Types.h': 'd2149827579922d284447c1a9f29c9311afd8ab6dfb22a0cf232b7abcaf6889b',
    'Quickdraw.h': '1f07640c6b7a12177352e53eae062e7c77c29647ad1c36f74b667c09f88091ac',
    'Controls.h': 'a9f253712b26106e5b790c1eb3e8de8e4ff4c317d80822f8d0d3c17a71230517',
    'Memory.h': 'abdfc4d541423211532ab5a594adf17abc9c854e2ff9342aba7d7ea79836ade3',
    'OSUtils.h': 'c01455e81787c59308961d8ebe27bfef9b425c57868bf5ec71b12d109211192d',
    'Resources.h': '817a2db0d114f33533fa9be25226e972c46eba773d894de169be08e1cf0f0ae1',
}


# The diskette family uses the same C 3.1 kit as the CD controls. Its menu
# and journal units need additional CIncludes from that release.
DISK_KIT = {**CONTROL_KIT,
    'Fonts.h': 'df0b9c1dad877a8b652086ef3fb925cf9c5f41fda1ef27909089d89a3622d954',
    'Sound.h': 'e40d6b389c2fec25369f4b285a96edc68989bfe9d9dffc2051c1829d3413cab9',
    'OSEvents.h': 'eef6e28652f68f142e54ec5f14c956f72287482befcdf00d316cbf638dfd06da',
    'QDOffscreen.h': '905c6e570fb3d1eae81238cb68e2ecb5c37bcad1af982711781c37475f481258',
    'Scrap.h': 'd9f3c91b6a50589f3c51da813e6a811b7e915c9d822de5222045b09e29a62591',
    'Palettes.h': '23a014648b51c56f8f28d597b595154aeb10323a6e324a070e018966259ae25d',
    'Dialogs.h': '0c44d21a5e584e70883a8d90b1d4dcacba1a227a3603c3c6724821087ffbd784',
    'Menus.h': '228c86d618637fb33f94e3530ad91536936f1625fd75e85971761ac099e0ae61',
    'Events.h': '7275f685e9ab93026ad5a4ad5ee2d575c680698ff0eaaf530399d422c64384dd',
    'ToolUtils.h': 'dde0080447bb45dfbba6235dbae2f64ae02c9547557b31b695e667fbe2b8e3b4',
    'TextEdit.h': '38bf38a418ac8f268b4ba9baf74dbbaf1db7ecd0301335a956703c6f9b7f2ce9',
    'Windows.h': '5cd83645b56920172dab0681d8f07017d2663e05f7fc91a4dc4ef3ef842939ed',
    'Files.h': 'a3727e36c1c86b8ebae95e4c27126bc786bf87a0e3c555acdcd51d807d92634e',
    'SegLoad.h': '985a00c7e52a43be3994b0ec06229893c525a734d19f2558ca974f4c301a77a7',
    'Errors.h': '8532fb9cab09882af51946fb7f1a35e021773d41e42d89a708bdace1801e6e84',
}

# The earlier C header declares external Memory Manager procedures. The
# Pascal SDK also supplies inline declarations for the same procedures.
# Keep the original kit on disk intact when testing that interface.
DISK_MEMORY = {**DISK_KIT,
    'Memory323.p': 'f1b84b83e4cfb1ded1c95a3a923bc00f290134ed84577300d0d59940f8e2c15c',
}

DISK_CONFIG = {**DISK_MEMORY,
    'Types323.h': '04e65a67711155be8c5fb6eef4d5ecf90e23c20593554a81ba6cc6af43caa11b',
    'AppleTalk323.h': '6afc0a6fd2acef64b1d89313b82eece92ee3d1d21f19b34c26b56b390bdc2e38',
    'Memory323.h': '19c382ac133719c76ab4f56a064e64d2b982d4402775cb090f0f919034e63ad9',
    'OSUtils323.h': '59bc4b9f482eb967f7c9536f9128c9b9169dd471b1436d83a2a1b3f3cb7d2f8e',
}

SYSTEM_SEVEN = ('StandardFile', 'AppleEvents', 'Notification', 'EPPC',
                'PPCToolBox', 'Processes', 'Aliases', 'Desk')
DISK_FILES = {**DISK_CONFIG,
              **{name+'323.h': GAME_KIT[name+'.h'] for name in (*SYSTEM_SEVEN, 'Files')}}
DISK_LISTS = {**DISK_CONFIG,
              'Lists.h': 'c87beaf6487594863df76cfd9cd8e08e758066f0a9f8b996a3d380735d5b3a29'}

DISK_INIT = {**DISK_FILES,
    'Traps323.h': '3e3c99e8b8064c3735cb74f90e494ccba7869bbb4725d7064ab7445a4eead162',
    'GestaltEqu323.h': 'bba04ef21e75d4f4a13e79d031065fe32f214cafd957cf0402d633ca88f40759',
    'Retrace.h': '55642061a626904c8a756edd8f80e0133fd31cdd03ebbf9865b91e3eca098a46',
    'Retrace323.p': '0ef87586b1ec095ba0e9799b0866051331770677520475e3ac5d3b53acaa27d8',
}

DISK_MAIN2 = {**DISK_FILES, 'Lists.h': DISK_LISTS['Lists.h']}
DISK_MAIN = {**DISK_INIT,
             'Lists.h': DISK_LISTS['Lists.h'],
             'DiskInit.h': 'dd5ca0b7d751f40ac33534add36e910bd2d340f8912c0390af85beab9dbf227a'}
DISK_DISPLAY = {**DISK_CONFIG, 'Lists323.h': GAME_KIT['Lists.h']}


def main_interface(inputs):
    """Reconstruct the grow-zone API used by the diskette callback."""
    import re

    macro, = re.findall(rb'#define GZSaveHnd\(\)[^\r\n]*', inputs['Memory323.h'])
    inputs['Memory.h'], count = re.subn(
        rb'pascal Handle GZSaveHnd\(void\)[^;]*;', macro, inputs['Memory.h'])
    if count != 1:
        raise ValueError('Unexpected grow-zone declaration')
    # The caller passes a long on the stack and reclaims it itself.
    # Use the C convention with the complete 3.1 inline definition.
    # Neither unmodified SDK has this combination. See mac-diskette.md.
    declaration = b'pascal long SetA5(long newA5)'
    if inputs['OSUtils.h'].count(declaration) != 1:
        raise ValueError('Unexpected SetA5 declaration')
    inputs['OSUtils.h'] = inputs['OSUtils.h'].replace(declaration, declaration[len(b'pascal '):])


def init_interface(inputs):
    """Use the vendor Pascal declarations for the inline Toolbox calls.

    Complete Apple interfaces supply the words here. Copy the 3.2.3
    ApplicationZone macro verbatim alongside the older ApplicZone entry.
    """
    import re

    inputs['Traps.h'] = inputs.pop('Traps323.h')
    inputs['GestaltEqu.h'] = inputs.pop('GestaltEqu323.h')
    zone, = re.findall(rb'#define ApplicationZone\(\)[^\r\n]*', inputs['Memory323.h'])
    inputs['Memory.h'] += b'\r' + zone + b'\r'
    memory = inputs['Memory323.p']
    retrace = inputs.pop('Retrace323.p')
    for header, unit, pascal, declaration in (
        ('Memory.h', memory, b'PROCEDURE MoreMasters;', b'pascal void MoreMasters(void)'),
        ('Memory.h', memory, b'PROCEDURE MaxApplZone;', b'pascal void MaxApplZone(void)'),
        ('Memory.h', memory, b'PROCEDURE SetGrowZone(growZone: ProcPtr);',
         b'pascal void SetGrowZone(GrowZoneProcPtr growZone)'),
        ('Retrace.h', retrace, b'FUNCTION VInstall(vblTaskPtr: QElemPtr): OSErr;',
         b'pascal OSErr VInstall(QElemPtr vblTaskPtr)'),
        ('Retrace.h', retrace, b'FUNCTION VRemove(vblTaskPtr: QElemPtr): OSErr;',
         b'pascal OSErr VRemove(QElemPtr vblTaskPtr)'),
    ):
        pattern = re.escape(pascal) + rb'\s+INLINE ((?:\$[0-9A-F]{4},)*\$[0-9A-F]{4});'
        values, = re.findall(pattern, unit)
        if inputs[header].count(declaration + b';') != 1:
            raise ValueError(f'Unexpected {header} declaration')
        inputs[header] = inputs[header].replace(
            declaration + b';', declaration + b' = {' + values.replace(b'$', b'0x') + b'};')


DISK_HEADERS = {
    'items.h': '6cf5b081f7da371cc5aefb24dc8f330a36af8da08990a19309548022a69e28f1',
    'wagon.h': 'd450010bce49823863d2199fea2ae7d261750aa5eebb13ac35493817435032ca',
    'images.h': 'c9779d961e81f1874723fa4f7cfb6857f18e62d43ea4ae01b7fed2152285ae71',
}


LATER_HEADERS = {**DISK_HEADERS,
                 'wagon.h': '0e0a41b927abb4d7bf2a83bd0a60724a96e8f6fb76f637d89cae2d64e2be30d9'}


def disk_headers(filename):
    if filename.startswith('disk_'):
        return 'otmac10', DISK_HEADERS
    if filename.startswith('later_'):
        return 'otmac12', LATER_HEADERS
    return None, {}


def memory_interface(header, pascal, display=False):
    """Translate complete Apple Pascal procedures for the older C compiler."""
    import re

    names = (b'HPurge', b'HNoPurge', b'HLock', b'HUnlock', b'MoveHHi', b'DisposPtr', b'DisposHandle')
    if display:
        names += (b'ResrvMem', b'EmptyHandle')
    for name in names:
        arg, typ = (b'p', b'Ptr') if name == b'DisposPtr' else (b'h', b'Handle')
        if name == b'ResrvMem':
            arg, typ = b'cbNeeded', b'Size'
        declaration = b'pascal void ' + name + b'(' + typ + b' ' + arg + b')'
        if header.count(declaration + b';') != 1:
            raise ValueError('Unexpected Memory.h declaration')
        pattern = (rb'PROCEDURE ' + name + rb'\(' + arg + b': ' + typ +
                   rb'\);\s+INLINE ((?:\$[0-9A-F]{4},)*\$[0-9A-F]{4});')
        values, = re.findall(pattern, pascal)
        header = header.replace(declaration + b';', declaration + b' = {' + values.replace(b'$', b'0x') + b'};')
    return header


def config_interface(inputs):
    """The application's ATP and MPP records occupy 52 and 78 bytes.

    AppleTalk.h in MPW 3.1 defines shorter records. Use Apple's later
    types and the two newer system declarations that compile with C 3.1.
    Its parser rejects the later headers' full set of parameter pragmas.
    """
    import re

    inputs['Types.h'] = inputs.pop('Types323.h')
    inputs['AppleTalk.h'] = inputs.pop('AppleTalk323.h')
    for name, before, after in (
        ('OSUtils', rb'pascal long SetCurrentA5\(void\)[^;]*;', rb'long SetCurrentA5\(void\)[^;]*;'),
        ('Memory', rb'pascal OSErr MemError\(void\)[^;]*;', rb'#define MemError\(\)[^\r]*'),
    ):
        declaration, = re.findall(after, inputs.pop(name+'323.h'))
        header = name+'.h'
        inputs[header], count = re.subn(before, declaration, inputs[header])
        if count != 1:
            raise ValueError(f'Unexpected {header} declarations')


def files_interface(inputs):
    """The save dialog supports both System 6 and System 7.

    Keep the 3.1 File Manager and import Apple's FSSpec declarations
    and the newer Standard File and Apple Event interfaces. MPW 3.1
    spells the argument registers in parameter pragmas without '__'.
    """
    import re

    block, = re.findall(rb'struct FSSpec \{.*?typedef FSSpecPtr FSSpecArrayPtr;',
                        inputs.pop('Files323.h'), re.S)
    header = inputs['Files.h']
    pos = header.rindex(b'#endif')
    inputs['Files.h'] = header[:pos] + block + b'\r' + header[pos:]
    for name in SYSTEM_SEVEN:
        inputs[name+'.h'] = inputs.pop(name+'323.h')
    for name in (*SYSTEM_SEVEN, 'Types', 'AppleTalk'):
        key = name+'.h'
        inputs[key] = re.sub(rb'\b__([AD][0-7])\b', rb'\1', inputs[key])


# The Main comparison and the separate production table unit include
# the same local definitions. They are independent MPW Link inputs.
UNPACK_HEADER = 'c3e03b1dcc678f8b248a18f285a5f28b18234ea33c6b2bae59487d917a6589de'
TABLE_UNITS = ('main_helpers', 'pixel_tables')


# MPW 3.2.3 ships Asm 3.2.2 alongside MPW C 3.2.4. The system
# callbacks, string helpers and graphics loops need no include files.
ASM_KIT = {
    'ToolServer.rsrc': KIT['ToolServer.rsrc'],
    'Asm.data': 'fa84125c5756db02c0007e297e3dd6db1433a5b950e648bae73bbab84d53e3d9',
    'Asm.rsrc': 'e19ce58ab948c9fde283100c4a5381a3a0663b1725862067842b26423ac5a193',
}


REZ_KIT = {
    'ToolServer.rsrc': KIT['ToolServer.rsrc'],
    'Rez.rsrc': '1763f2a2123af756bfe9f8418d688dad43632041680903b636f3908f21ea2ee5',
}


UNIT_KITS = {'floppy_strings': ASM_KIT, 'floppy_transfer': ASM_KIT,
             'floppy_fields': ASM_KIT, 'floppy_background': ASM_KIT,
             'callback_entries': ASM_KIT, 'strings': ASM_KIT, 'rows': ASM_KIT,
             'transfer': ASM_KIT, 'background': ASM_KIT, 'unpack': ASM_KIT,
             'program': REZ_KIT,
             'disk_game': DISK_MEMORY, 'disk_export': DISK_KIT, 'disk_unpack': DISK_KIT,
             'disk_init': DISK_INIT, 'disk_buy': DISK_KIT,
             'disk_main': DISK_MAIN, 'disk_main2': DISK_MAIN2, 'disk_display': DISK_DISPLAY,
             'disk_model': DISK_INIT, 'disk_sound': DISK_INIT,
             'disk_about': DISK_CONFIG,
             'disk_river': DISK_MEMORY, 'disk_raft': DISK_MEMORY, 'disk_config': DISK_CONFIG,
             'disk_hunt': DISK_MEMORY, 'disk_startup': DISK_KIT, 'disk_files': DISK_FILES,
             'disk_attract': DISK_MEMORY, 'disk_ending': DISK_KIT, 'disk_message': DISK_MEMORY, 'disk_management': DISK_LISTS,
             'helpers': GAME_KIT, 'decimals': GAME_KIT,
             'animator_transfers': GAME_KIT, 'main_helpers': GAME_KIT,
             'row_operations': GAME_KIT,
             'controls': CONTROL_KIT, 'application_data': KIT, 'pixel_tables': KIT,
             'callbacks': KIT, 'layout': KIT}


# The second diskette and the demo use the same compiler profiles.
# New APIs are supplied by the same 3.2.3 interfaces as the CD build.
UNIT_KITS.update({'later_' + key[5:]: value for key, value in UNIT_KITS.items()
                  if key.startswith('disk_')})
UNIT_KITS['later_main'] = {**DISK_MAIN, 'Power323.h': GAME_KIT['Power.h']}
UNIT_KITS['later_display'] = {**DISK_DISPLAY, 'QDOffscreen323.h': KIT['QDOffscreen.h']}


# These units hold extended decimal constants. The simulated Mac rounds
# them once, directly to the nearest value. See mac-mpw-2026-12-14.md.
NEAREST_UNITS = {'helpers', 'decimals', 'animator_transfers', 'main_helpers',
                 'row_operations', 'later_raft'}


def verify(data, name, kit=KIT):
    expected = SOURCE if name == 'helpers.c' else kit[name]
    if sha256(data).hexdigest() != expected:
        raise ValueError(f'Wrong MPW trial input {name}')
    return data


def check_payload_name(name):
    import re

    if not re.fullmatch(r'(?:CODE|CDEF|LDEF)-[0-9]{1,2}\.bin', name):
        raise ValueError('Invalid resource file name')


# Alternate switches are for the standalone C comparison only. Release
# units always use the original command and their pinned object sizes.
COMPARISON_OPTIONS = {
    'default': (), 'off': ('-opt', 'off'), 'full': ('-opt', 'full'),
    'nopeep': ('-opt', 'on,nopeep'), 'nocse': ('-opt', 'on,nocse'),
    'near': ('-model', 'near', '-opt', 'on'), 'bigseg': ('-bigseg',), 'b': ('-b',),
}


def comparison_options(filename, profile):
    if profile is None:
        return ()
    if filename not in ('callbacks', 'main_helpers', 'animator_transfers'):
        raise ValueError('Only experimental C units accept comparison options')
    if profile not in COMPARISON_OPTIONS:
        raise ValueError('Unknown MPW C comparison profile')
    return COMPARISON_OPTIONS[profile]


# The period build compiles this program. See tools/period/mac/native.
SIMULATOR = Path(__file__).resolve().parents[2]/'local/mps.exe'


def put(root, name, data, info=None, resource=None):
    """Write a Mac file with its type and resource fork in File Exchange folders."""
    path = root/name
    for folder in (path.parent, path.parent/'FINDER.DAT', path.parent/'RESOURCE.FRK'):
        folder.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    if info is not None:
        (path.parent/'FINDER.DAT'/path.name).write_bytes(info + bytes(8))
    if resource is not None:
        (path.parent/'RESOURCE.FRK'/path.name).write_bytes(resource)


def put_tools(root, inputs, *names):
    for name in names:
        put(root, 'MPW/'+name, inputs.get(name+'.data', b''),
            b'APPLMPSX' if name == 'ToolServer' else b'MPSTMPS ', inputs[name+'.rsrc'])


def run_mpw(root, *command, nearest=False):
    """Run an MPW tool in root/work and return its output and diagnostics."""
    if not SIMULATOR.is_file():
        raise ValueError('Build the simulated Mac first with '
                         'mingw32-make -f tools/period/MAKEFILE TARGET=mac local/mps.exe')
    root = root.resolve()
    (root/'tmp').mkdir(exist_ok=True)
    # A Mac path starts with the disk name, here followed by the Windows folder.
    volume = 'FS:' + str(root).replace(':\\', ':').replace('\\', ':') + ':'
    env = dict(SYSTEMROOT=os.environ['SYSTEMROOT'], MPW=str(root/'MPW'), HOME=str(root/'work'),
               TMP=str(root/'tmp'), TEMP=str(root/'tmp'), MAC_FILES=str(root),
               MPS_NEAREST='1' if nearest else '')
    result = subprocess.run([str(SIMULATOR), *(arg.replace('FS:MPW:', volume+'MPW:') for arg in command)],
                            cwd=root/'work', env=env, stdin=subprocess.DEVNULL,
                            capture_output=True, timeout=60)
    output, errors = (text.replace(volume.encode('mbcs'), b'FS:')
                      for text in (result.stdout, result.stderr))
    if result.returncode:
        raise RuntimeError(f'MPW {command[0]} failed: {errors!r}')
    return output, errors


def compiler_inputs(filename, kit):
    """Verify one unit's SDK files and prepare the headers it includes."""
    manifest = UNIT_KITS[filename]
    inputs = {name: verify((kit/name).read_bytes(), name, manifest) for name in manifest}
    tree, headers = disk_headers(filename)
    for name in headers:
        # The diskette templates come from the same archived revision.
        inputs[name] = verify(historical_template(name, tree), name, headers)
    if 'Power323.h' in inputs:
        # Include only the two inline Power Manager declarations. The
        # full newer header also brings in incompatible system types.
        import re
        power = inputs.pop('Power323.h')
        for name in (b'EnableIdle', b'DisableIdle'):
            declaration, = re.findall(rb'pascal void ' + name + rb'\(void\)[^;]*;', power)
            inputs['DiskInit.h'] += b'\r' + declaration + b'\r'
    if 'QDOffscreen323.h' in inputs:
        inputs['QDOffscreen.h'] = inputs.pop('QDOffscreen323.h')
    if 'Retrace323.p' in inputs:
        init_interface(inputs)
    if 'DiskInit.h' in inputs and 'OSUtils323.h' in inputs:
        main_interface(inputs)
    display = 'Lists323.h' in inputs
    if display:
        inputs['Lists.h'] = inputs.pop('Lists323.h')
    if 'Memory323.p' in inputs:
        inputs['Memory.h'] = memory_interface(inputs['Memory.h'], inputs.pop('Memory323.p'), display)
    if 'Types323.h' in inputs:
        config_interface(inputs)
    if 'Files323.h' in inputs:
        files_interface(inputs)
    if filename in TABLE_UNITS:
        header = (Path(__file__).resolve().parents[2]/'src/otmac/unpack_tables.h').read_bytes().replace(b'\r\n', b'\n')
        if sha256(header).hexdigest() != UNPACK_HEADER:
            raise ValueError('Changed unpacking tables')
        inputs['unpack_tables.h'] = header
    return inputs


def compile_unit(kit, filename, source, digest, size, *, payloads=None, profile=None):
    """Run a pinned C, Asm or Rez source unit in a temporary folder.

    MPW C writes wrong code without a message if its folder has a long path,
    so never use the output folder.
    """
    if filename not in UNIT_KITS or sha256(source).hexdigest() != digest:
        raise ValueError('Unexpected MPW source unit')
    options = comparison_options(filename, profile)
    manifest = UNIT_KITS[filename]
    assembling, rez = manifest is ASM_KIT, manifest is REZ_KIT
    if rez != bool(payloads):
        raise ValueError('Only Rez accepts linked resource inputs')
    inputs = compiler_inputs(filename, kit)
    tool = 'Rez' if rez else 'Asm' if assembling else 'C'
    with tempfile.TemporaryDirectory(prefix='mpw-') as folder:
        root = Path(folder)
        put_tools(root, inputs, tool, 'ToolServer')
        for name, data in inputs.items():
            if name.endswith('.h'):
                put(root, 'MPW/Headers/'+name, data, b'TEXTMPS ')
        if rez:
            put(root, 'work/program.r', source, b'TEXTMPS ')
            for name, data in payloads.items():
                check_payload_name(name)
                put(root, 'work/'+name, data, b'BINAMPS ')
            command = ['-o', 'Program', 'program.r']
        elif assembling:
            # Asm records the name of its input in the object.
            name = 'callbacks.a' if filename == 'callback_entries' else filename+'.a'
            put(root, 'work/'+name, source, b'TEXTMPS ')
            command = ['-case', 'obj', '-model', 'near', '-sym', 'off', '-o', 'test.o', name]
        else:
            put(root, 'work/test.c', source)
            command = ['-i', 'FS:MPW:Headers:', '-mbg', 'on' if filename == 'controls' else 'off',
                       *options, '-o', 'test.o', 'test.c']
        output, errors = run_mpw(root, 'FS:MPW:'+tool, *command, nearest=filename in NEAREST_UNITS)
        if (assembling or rez) and (output or errors):
            raise RuntimeError(f'Unexpected MPW {tool} diagnostic: {output + errors!r}')
        product = root/'work'/('Program.rdump' if rez else 'test.o')
        if not product.is_file():
            raise RuntimeError(f'Missing MPW {tool} output: {errors!r}')
        data = product.read_bytes()
        if not data or (not rez and len(data) != size):
            raise RuntimeError(f'Wrong MPW {tool} output size {len(data)}')
        return data
