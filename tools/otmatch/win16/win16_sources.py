"""Win16 source paths for the compiler, linker and source audits."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import cd_messages

# Translation units in Win16 subdirectories, relative to the source root.
SUBDIR_CPP = {'supply': 'trail/supply.cpp'}

# BC5 starts nested quoted includes at the include root. These two units
# include files which in turn refer to siblings by basename.
SUBDIR_INCLUDES = {'trvdlg': 'trail', 'store': 'trade'}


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
