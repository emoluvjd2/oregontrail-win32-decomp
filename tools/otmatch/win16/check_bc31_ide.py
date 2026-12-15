"""Compare Win16 objects from the Borland C++ 3.1 DOS IDE and BCC.

Uses a completed --browser --cd-link build for the staged files, independent
BCC object checks and a baseline EXE. The IDE's per-file Build command
also attempts a standalone link. The optional Compile command stops after
each object. Both paths require complete OMF comparisons before TLINK.
The game is never run.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from types import SimpleNamespace
import zipfile

import build_bc31 as bc
from check_bc31_link import CD_EXE, check_recovered_debug, compare
from dump_otwin16_debug import BorlandDebug
from match_win16 import ROOT, check, digest, omf_records

SDK = {'BC.EXE': '9e4cb697c65bb57f8faf469d06c0b50c6266bc10a9e1b166030e458b75b08a31',
       'TCHELP.TCH': '4985309af1bf24bf8031f8b466a531ca511940ff3863d1a3e8308e60385deb24'}

# IDE-created project files before the first Build. BC updates its own
# TCDEF.DPR during /b. Keep the original settings separate for reuse.
PROFILES = {
    'windows': ('3330951d04998e75c85e9bf5ddb0446ace4a21b129e249a81120c994c92abce2',
                'f10 o a a enter f10 o c c l enter f10 o c a tab tab down down down b enter'),
    'win386': ('9b421294d764bbcc8881928251c48703bddde0a52a3d8982ae01186a15c13297',
               'f10 o d home delete c home s r c semicolon enter'),
    'win286': ('cb6d259b2b21c2f9294645f62c9dc67693ef9f9993a8dfbae18c6a4097aa1080',
               'f10 o c a tab tab up enter'),
    'oregon': ('35627e8f4a90c86e48ba290f8e624268d1693c9317c7fcee2971d9f1c4298038',
               'f10 o c n 8 T E X T B enter'),
}
GROUPS = {'win386': [m for m in bc.MODULES if m not in ('RIVMODEL', 'OREGON')],
          'win286': ['RIVMODEL'], 'oregon': ['OREGON']}


def launch(dosbox, folder, commands, *, interactive=False, timeout=None):
    config = bc.CONFIG.replace('[dos]', '[dos]\ndos idle api=false\nhard drive data rate limit=0')
    if interactive:
        # Keep the guest menu pace independent of the host's CPU load.
        config = config.replace('cycles=max', 'cycles=fixed 17000')
    bc.write(folder/'ide.conf', config)
    lines = ['@echo off', 'set PATH=C:\\;%PATH%', 'set TEMP=C:\\', *commands, 'echo done>done.txt', 'exit']
    check(all(len(line) < 126 for line in lines), 'DOS command too long')
    bc.write(folder/'ide.bat', '\n'.join(lines)+'\n')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               TEMP=str(folder), TMP=str(folder))
    with (folder/'ide.log').open('wb') as log:
        subprocess.run([dosbox, '-silent', '-fastlaunch', '-nomenu', '-nogui', '-noautoexec',
                        '-noconsole', '-conf', 'ide.conf', '-c', f'mount c "{folder}"', '-c', 'c:',
                        '-c', 'config -securemode', '-c', 'ide.bat', '-c', 'exit'],
                       cwd=folder, env=env, timeout=timeout or (90 if interactive else 600),
                       stdout=log, stderr=subprocess.STDOUT, check=True,
                       creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    check((folder/'done.txt').is_file(), f'Incomplete IDE batch: {folder}')


def tools(args, folder, interactive=False):
    folder.mkdir()
    bc.stage_tools(SimpleNamespace(bin_dir=args.build/'modules'), folder)
    with zipfile.ZipFile(args.kit) as kit:
        for name, expected in SDK.items():
            if name == 'BC.EXE' or interactive:
                data = kit.read('BIN/'+name)
                check(digest(data) == expected, f'Unexpected SDK file: {name}')
                (folder/name).write_bytes(data)


def settings(root, name):
    path = root/name/'TCDEF.DPR'
    check(digest(path.read_bytes()) == PROFILES[name][0], f'Unexpected IDE settings: {path}')
    return path


def configure(args, root):
    # Windows application, large model, 386, browser information.
    # Set SRC;C:\BORLANDC\INCLUDE on a separate pass (DOS command limit).
    # RIVMODEL selects 286. OREGON alone needs code segment _TEXTB. The
    # French keyboard offers an unshifted underscore on 8 and Q on A.
    parents = {'win386': 'windows', 'win286': 'win386', 'oregon': 'win386'}
    # A busy host can delay both startup and the menus between keystrokes.
    timings = ((3, 0.35), (6, 0.4), (9, 0.5))
    for name, (expected, keys) in PROFILES.items():
        folder = root/name
        quit_key = 'a' if name == 'oregon' else 'q'
        # Allow the save dialog to close before requesting Quit. Sometimes
        # the IDE misses the last key even after writing the complete file.
        pause = ', , , ' if name == 'oregon' else ', '
        for delay, pace in timings:
            tools(args, folder, interactive=True)
            project = folder/'TCDEF.DPR'
            if name in parents:
                shutil.copy2(settings(root, parents[name]), project)
            commands = ['keyb fr >key.txt'] if name == 'oregon' else []
            commands += [f'autotype -w {delay} -p {pace} esc {keys} f10 o s enter {pause}f10 f {quit_key}',
                         'bc']
            try:
                launch(args.dosbox, folder, commands, interactive=True, timeout=45)
            except subprocess.TimeoutExpired:
                # A missed startup key can leave no project or just the
                # parent profile. Keep the failed session for diagnosis
                # and give the IDE more time to open in a clean directory.
                if not project.is_file() or digest(project.read_bytes()) != expected:
                    if delay == timings[-1][0]:
                        raise
                    failed = Path(tempfile.mkdtemp(prefix='timeout-', dir=root.parent))/name
                    folder.rename(failed)
                    print('Retrying IDE settings after timeout in', failed, flush=True)
                    continue
                print('IDE timed out after saving verified settings for', name, flush=True)
            break
        print('Generated', settings(root, name), flush=True)


def compile_group(args, root, profiles, profile, units):
    folder = root/(units[0] if args.compile_only else profile)
    tools(args, folder, interactive=args.compile_only)
    shutil.copy2(settings(profiles, profile), folder/'TCDEF.DPR')
    source = args.build/'modules'
    for path in source.glob('*.h'):
        shutil.copy2(path, folder/path.name)
    for directory in ('src', 'BORLANDC'):
        shutil.copytree(source/directory, folder/directory)
    commands = []
    for name in units:
        shutil.copy2(source/(name+'.cpp'), folder/(name+'.CPP'))
        if args.compile_only:
            # Dismiss the startup dialog, choose Compile > Compile, close
            # the status dialog and exit. Each job starts with a fresh
            # project so a previous IDE session cannot select another file.
            # Allow the large modules time to finish before dismissal.
            commands.append('autotype -w 2 -p 0.15 esc f10 c c' + ' ,' * 34 + ' esc f10 f q')
            commands.append(f'bc {name}.CPP')
        else:
            commands.append(f'bc /b {name}.CPP >{name}.txt')
    launch(args.dosbox, folder, commands, interactive=args.compile_only,
           timeout=25 if args.compile_only else None)
    return folder


def check_obj(before, after, name):
    """Allow capitalization of OMF file-name fields only, at the recorded widths."""
    old, new = list(omf_records(before)), list(omf_records(after))
    check(len(old) == len(new), f'Changed OMF record count: {name}')
    check(new[0] == (0x80, bytes([len(name)+4]) + (name+'.CPP').encode('ascii')),
          f'Wrong THEADR: {name}')
    changed = 0
    for index, ((left, a), (right, b)) in enumerate(zip(old, new)):
        message = f'Unexpected OMF difference in {name} record {index}'
        check(left == right, message)
        if a == b:
            continue
        if left == 0x80:                       # THEADR
            pos, tail = 0, 0
        elif left == 0x88 and a[:2] == b'\0\xe8':  # Source index before name
            pos, tail = 3, 4
        elif left == 0x88 and a[:2] == b'\0\xe9':  # DOS time before name
            pos, tail = 6, 0
        else:
            raise ValueError(message)
        check(len(a) > pos and len(a) == len(b), message)
        end = pos+1+a[pos]
        path = b[pos+1:end]
        check(end + tail == len(a) and a[:pos+1] == b[:pos+1] and a[end:] == b[end:]
              and path.endswith((b'.CPP', b'.H')) and a[pos+1:end].upper() == path, message)
        changed += 1
    return dict(records=len(old), uppercase_paths=changed, sha256=digest(after))


def validate_objects(build, folders, root, manifest, *, compile_only):
    target = root/'modules'
    target.mkdir()
    objects = {}
    for name in bc.MODULES:
        folder = folders[name]
        check((folder/'done.txt').read_text().strip() == 'done', f'Incomplete group: {folder}')
        if compile_only:
            check(not (folder/(name+'.EXE')).exists(), f'Unexpected standalone image: {name}')
        else:
            lines = (folder/(name+'.txt')).read_text('cp437').splitlines()
            check(lines[:1] == [f'Compiling {name}.CPP:'] and
                  all(line.startswith('Warning ') for line in lines[1:-3]) and
                  lines[-3:] == [f'Linking {name}.EXE:',
                                'Linker Warning: No module definition file specified: using defaults',
                                "Linker Error: Unable to open file 'C0WL.OBJ'"],
                  f'Unexpected IDE diagnostics: {name}')
        filename = name+'.obj'
        baseline = (build/'modules'/filename).read_bytes()
        check(digest(baseline) == manifest['modules']['objects'][name.lower()],
              f'Stale BCC object: {name}')
        obj = folder/filename
        objects[name] = check_obj(baseline, obj.read_bytes(), name)
        shutil.copy2(obj, target/filename)
    check(set(objects) == set(bc.MODULES), 'Incomplete object set')
    return objects


def measure(cd, data):
    debug = BorlandDebug(data, command_link=True, browser_link=True)
    names = [s for s in debug.names if s.upper().endswith('.CPP')]
    return dict(size=len(data), sha256=digest(data), names=len(debug.names)-1,
                cpp=names, differing=sum(x != y for x, y in zip(cd, data)) + abs(len(cd)-len(data)))


def check_global_tables(cd, data):
    """Require the original contiguous tables and reject unrelated name shifts."""
    original = BorlandDebug(cd)
    rebuilt = BorlandDebug(data, command_link=True, browser_link=True)
    start = cursor = original.spans['modules'][0]
    for name in ('modules', 'sources', 'lines', 'scopes', 'units', 'groups'):
        a, b = original.spans[name]
        check(a == cursor and rebuilt.spans[name] == (a, b) and cd[a:b] == data[a:b],
              f'Changed IDE debug table {name}')
        cursor = b

    # Only the two RNDEVENT bounds and the scene count still change
    # places. Check their actual spellings, including case, in both files.
    names = original.names
    first = names.index('scenesperevent')
    block = names[first:first+3]
    check(block == ['scenesperevent', 'lastevent', 'firstevent'], 'Wrong CD event names')
    rotated = names[:first] + block[1:] + block[:1] + names[first+3:]
    check(rebuilt.names == names or rebuilt.names == rotated, 'Changed IDE debug names')
    return dict(offset=start, matching_bytes=cursor-start, names=len(names)-1,
                displaced_names=0 if rebuilt.names == names else len(block))


def link_and_check(args, root, folders, manifest, cd, baseline):
    objects = validate_objects(args.build, folders, root, manifest, compile_only=args.compile_only)
    folder = args.build/'link'
    options = SimpleNamespace(dosbox=args.dosbox, bin_dir=folder, lib_dir=folder,
                              rlink=folder/'RLINK.EXE', res=folder/'oregon.res', cd_link=True)
    file_globals = manifest.get('file_globals', False)
    linked = bc.link(options, root, file_globals=file_globals)
    data = (root/'link/OREGON.EXE').read_bytes()
    image = bc.compare(cd, root/'link')
    check(image['exact_before_debug'], 'Changed executable before NB02')
    report = compare(cd, data, browser=args.build/'modules')
    check_recovered_debug(report, file_globals=file_globals)
    check(report['same_address_and_bytes'] == report['scopes'] == 545, 'Code regression')
    bcc, ide = measure(cd, baseline), measure(cd, data)
    check(sorted(ide['cpp']) == sorted(n+'.CPP' for n in bc.MODULES), 'Unexpected IDE unit names')
    check(sorted(bcc['cpp']) == sorted(ide['cpp'] + [s.lower() for s in ide['cpp']]),
          'Expected both CPP spellings in the BCC control')
    summary = dict(tools=SDK, settings={k: v[0] for k, v in PROFILES.items()},
                   objects=objects, link=linked, image=image, bcc=bcc, ide=ide, browser=report['browser'])
    summary['compile_only'] = args.compile_only
    if file_globals:
        summary['global_tables'] = check_global_tables(cd, data)
        # Make a second set of inputs from the IDE objects. Keep the original
        # link above as the independent control for code and debug recovery.
        abi = bc.link(options, root, file_globals=True, c_declarations=True)
        output = root/'abi/OREGON.EXE'
        generated = output.read_bytes()
        check(generated == cd and digest(generated) == CD_EXE,
              f'C declaration link differs from CD: {output}')
        summary['abi'] = dict(link=abi, size=len(generated), sha256=digest(generated),
                              exact=True, symbols='TLINK from C declaration bindings')
        print(f'Verified all {len(generated):,} bytes of {output} with C declaration bindings.')
    if 'names' in manifest:
        from check_bc31_names import verify_link
        named = bc.link(options, root, cd_names=True)
        result = verify_link(root, cd, named['name_bindings'], browser=args.build/'modules')
        stats = measure(cd, (root/'names/OREGON.EXE').read_bytes())
        summary['names'] = dict(link=named, image=stats, public_symbols=result['public_symbols'])
        (root/'names.json').write_text(json.dumps(result, indent=2, sort_keys=True)+'\n')
        print('IDE with C names:', stats['size'], 'bytes,', stats['differing'], 'differences.')
    for name, record in [('linked', report), ('comparison', summary)]:
        (root/(name+'.json')).write_text(json.dumps(record, indent=2, sort_keys=True)+'\n')
    print('Matched', len(objects), 'OMF objects apart from file name case,',
          sum(v['records'] for v in objects.values()), 'records.')
    print('Matched', report['scopes'], 'bodies and', image['original_debug'], 'bytes before NB02.')
    for label, item in [('BCC', bcc), ('IDE', ide)]:
        print(label, item['size'], 'bytes,', item['names'], 'names,',
              len(item['cpp']), 'CPP names,', item['differing'], 'differences.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path, help='Completed --cd-link --browser BCC build')
    parser.add_argument('--dosbox', type=Path, required=True, help='DOSBox-X SDL2 executable')
    parser.add_argument('--kit', type=Path, required=True, help='3.1 ZIP with BIN/BC.EXE and BIN/TCHELP.TCH')
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--original-dir', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN')
    parser.add_argument('--profiles', type=Path, help='Reuse a previous IDE build settings directory')
    parser.add_argument('--compile-only', action='store_true',
                        help='Use the IDE Compile command instead of building per-file EXEs')
    args = parser.parse_args()
    args.build = args.build.resolve(strict=True)
    args.dosbox = args.dosbox.resolve(strict=True)
    check(not args.output_dir.resolve().is_relative_to(args.build), 'Keep the BCC build separate')
    cd = (args.original_dir/'OREGON.EXE').read_bytes()
    check(digest(cd) == CD_EXE, 'Expected Windows 3.1 CD EXE')
    manifest = json.loads((args.build/'build.json').read_text())
    check(manifest['original_sha256'] == CD_EXE and manifest['link']['selector_imports']
          and 'browser' in manifest['linked'], 'Expected a --browser --cd-link build')
    folder = args.build/'link'
    baseline = (folder/'OREGON.EXE').read_bytes()
    check(digest(baseline) == manifest['image']['sha256'], 'Stale BCC executable')
    check(digest((folder/'oregon.res').read_bytes()) == manifest['link']['resources'],
          'Stale BCC resources')
    check((folder/'oregon.def').read_text() == (bc.SOURCE/'oregon.def').read_text(),
          'Rebuild BCC after a definition change')
    original = bc.compare(cd, folder)
    check(original['exact_before_debug'], 'Expected BCC match before NB02')
    check_recovered_debug(compare(cd, baseline, browser=args.build/'modules'),
                          file_globals=manifest.get('file_globals', False))
    args.output_dir.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(prefix='ide-', dir=args.output_dir.resolve()))
    print(root, flush=True)
    if args.profiles is None:
        args.profiles = root/'settings'
        args.profiles.mkdir()
        configure(args, args.profiles)
    else:
        for name in GROUPS:
            settings(args.profiles, name)
    folders = {}
    if args.compile_only:
        def compile_one(job):
            profile, unit = job
            # Under load DOSBox-X occasionally misses a menu key. Retry
            # timed-out sessions only, always in an empty directory.
            # No object from an interrupted run can reach the linker.
            attempt = root
            for retry in range(3):
                try:
                    return unit, compile_group(args, attempt, args.profiles, profile, [unit])
                except subprocess.TimeoutExpired:
                    if retry == 2:
                        raise
                    print('Retrying IDE compile after timeout:', unit, flush=True)
                    attempt = Path(tempfile.mkdtemp(prefix='retry-', dir=root))

        jobs = [(profile, unit) for profile, units in GROUPS.items() for unit in units]
        with ThreadPoolExecutor(max_workers=3) as pool:
            for name, directory in pool.map(compile_one, jobs):
                print('Compiled', name, flush=True)
                folders[name] = directory
    else:
        for profile, units in GROUPS.items():
            print('Compiling', ', '.join(units), flush=True)
            folder = compile_group(args, root, args.profiles, profile, units)
            folders.update(dict.fromkeys(units, folder))
    link_and_check(args, root, folders, manifest, cd, baseline)


if __name__ == '__main__':
    main()
