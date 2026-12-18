"""Build a Win16 resource DLL and verify both CD resource sets with TLINK.

The separate EXE resource probe uses the same tiny DLL as a test container.
It does not implement or execute the original Win16 application.
"""
import argparse
from collections import Counter
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

from check_runtime import kernel_ordinals, runtime_report
from match_win16 import ROOT, check, compare_libmain, digest, word

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from recover_rc import pe_resources


def resources(image):
    """Return ordered NE (type, ordinal) -> (flags, sector-aligned payload)."""
    return read_resources(image)[0]


def read_resources(image):
    """Read resource records and their actual byte offsets in the image."""
    check(len(image) >= 64 and image[:2] == b'MZ', 'Expected a DOS header')
    ne = struct.unpack_from('<I', image, 60)[0]
    check(ne + 64 <= len(image) and image[ne:ne+2] == b'NE', 'Expected an NE image')
    segments = ne + word(image, ne + 0x22)
    count = word(image, ne + 0x1c)
    start = ne + word(image, ne + 0x24)
    end = ne + word(image, ne + 0x26)
    check(ne + 64 <= segments and segments + 8*count <= start and start + 4 <= end <= len(image),
          'Invalid NE resource directory')
    # Never treat code, runtime data or loader fixups as a resource payload.
    ranges = []
    alignment = word(image, ne + 0x32)
    check(alignment < 32, 'Bad NE alignment')
    for offset in range(segments, segments + 8*count, 8):
        sector, length, flags = struct.unpack_from('<3H', image, offset)
        if not sector:
            continue
        first = sector << alignment
        limit = first + (length or 65536)
        if flags & 0x100:
            check(limit + 2 <= len(image), 'Missing NE relocation count')
            limit += 2 + 8*word(image, limit)
        check(end <= first and limit <= len(image), 'Invalid NE segment extent')
        ranges.append((first, limit))
    shift = word(image, start)
    check(shift == 9, 'Expected CD resources in 512-byte sectors')
    cursor = start + 2
    result = {}
    offsets = {}
    while cursor + 2 <= end:
        kind = word(image, cursor)
        if not kind:
            check(cursor + 2 == end and result, 'Invalid end of resource directory')
            ranges.sort()
            check(all(b <= c for (_, b), (c, _) in zip(ranges, ranges[1:])),
                  'Overlapping NE resource or segment')
            return result, offsets
        check(cursor + 8 <= end, 'Truncated NE resource type')
        count = word(image, cursor + 2)
        cursor += 8
        check(kind & 0x8000 and count and cursor + 12*count <= end,
              'Unexpected NE resource type')
        for _ in range(count):
            first, length, flags, name, handle, usage = struct.unpack_from(
                '<6H', image, cursor)
            cursor += 12
            key = (kind & 0x7fff, name & 0x7fff)
            pos, size = first << shift, length << shift
            check(name & 0x8000 and key not in result and not handle and not usage,
                  'Invalid NE resource identifier')
            check(pos >= end and size and pos+size <= len(image), 'Invalid resource extent')
            ranges.append((pos, pos+size))
            result[key] = flags, image[pos:pos+size]
            offsets[key] = pos
    raise ValueError('Missing NE resource directory terminator')


def resource_names(entries):
    """Borland RT_NAMETABLE maps original string names to integer ordinals."""
    check((15, 1) in entries, 'Missing NE name table')
    table = entries[(15, 1)][1]
    names = {}
    seen = set()
    pos = 0
    while pos + 2 <= len(table) and word(table, pos):
        check(pos + 6 <= len(table), 'Truncated name table record')
        length, kind, index = struct.unpack_from('<HHH', table, pos)
        check(8 <= length <= len(table) - pos, 'Bad name table record length')
        # These CD images use numeric types and a NUL-terminated name.
        value = table[pos+7:pos+length-1]
        key = (kind, index & 0x7fff)
        check(table[pos+6] == table[pos+length-1] == 0 and value and b'\0' not in value
              and index & 0x8000 and key in entries and key not in names and (kind, value) not in seen,
              'Unexpected name table entry')
        seen.add((kind, value))
        names[key] = value
        pos += length
    check(pos + 2 <= len(table) and not any(table[pos:]), 'Invalid name table terminator')
    return names


