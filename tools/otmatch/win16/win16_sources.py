"""Source paths for the historical Win16 compiler and linker comparisons."""
import atexit
from functools import cache
from io import BytesIO
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import cd_messages

# Translation units in Win16 subdirectories, relative to the source root.
SUBDIR_CPP = {'supply': 'trail/supply.cpp'}

# BC5 starts nested quoted includes at the include root. These two units
# include files which in turn refer to siblings by basename.
SUBDIR_INCLUDES = {'trvdlg': 'trail', 'store': 'trade'}


@cache
def historical_sources():
    """Read the old split units once, only for comparisons that require them."""
    # The period build compiles 33 modules directly. The earlier object
    # manifests identify individual fragments, including their original hashes.
    revision = '3804a4ed4a62166add902931974264e8255628c7'
    root = Path(__file__).resolve().parents[3]
    print(f'Historical comparison using src/otwin16 from {revision[:7]}', file=sys.stderr)
    try:
        data = subprocess.check_output(
            ['git', '--no-replace-objects', 'archive', '--format=zip', revision, 'src/otwin16'],
            cwd=root, env={**os.environ, 'GIT_NO_LAZY_FETCH': '1'}, stderr=subprocess.PIPE)
    except (OSError, subprocess.CalledProcessError) as error:
        raise RuntimeError(
            f'The Win16 fragment comparison needs commit {revision[:7]} in local Git history. '
            'The period build uses the current source tree.') from error

    temporary = tempfile.TemporaryDirectory(prefix='otwin16-')
    atexit.register(temporary.cleanup)
    directory = Path(temporary.name).resolve()
    tree = directory / 'src/otwin16'
    with ZipFile(BytesIO(data)) as archive:
        for member in archive.infolist():
            if member.is_dir():
                continue
            target = (directory / member.filename).resolve()
            if not target.is_relative_to(tree) or target.exists():
                raise ValueError(f'Invalid Win16 archive member: {member.filename}')
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(archive.read(member))
    return tree


def unit_source(source_dir, unit):
    if unit in SUBDIR_CPP:
        return source_dir / SUBDIR_CPP[unit]
    return source_dir / (unit + ('.c' if unit == 'oregonsp' else '.cpp'))


def include_option(source_dir, sdk, unit):
    # Prefer the root wrapper over a nested header with the same name.
    roots = [source_dir, sdk]
    if unit in SUBDIR_CPP:
        roots.append(unit_source(source_dir, unit).parent)
    return '-I' + ';'.join(str(path) for path in roots)


def stage_bc5(root, destination, exe):
    """Expand the messages for the optional BC5 compiler comparison."""
    messages = cd_messages.messages(exe, 'win31_exe')
    for path in root.rglob('*'):
        if path.is_file() and path.suffix.lower() in ('.cpp', '.h', '.c', '.inl'):
            target = destination/path.relative_to(root)
            target.parent.mkdir(parents=True, exist_ok=True)
            text = path.read_bytes().decode('latin1')
            target.write_bytes(cd_messages.expand(text, messages).encode('latin1'))
    return destination
