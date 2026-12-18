"""Build and verify the Windows 3.1 release. Paths start at the repository root."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

from check_bc31_link import CD_EXE
from match_win16 import ROOT, check, digest
from package_bc31_symbols import NE_SHA, NE_SIZE


TOOLS = Path(__file__).resolve().parent
CD = ROOT/'Sample/Oregon Trail CD'
CD_DLL = '54de3d5145545683510b84cc42396ec7ac675724536cbfc601458c58bfa6143b'


def run(script, *args):
    subprocess.run([sys.executable, '-B', TOOLS/script, *args], cwd=ROOT, check=True)


def build(script, output, *args):
    # Each driver prints its fresh build directory before running any tools.
    # Follow this invocation's output even if another build runs concurrently.
    command = [sys.executable, '-B', TOOLS/script, '--output-dir', output, *args]
    with subprocess.Popen(command, cwd=ROOT, stdout=subprocess.PIPE,
                          env=dict(os.environ, PYTHONIOENCODING='utf-8'),
                          encoding='utf-8', errors='replace') as process:
        first = process.stdout.readline()
        print(first, end='', flush=True)
        for line in process.stdout:
            print(line, end='', flush=True)
        if process.wait():
            raise subprocess.CalledProcessError(process.returncode, command)
    directory = Path(first.rstrip('\r\n'))
    check(directory.parent == output and directory.is_dir(),
          f'{script} did not report its build directory under {output}')
    return directory


def verify_exe(directory, original):
    exe = directory/'link/OREGON.EXE'
    run('check_bc31_link.py', exe, '--original', original, '--browser-dir', directory/'modules',
        '--require-recovered-debug')
    report = json.loads((directory/'build.json').read_text(encoding='utf-8'))
    linked = report['linked']
    image = report['image']
    data = exe.read_bytes()
    check(report['original_sha256'] == CD_EXE and image['sha256'] == digest(data),
          'The link report does not describe the rebuilt EXE and CD original')
    check(linked['scopes'] == linked['same_address_and_bytes'] == 545,
          'Expected 545 complete Win16 functions at their CD addresses')
    check(image['exact_before_debug'] and image['linked_debug'] == image['original_debug']
          == NE_SIZE and digest(data[:NE_SIZE]) == NE_SHA,
          f'Expected {NE_SIZE:,} identical bytes before the Borland debug directory')
    print(f'Verified {exe} with compiler-generated debug information.', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bc31-bin', type=Path, help='3.1 DOS compiler and linker')
    parser.add_argument('--bc31-include', type=Path, help='3.1 headers')
    parser.add_argument('--bc31-lib', type=Path, required=True)
    parser.add_argument('--ide-kit', type=Path,
                        help='Also compile the file-scope build with the DOS IDE from BCPP31.ZIP')
    parser.add_argument('--bc5-bin', type=Path, required=True)
    parser.add_argument('--bc5-include', type=Path, required=True)
    parser.add_argument('--dosbox', type=Path, required=True, help='DOSBox-X SDL2 executable')
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--cd11-dir', type=Path, help='OTWIN folder on the 1995 CD without Win95')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--dll-only', action='store_true', help='Stop after the resource DLL check')
    mode.add_argument('--preserve-symbols', action='store_true',
                      help='Also produce a separate release EXE with original CD symbols')
    args = parser.parse_args()
    if not args.dll_only and not (args.bc31_bin and args.bc31_include):
        parser.error('Building the EXE requires --bc31-bin and --bc31-include')

    if args.ide_kit is not None:
        if args.dll_only:
            parser.error('--ide-kit requires the EXE build')
        if not args.ide_kit.is_file():
            parser.error(f'Borland IDE kit not found at {args.ide_kit}')

    output = (ROOT/args.output_dir).resolve()
    originals = args.cd11_dir or CD/'OTWIN'
    exe_reference = originals/'OREGON.EXE'
    # The 1995 CD lacks Win95. Verify its resource lengths against the
    # same complete .res digest instead of requiring a later disc.
    preloads = ['--cd11-preloads'] if args.cd11_dir else ['--win95-exe', CD/'OTWIN32/Oregon32.exe']
    resources = build('build_resources.py', output, '--bc31', '--cd-link', '--require-exact',
                      '--bin-dir', args.bc5_bin, '--include-dir', args.bc5_include,
                      '--lib-dir', args.bc31_lib, '--dosbox', args.dosbox,
                      '--original-dir', originals, *preloads)
    dll = resources/'dll/OREGON.DLL'
    check(digest(dll.read_bytes()) == CD_DLL, 'Unexpected Win16 resource DLL')
    print(f'Verified {dll} against the complete CD DLL.', flush=True)
    if args.dll_only:
        return

    directory = build('build_bc31.py', output, '--cd-link', '--browser', '--cd-names', '--cd-globals',
                      '--bin-dir', args.bc31_bin, '--include-dir', args.bc31_include,
                      '--lib-dir', args.bc31_lib, '--bc5-include-dir', args.bc5_include,
                      '--rlink', args.bc5_bin/'RLINK.EXE', '--dosbox', args.dosbox,
                      '--original-dir', originals, '--res', resources/'exe-probe/oregon.res')
    verify_exe(directory, exe_reference)
    for profile, image, objects in (('link', 'link', 'modules'),
                                    ('names', 'names', 'names'),
                                    ('globals', 'globals/link', 'globals/modules')):
        run('check_bc31_types.py', directory/image/'OREGON.EXE', '--original', exe_reference,
            '--objects', directory/objects,
            '--report', directory/(profile+'-types.json'), '--require-recovered',
            'globals' if profile == 'globals' else 'standard')
    run(TOOLS.parent/'check_readability.py', '--bc31-modules', directory/'modules',
        '--output', directory/'readability.json')
    run(TOOLS.parent/'check_readability.py', '--bc31-modules', directory/'globals/modules',
        '--output', directory/'globals/readability.json')
    run('check_bc31_names.py', directory, '--original', exe_reference, '--self-test')
    run('check_bc31_globals.py', directory, '--original', exe_reference, '--self-test')
    if args.ide_kit is not None:
        # The DOS IDE records a single uppercase spelling of each source
        # name. Compare every object against the BCC run before linking it.
        ide = build('check_bc31_ide.py', output, directory/'globals',
                    '--kit', args.ide_kit, '--dosbox', args.dosbox, '--original-dir', originals)
        exe = ide/'link/OREGON.EXE'
        run('check_bc31_types.py', exe, '--original', exe_reference, '--objects', ide/'modules', '--report',
            ide/'globals-types.json', '--require-recovered', 'globals')
        run('check_bc31_layout.py', exe, '--original', exe_reference, '--report', ide/'debug-layout.json')
        print(f'Verified {exe} with DOS IDE symbols.', flush=True)
        run('check_bc31_declarations.py', ide, '--self-test')
        print(f"Verified complete CD match with C declarations: {ide/'abi/OREGON.EXE'}", flush=True)
    if args.preserve_symbols:
        symbols = directory/'OREGON.TDS'
        run('package_bc31_symbols.py', 'extract', exe_reference, symbols)
        run('package_bc31_symbols.py', 'package', directory, symbols)


if __name__ == '__main__':
    main()