def preload_sizes(entries, pe):
    """Use PE byte counts only for shared, completely verified Win16 preloads."""
    sizes = {}
    for key, (flags, payload) in entries.items():
        if not flags & 0x40:
            continue
        matches = [data for (kind, index, _), (_, data) in pe.items() if (kind, index) == key]
        check(len(matches) == 1, f'Missing or ambiguous Win95 preload for {key}')
        data, = matches
        check(len(payload)-512 < len(data) <= len(payload)
              and payload == data.ljust(len(payload), b'\0'), f'Win16 preload mismatch for {key}')
        sizes[key] = len(data)
    check(len(sizes) == 190, 'Unexpected number of shared EXE preloads')
    return sizes


def cd11_preload_sizes(entries):
    """Recover the 1995 preload lengths without a Win95 executable.

    NE resources occupy whole 512-byte sectors. The 8-bit pictures in
    this release end with a nonempty DWORD. Their final pixel row can
    have up to three pad bytes. Bitmap descriptors and raised rectangles
    are fixed records of five and four words respectively. These rules
    reproduce all 190 lengths independently recorded by the later PE.
    """
    sizes = {}
    counts = Counter()
    for key, (flags, payload) in entries.items():
        if not flags & 0x40:
            continue
        kind, _ = key
        counts[kind] += 1
        if kind == 10:  # RT_RCDATA, DWORD-aligned pixel rows
            size = (len(payload.rstrip(b'\0')) + 3) & ~3
        elif kind == 2002:  # bitmap position, dimensions and resource ID
            size = 10
        elif kind == 2010:  # raised panel rectangle
            size = 8
        else:
            raise ValueError(f'Unexpected Win16 preload type {kind}')
        check(len(payload)-512 < size <= len(payload) and not any(payload[size:]),
              f'Unexpected CD 1.1 preload extent for {key}')
        sizes[key] = size
    check(counts == {10: 106, 2002: 83, 2010: 1}, 'Unexpected CD 1.1 preload inventory')
    return sizes


def compare_layout(original, linked, entries, reference, offsets):
    """Check resource positions and all inter-resource gaps, allowing one base shift."""
    start = min(reference.values())
    end = max(pos+len(entries[k][1]) for k, pos in reference.items())
    delta = min(offsets.values()) - start
    aligned = sum(offsets[k] == pos+delta for k, pos in reference.items())
    return dict(base_delta=delta, relative_matches=aligned, bytes=end-start,
                relative_exact=aligned == len(entries) and
                original[start:end] == linked[start+delta:end+delta])


def write_res(entries, path, sizes=None):
    names = resource_names(entries)
    with path.open('wb') as stream:
        for (kind, index), (flags, payload) in entries.items():
            if kind == 15:
                # RLINK generates this table from the named records below.
                continue
            stream.write(struct.pack('<BH', 255, kind))
            if (kind, index) in names:
                stream.write(names[kind, index] + b'\0')
            else:
                stream.write(struct.pack('<BH', 255, index))
            # A PRELOAD bitmap's descriptor gives the exact pixel byte count.
            # Passing the entire final sector to RLINK adds another sector
            # after each aligned preload. Rows of 8-bit indices align to DWORDs.
            if sizes is not None and flags & 0x40:
                payload = payload[:sizes[kind, index]]
            elif kind == 10 and flags & 0x40 and (2002, index) in entries:
                descriptor = entries[2002, index][1]
                width, height, bitmap = struct.unpack_from('<3H', descriptor, 4)
                size = ((width + 3) & ~3) * height
                check(bitmap == index and len(payload)-512 < size <= len(payload)
                      and not any(payload[size:]), 'Invalid preloaded bitmap extent')
                payload = payload[:size]
            # MOVEABLE, PURE, PRELOAD and DISCARDABLE are the .res attributes.
            stream.write(struct.pack('<HI', flags & 0x1070, len(payload)))
            stream.write(payload)


def object_order(model, units, fileless_first, fileless_after_exit):
    objects = [f'c0d{model}', 'oregonsp', *units]
    if fileless_first:
        objects.remove('fileless')
        objects.insert(0, 'fileless')
    elif fileless_after_exit:
        objects.remove('fileless')
        objects.insert(objects.index('exit') + 1, 'fileless')
    return objects


