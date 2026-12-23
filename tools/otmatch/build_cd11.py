"""Rebuild the two games on the 1995 hybrid CD with the existing source trees."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import tempfile

import mac_resource_fork as resource
from check_mac_scopes import CD_SHA256, ROOT, mac_resources, require


# The disc label, the Macintosh application's vers resource and the Win16
# version string have independent meanings. Identify the actual game files.
FILES = {
    'OTWIN/OREGON.EXE': '23adb17ea40a7590593b188d789ddc54d4af9dead4546b310b92bf9edc81a724',
    'OTWIN/OREGONSP.DLL': '54de3d5145545683510b84cc42396ec7ac675724536cbfc601458c58bfa6143b',
    'Macintosh/resource/Oregon Trail CD': '6e1753f7f4360a44a45fbdfdb10d4be1ba79e7e9fe20fc4b3dc80fd89bb93564',
}


def read_disc(disc):
    originals = {key: (disc/key).read_bytes() for key in FILES}
    for key, data in originals.items():
        require(sha256(data).hexdigest() == FILES[key], f'Unexpected CD 1.1 reference {key}')
    require((disc/'Macintosh/data/Oregon Trail CD').read_bytes() == b'',
            'Unexpected Macintosh application data')
    return originals


def mac_reference(original, runtime):
    """Supply the existing CD verifier with its exact comparison image.

    The older application differs in six bytes, all in the two saved
    Finder positions. Regenerate the complete header from SDK objects
    and HFS metadata. This temporary input is for comparison and asset
    extraction only. The build links all 28 program resources from source
    and libraries before packaging either application.
    """
    entries, _ = resource.catalog(original)
    expected = resource.archive_header(entries, runtime, location=(-1, -1))
    resource.verify_header(expected, original)
    reference = resource.archive_header(entries, runtime) + original[resource.DATA_START:]
    require(sha256(reference).hexdigest() == CD_SHA256, 'Different Macintosh comparison image')
    return reference


def single(root, pattern):
    # Do not silently take an old build when a compiler was run more than once.
    files = list(root.glob(pattern))
    require(len(files) == 1, f'Expected one {pattern} under {root}')
    return files[0]


def mac_game(compiled, original, runtime):
    """Link the 1995 archive with the Finder icon in its unplaced state."""
    require(sha256(compiled).hexdigest() == CD_SHA256, 'Incomplete Mac CD rebuild')
    entries, _ = resource.catalog(compiled)
    bodies = {key: data for key, (_, data) in mac_resources(compiled).items()
              if key[0] in resource.PROGRAM}
    require(len(bodies) == 28, 'Missing Macintosh program resources')
    # Two copies of the Finder coordinates live in the reserved header.
    # The rest of the file is identical, including its Resource Manager map.
    header = resource.archive_header(entries, runtime, location=(-1, -1))
    built, report = resource.assemble(original, bodies, header, application=entries)
    require(report['complete'] and report['linked_resource_bytes'] == 191944
            and built[256:] == compiled[256:], 'Incomplete 1995 Mac application')
    return built


def verify(originals, win16, mac, runtime, destination):
    exe, dll, fork = FILES
    rebuilt = {
        exe: single(win16, 'ide-*/abi/OREGON.EXE').read_bytes(),
        dll: single(win16, 'ne-*/dll/OREGON.DLL').read_bytes(),
        fork: mac_game(single(mac, 'mac-*/Oregon Trail CD.rsrc').read_bytes(),
                       originals[fork], runtime),
    }
    report = {}
    for name, data in rebuilt.items():
        require(data == originals[name], f'Different bytes in {name}')
        report[name] = dict(bytes=len(data), sha256=sha256(data).hexdigest())
    destination.mkdir(exist_ok=False, parents=True)
    for name, data in rebuilt.items():
        path = destination/name
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(data)
        require(path.read_bytes() == originals[name], f'Write failed for {name}')
        print(f'{name}: {len(data):,} bytes identical')
    (destination/'Macintosh/data').mkdir()
    (destination/'Macintosh/data/Oregon Trail CD').write_bytes(b'')
    (destination/'comparison.json').write_text(json.dumps(report, indent=2)+'\n', encoding='ascii')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--disc', type=Path, required=True, help='Expanded CD 1.1 with both HFS forks')
    parser.add_argument('--make', default='mingw32-make')
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--runtime-dir', type=Path, required=True)
    args = parser.parse_args()
    disc = args.disc.resolve()
    originals = read_disc(disc)
    runtime = (args.runtime_dir/'Runtime323.o').read_bytes()
    reference = mac_reference(originals['Macintosh/resource/Oregon Trail CD'], runtime)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(dir=args.output_dir.resolve(), prefix='cd11-'))
    print(work, flush=True)
    make = [args.make, '-f', 'src/MAKEFILE', 'reconstruct', 'OUT='+work.as_posix()]
    subprocess.run([*make, 'TARGET=win16', 'COMPILER=bc31ide',
                    'WIN16_CD11='+(disc/'OTWIN').as_posix()], cwd=ROOT, check=True)
    # Keep the comparison input separate from all compiler outputs.
    with tempfile.TemporaryDirectory(prefix='cd11-reference-') as folder:
        path = Path(folder)/'comparison.rsrc'
        path.write_bytes(reference)
        subprocess.run([*make, 'TARGET=mac', 'COMPILER=mpwc', 'MAC_REQUIRE_COMPLETE=1',
                        'MAC_FORK='+path.as_posix(), 'MAC_CD=',
                        'MPW_LIBS='+args.runtime_dir.resolve().as_posix()],
                       cwd=ROOT, check=True)
    verify(originals, work/'win16', work/'mac', runtime, work/'game')
    print('Verified the Win16 game, its resource DLL and the complete Macintosh CD application.')


if __name__ == '__main__':
    main()
