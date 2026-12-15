"""Internal Linux worker for check_mac_mpw_game.py. Run only under unshare."""
from hashlib import sha256
import os
from pathlib import Path
import subprocess
import sys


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
    'mps-runner': '5cb624c8654079c633546d3916f1980fe6f590e412e0fc40effbb0d7ebdc8ee5',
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
SOURCE = '27176c0bec12cb9307c06a8967842eda3d15cfbf0aaef3278c83c70244f6bef8'


# The main unit uses SANE extended decimal literals in the Raft segment.
# Only this profile needs the separately audited decimal rounding change.
GAME_KIT = dict(KIT)
GAME_KIT['mps-runner'] = '9957c6787e19faf67a72614e3e69c0e12d5f395d79d38fc84117fd1ada7108d6'


# The older MPW controls carry MacsBug names and use the earlier Toolbox ABI.
# Keep their compiler and headers separate from the main application kit.
CONTROL_KIT = {
    'mps-runner': KIT['mps-runner'],
    'ToolServer.rsrc': KIT['ToolServer.rsrc'],
    'C.rsrc': '555cf3b2979a92829fa93e5d68f5ac856cb6af3c25f7f008935e2379d402f923',
    'Types.h': 'd2149827579922d284447c1a9f29c9311afd8ab6dfb22a0cf232b7abcaf6889b',
    'Quickdraw.h': '1f07640c6b7a12177352e53eae062e7c77c29647ad1c36f74b667c09f88091ac',
    'Controls.h': 'a9f253712b26106e5b790c1eb3e8de8e4ff4c317d80822f8d0d3c17a71230517',
    'Memory.h': 'abdfc4d541423211532ab5a594adf17abc9c854e2ff9342aba7d7ea79836ade3',
    'OSUtils.h': 'c01455e81787c59308961d8ebe27bfef9b425c57868bf5ec71b12d109211192d',
    'Resources.h': '817a2db0d114f33533fa9be25226e972c46eba773d894de169be08e1cf0f0ae1',
}


UNIT_KITS = {'helpers': GAME_KIT, 'decimals': GAME_KIT,
             'controls': CONTROL_KIT, 'application_data': KIT}


def verify(data, name, kit=KIT):
    expected = SOURCE if name == 'helpers.c' else kit[name]
    if sha256(data).hexdigest() != expected:
        raise ValueError(f'Wrong MPW trial input {name}')
    return data


def compile_unit(directory, kit, filename, source, digest, size):
    """Compile a pinned C unit in a disposable guest and return its MPW object."""
    import shutil
    import tempfile

    if filename not in UNIT_KITS or sha256(source).hexdigest() != digest:
        raise ValueError('Unexpected MPW source unit')
    manifest = UNIT_KITS[filename]
    work = Path(tempfile.mkdtemp(prefix='mpw-unit-', dir=directory)).resolve()
    try:
        for name in manifest:
            filename_in_kit = 'mps-nearest' if manifest is GAME_KIT and name == 'mps-runner' else name
            (work/name).write_bytes(verify((kit/filename_in_kit).read_bytes(), name, manifest))
        (work/f'{filename}.c').write_bytes(source)
        shutil.copyfile(Path(__file__).with_name('mac_mpw_guest.py'), work/'guest.py')
        (work/'compile.py').write_text(
            "from runpy import run_path\n"
            f"run_path('guest.py')['run']('{filename}', '{digest}', {size})\n",
            encoding='ascii')
        command = ['/usr/bin/env', '-i', 'PATH=/usr/bin:/bin:/usr/sbin:/sbin', 'LANG=C',
                   '/usr/bin/unshare', '--mount', '--propagation', 'private', '--net',
                   '--pid', '--fork', '/usr/bin/python3', '-I', '-B', 'compile.py']
        if os.name == 'nt':
            command = ['wsl.exe', '--exec', *command]
        subprocess.run(command, cwd=work, check=True, timeout=120)
        return (work/f'{filename}.o').read_bytes()
    finally:
        # WSL can briefly retain the Windows working directory after exit.
        # Retry a sharing violation only, keeping any other error visible.
        import time
        for attempt in range(8):
            try:
                shutil.rmtree(work)
                break
            except PermissionError as exc:
                if getattr(exc, 'winerror', None) != 32 or attempt == 7:
                    raise
                time.sleep(0.05 * (attempt+1))


def isolate():
    import ctypes
    import resource

    os.umask(0o077)
    resource.setrlimit(resource.RLIMIT_CPU, (25, 25))
    resource.setrlimit(resource.RLIMIT_FSIZE, (2 << 20, 2 << 20))
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    if ctypes.CDLL(None).prctl(38, 1, 0, 0, 0) != 0:  # PR_SET_NO_NEW_PRIVS
        raise OSError('Cannot restrict process privileges')
    os.chroot('guest')
    os.chdir('/work')
    os.setgroups([])
    os.setgid(65534)
    os.setuid(65534)


def run(filename='helpers', digest=SOURCE, size=156556):
    """Compile a single pinned MPW source in the isolated guest."""
    if not filename.isidentifier() or not filename.isascii():
        raise ValueError('Expected a local source name without an extension')
    if sys.platform != 'linux' or os.getpid() != 1 or os.getuid() != 0:
        raise RuntimeError('Run through check_mac_mpw_game.py in a private namespace')
    if Path('/proc/net/route').read_text().splitlines()[1:]:
        raise RuntimeError('Unexpected network route')
    kit = UNIT_KITS[filename]
    mbg = 'on' if filename == 'controls' else 'off'
    inputs = {name: verify(Path(name).read_bytes(), name, kit) for name in kit}
    source = Path(filename + '.c').read_bytes()
    if sha256(source).hexdigest() != digest:
        raise ValueError(f'Wrong MPW trial input {filename}.c')
    root = Path('guest')
    root.mkdir()
    subprocess.run(['mount', '-t', 'tmpfs', '-o', 'mode=755,size=64m,nosuid,nodev',
                    'tmpfs', 'guest'], check=True)

    def put(path, contents, mode=0o444):
        dest = root / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(contents)
        dest.chmod(mode)

    put('mps', inputs['mps-runner'], 0o555)
    for tool, info in [('C', b'MPSTMPS '), ('ToolServer', b'APPLMPSX')]:
        put('MPW/' + tool, b'')
        put('MPW/RESOURCE.FRK/' + tool, inputs[tool+'.rsrc'])
        put('MPW/FINDER.DAT/' + tool, info + bytes(8))
    for name, data in inputs.items():
        if name.endswith('.h'):
            put('MPW/Headers/' + name, data)
            put('MPW/Headers/FINDER.DAT/' + name, b'TEXTMPS ' + bytes(8))
    put('work/test.c', source)
    (root/'tmp').mkdir()
    for subdir in ('tmp', 'work'):
        os.chown(root/subdir, 65534, 65534)
    env = dict(PATH='', HOME='/work', MPW='/MPW', TMPDIR='/tmp', GOMAXPROCS='2', LANG='C')
    subprocess.run(['/mps', 'FS:MPW:C', '-i', 'FS:MPW:Headers:', '-mbg', mbg,
                    '-o', 'test.o', 'test.c'], env=env, preexec_fn=isolate,
                   stdin=subprocess.DEVNULL, check=True, timeout=30)
    output = root/'work/test.o'
    if output.is_symlink() or not output.is_file() or output.stat().st_size != size:
        raise RuntimeError('No complete test.o produced by MPW')
    with Path(filename + '.o').open('xb') as f:
        f.write(output.read_bytes())


if __name__ == '__main__':
    run()