def run_linker(dosbox, directory, model, units, fileless_first=False, fileless_after_exit=False,
               cd_link=False):
    objects = object_order(model, units, fileless_first, fileless_after_exit)
    # Expose only this new directory to DOS. The original game never runs.
    (directory/'OREGON.DEF').write_text(
        "LIBRARY OREGON\nDESCRIPTION 'OREGON.DLL'\nEXETYPE WINDOWS\n"
        "CODE PRELOAD MOVEABLE DISCARDABLE\nDATA PRELOAD FIXED SINGLE\n"
        "HEAPSIZE 4096\nEXPORTS\n WEP @1 RESIDENTNAME\n", encoding='ascii')
    output, resources = ('vendor.dll', '') if cd_link else ('oregon.dll', ',oregon.res')
    (directory/'link.rsp').write_text(
        '/Twd /c /s /A=512 /P=16 /V3.0 ' + ' '.join(objects) +
        f',{output},oregon.map,import cw{model},oregon.def{resources}\n',
        encoding='ascii', newline='\r\n')
    (directory/'headless.conf').write_text(
        '[sdl]\noutput=surface\nfullscreen=false\nshowmenu=false\n'
        '[dosbox]\nmemsize=32\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n'
        '[midi]\nmididevice=none\n[sblaster]\nsbtype=none\n', encoding='ascii')
    run_dos(dosbox, directory, 'link', ['tlink @link.rsp >link.txt'])
    if cd_link:
        from link_dll import link_cd_dll
        (directory/'RELEASE.DLL').write_bytes(link_cd_dll(directory, objects))
        run_dos(dosbox, directory, 'bind', [
            'rlink -V3.0 -fe tlink.dll oregon.res vendor.dll >control.txt',
            'rlink -V3.0 -fe oregon.dll oregon.res release.dll >bind.txt'])
    return (directory/'OREGON.DLL').read_bytes()


def run_dos(dosbox, directory, stage, commands):
    marker = 'linked.ok' if stage == 'link' else 'bound.ok'
    commands = ''.join(cmd + '\nif errorlevel 1 goto finish\n' for cmd in commands)
    (directory/(stage+'.bat')).write_text(
        f'@echo off\n{commands}echo ok>{marker}\n:finish\nexit\n',
        encoding='ascii', newline='\r\n')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    with (directory/'dosbox.log').open('ab') as log:
        subprocess.run([dosbox, '-silent', '-fastlaunch', '-nomenu', '-nogui',
                        '-noautoexec', '-noconsole', '-conf', 'headless.conf',
                        '-c', f'mount c "{directory}"', '-c', 'c:', '-c', stage+'.bat',
                        '-c', 'exit'], cwd=directory, env=env, timeout=120, check=True,
                       stdout=log, stderr=subprocess.STDOUT)
    check((directory/marker).is_file(), f'DOS {stage} failed. See the logs in {directory}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bin-dir', type=Path, required=True, help='BC5 BIN directory')
    parser.add_argument('--lib-dir', type=Path, required=True, help='Borland LIB directory')
    parser.add_argument('--include-dir', type=Path,
                        help='Borland headers for callback registration (default: BIN/../INCLUDE)')
    parser.add_argument('--dosbox', type=Path, required=True, help='DOSBox-X SDL2 executable')
    parser.add_argument('--original-dir', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN')
    preloads = parser.add_mutually_exclusive_group()
    preloads.add_argument('--cd11-preloads', action='store_true',
                          help='Read the Win16 preloads directly from CD 1.1')
    preloads.add_argument('--win95-exe', type=Path,
                          help='Verify shared preloads against Oregon32.exe and recover their byte lengths')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/otwin16')
    startup_options = parser.add_mutually_exclusive_group()
    startup_options.add_argument('--medium-model', action='store_true',
                                 help='Compare the BC5 medium startup and CWM.LIB with the CD')
    startup_options.add_argument('--bc31', action='store_true',
                                 help='Use the 1992 Borland large-model DLL startup and CD object order')
    parser.add_argument('--cd-link', action='store_true',
                        help='Link from OMF with the CD NE header conventions')
    order = parser.add_mutually_exclusive_group()
    order.add_argument('--fileless-first', action='store_true',
                       help='Link the medium-model near I/O initializer before LibEntry')
    order.add_argument('--fileless-after-exit', action='store_true',
                       help='Preserve the CD order of the medium-model C routines')
    parser.add_argument('--require-exact', action='store_true', help='Fail if the full DLL differs')
    args = parser.parse_args()
    split_exit = args.medium_model or args.bc31
    if args.cd_link and not split_exit:
        parser.error('--cd-link requires --bc31 or --medium-model')
    if args.fileless_first and not args.medium_model:
        parser.error('--fileless-first requires --medium-model')
    if args.fileless_after_exit and not split_exit:
        parser.error('--fileless-after-exit requires --bc31 or --medium-model')
    if args.bc31:
        args.fileless_after_exit = True
        check(digest((args.lib_dir/'C0DL.OBJ').read_bytes()) ==
              'b24a6791e120672c1541a6873a491a2a55230bfb2c2cd36665fb6d81ca144700',
              'Expected the 1992 Borland C++ 3.1 C0DL.OBJ')
    args.output_dir.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(prefix='ne-', dir=args.output_dir.resolve()))
    print(root, flush=True)
    dosbox = args.dosbox.resolve(strict=True)
    compiler = (args.bin_dir/'BCC.EXE').resolve(strict=True)
    model = 'm' if args.medium_model else 'l'
    memory = '-m' + model
    startup = f'C0D{model.upper()}.OBJ'
    library = f'CW{model.upper()}.LIB'
    source = ROOT/'src/otwin16/oregonsp.c'
    subprocess.run([compiler, '-c', '-a1', memory, '-v', '-O-', '-tWD', source],
                   check=True, cwd=root)
    # The resource DLL uses the older 8086-compatible runtime calling convention.
    common = ['-I' + str(source.parent), '-a2', memory, '-zC_TEXT',
              '-x-', '-RT-', '-1-', '-tWE', '-O', '-Z']
    # BCC's -Fc resolves the table in exit.c to atexit.c's storage.
    fileless = common + ['-k-']
    if args.fileless_first:
        # This code-only object precedes C0DM. Name its empty data segments
        # as C0DM does so NULL stays first in DGROUP, ahead of the BSS.
        fileless += ['-zR_FARDATA', '-zTFAR_DATA', '-zD_FARBSS', '-zBFAR_BSS']
    if split_exit:
        headers = (args.include_dir or args.bin_dir.parent/'INCLUDE').resolve()
        if not (headers/'dos.h').is_file():
            parser.error('Callback registration needs Borland DOS.H. Set --include-dir to its directory.')
        callbacks = common + ['-k-', '-DOTWIN_SPLIT_EXIT']
        units = {'fileless': fileless, 'atexit': callbacks + ['-I' + str(headers)],
                 'exit': callbacks + ['-Fc']}
    else:
        units = {'exit': common + ['-k-'], 'fileless': fileless}
    units['ioinit'] = common + ['-k-', '-zR_INIT_', '-zTINITDATA']
    units['wep'] = common + ['-k']
    runtime = {}
    for unit, flags in units.items():
        path = source.with_name(unit + '.c')
        subprocess.run([compiler, '-c', *flags, path], check=True, cwd=root)
        runtime[unit] = dict(source_sha256=digest(path.read_bytes()), flags=flags)
    obj = root/'oregonsp.obj'
    libmain = obj.read_bytes()
    dll = (args.original_dir/'OREGONSP.DLL').read_bytes()
    report = dict(memory_model='medium' if args.medium_model else 'large',
                  bc31=args.bc31,
                  fileless_first=args.fileless_first,
                  fileless_after_exit=args.fileless_after_exit,
                  runtime_inputs={k: digest(source.with_name(k).read_bytes())
                                  for k in ('atexit.h', 'atexit.c')},
                  compiler_sha256=digest(compiler.read_bytes()),
                  source_sha256=digest(source.read_bytes()),
                  runtime=runtime, resources={}, tools={})
    if split_exit:
        report['runtime_inputs']['dos.h'] = digest((headers/'dos.h').read_bytes())
    for label, original in [('dll', dll), ('exe-probe', (args.original_dir/'OREGON.EXE').read_bytes())]:
        directory = root/label
        directory.mkdir()
        for folder, files in [(args.bin_dir, ('TLINK.EXE', 'RLINK.EXE', 'RTM.EXE', 'DPMI16BI.OVL')),
                              (args.lib_dir, (startup, library, 'IMPORT.LIB'))]:
            for name in files:
                shutil.copyfile(folder/name, directory/name)
                report['tools'][name] = digest((directory/name).read_bytes())
        shutil.copyfile(obj, directory/'OREGONSP.OBJ')
        for unit in units:
            shutil.copyfile(root/(unit + '.obj'), directory/(unit.upper() + '.OBJ'))
        entries, reference = read_resources(original)
        sizes = None
        if label == 'exe-probe' and args.win95_exe:
            win95 = args.win95_exe.read_bytes()
            sizes = preload_sizes(entries, pe_resources(win95)[0])
            report['win95_exe_sha256'] = digest(win95)
        if label == 'exe-probe' and args.cd11_preloads:
            from check_bc31_link import CD_EXE
            check(digest(original) == CD_EXE, 'Unexpected CD 1.1 executable')
            sizes = cd11_preload_sizes(entries)
        write_res(entries, directory/'oregon.res', sizes)
        if label == 'exe-probe' and args.cd11_preloads:
            # Require the complete resource stream from the independent
            # Win95 length check, including zero pixels and row padding.
            check(digest((directory/'oregon.res').read_bytes()) ==
                  'f5e6b999b5f8376dd9cad61051252a417aa965a555829b21c1391aa4ad6a1def',
                  'CD 1.1 resources differ from the shared Win16 stream')
        linked = run_linker(dosbox, directory, model, units, args.fileless_first,
                            args.fileless_after_exit, args.cd_link and label == 'dll')
        rebuilt, offsets = read_resources(linked)
        check(entries == rebuilt and list(entries) == list(rebuilt),
              f'{label} resource order, identity, flags or sector payload mismatch')
        check(compare_libmain(linked, libmain)['ne_code']['exact'], 'Unexpected linked LibMain')
        layout = compare_layout(original, linked, entries, reference, offsets)
        if sizes is not None or label == 'dll':
            check(layout['relative_exact'], f'{label} resource spacing mismatch')
        report['resources'][label] = dict(original_sha256=digest(original),
            layout=layout, shared_preloads=len(sizes or {}),
            count=len(entries), by_type=Counter(kind for kind, _ in entries),
            sector_bytes=sum(len(data) for _, data in entries.values()),
            named_entries=len(resource_names(entries)), round_trip_exact=True)
        print(f'{label} verified all {len(entries)} NE resources')
        if label == 'dll':
            ne = struct.unpack_from('<I', dll, 60)[0]
            start = ne + word(dll, ne + 0x24)
            end = ne + word(dll, ne + 0x26)
            check(dll[start:end] == linked[start:end], 'DLL resource locations changed')
            differences = abs(len(dll)-len(linked)) + sum(a != b for a,b in zip(dll, linked))
            runtime_functions = runtime_report(dll, linked, (directory/'OREGON.MAP').read_text(),
                                               expected_startup=startup,
                                               fileless_first=args.fileless_first,
                                               fileless_after_exit=args.fileless_after_exit)
            if split_exit:
                check(runtime_functions['_atexit']['exact'], 'Unexpected callback registration')
            if args.bc31:
                check(runtime_functions['__GetDGROUP']['owner'] == 'CD startup',
                      'Unexpected Borland 3.1 startup layout')
            report['dll'] = dict(runtime_functions=runtime_functions,
                                 original_kernel_ordinals=kernel_ordinals(dll),
                                 linked_kernel_ordinals=kernel_ordinals(linked),
                                 original_bytes=len(dll), linked_bytes=len(linked),
                                 linked_sha256=digest(linked), differences=differences,
                                 resource_directory_exact=True,
                                 exact=dll == linked)
            if args.cd_link:
                from link_dll import verify_bound_link
                report['dll']['cd_link'] = verify_bound_link(directory)
            print(f'Whole DLL exact={dll == linked}, {differences} differing bytes, '
                  f'{len(dll)} original and {len(linked)} rebuilt bytes')
    (root/'report.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    return int(args.require_exact and not report['dll']['exact'])


if __name__ == '__main__':
    raise SystemExit(main())
