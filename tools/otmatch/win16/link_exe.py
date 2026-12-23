"""Link the Win16 application objects from a match_win16.py build.

Run with the same Borland compiler and headers, the large-model Windows
libraries, and SDL2 DOSBox-X. The output is a link test. It never runs the
game. Pass --res with build_resources.py's exe-probe/oregon.res to include
and verify all resources. No original code, data segments or fixups are used.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile

import bc31
from build_resources import compare_layout, read_resources
from win16_sources import SUBDIR_INCLUDES, historical_sources, include_option, stage_bc5, unit_source
from match_win16 import (ABOUT_RANDOM, EVENT_CLASSES, EXE_UNITS, INI_TEXT, LINKED_FUNCTIONS,
                         MCI_BSS, OWNED_SEGMENTS, ROOT, SIM_SPEED_PROC, BorlandDebug, check,
                         debug_publics, digest, linked_debug_index, omf_code, omf_records,
                         verify_event_vtable, word)


# The 33 original module names in CD order. The smaller reconstructed files
# often cover one contiguous part of the old module. Accessors and inlines
# used in several modules still have one definition in this build.
MODULES = {
    'INTRO': 'intro center',
    'ABOUT': 'about aboutani random',
    'USERGAME': 'usergame',
    'LANDMARK': 'landdata landmark',
    'USERMSG': 'supply msginit delay usermsg gameitems health',
    'RNDEVENT': 'evtbase rndevent vtables',
    'GENDLG': 'gendlg dialognum',
    'MCIWRAP': 'mciwrap',
    'OTCTRL': 'otctrl',
    'LEGENDS': 'legends',
    'TITLE': 'title',
    'WELCOME': 'welcome',
    'WHOAMI': 'whoami',
    'STRTDATE': 'strtdate',
    'STORE': 'store shopinfo',
    'LOG': 'log',
    'TRVBOX': 'trvbox boxstate',
    'TRDMODEL': 'trdmodel',
    'TRADE': 'trade',
    'TRVDLG': 'trvdlg eventdlg method methodex trailinfo',
    'GB': 'guide',
    'RIVMODEL': 'rivmodel',
    'RIVER': 'riverani river riverobj riverframes',
    'GRAVES': 'graves',
    'TRAVEL': 'travel travelstate',
    'ANIMATE': 'aniobj anirows animate',
    'HUNTING': 'huntgame hunting',
    'RAFTING': 'rafting',
    'DEATH': 'death',
    'WILLVALL': 'willvall',
    'SCORE': 'score',
    'LOADSAVE': 'loadsave',
    'OREGON': ('oregon mainwin winframe ident menus winpaint '
               'options toggle startup wndtable'),
}


def segment_name(module):
    # BC5's NOEHWL places its no-exception support in _TEXTB. Share that
    # segment with the startup and window procedures. This adds 56 runtime
    # bytes at the end of OREGON. Their placement is a reconstruction choice.
    return '_TEXTB' if module == 'OREGON' else module + '_TEXT'


def check_regrouped(unit, before, after, segment, string31=False):
    """Require the same OMF code, data, symbols, relocations and line records."""
    def records(obj):
        return [(kind, rec) for kind, rec in omf_records(obj) if kind != 0x88]

    if string31:
        bc31.check_string_calls(unit, before, after)
    old = records(before)
    new = records(after)
    check(len(old) == len(new), f'Different record count for {unit}')
    for i, (kind, raw) in enumerate(old):
        if string31 and kind in (0x8c, 0x9c):  # Names and fixups checked above.
            check(new[i][0] == kind, f'Different record order for {unit}')
            continue
        if kind == 0x96:  # LNAMES starts with the empty name and the CODE segment.
            check(raw[0] == 0 and raw[2+raw[1]:].startswith(b'\x04CODE'),
                  f'Unexpected LNAMES for {unit}')
            raw = b'\0' + bytes([len(segment)]) + segment.encode('ascii') + raw[2+raw[1]:]
        check(new[i] == (kind, raw), f'Unexpected OMF change for {unit} at record {i}')


def group_modules(directory, manifest, compiler, compiler_502, include, names, support,
                  source, string_header=None):
    """Recompile with Borland segment names. Do not edit object files."""
    templates = historical_sources()
    for base, label in [(templates, 'header_sha256'), (include, 'sdk_header_sha256')]:
        for header, expected in manifest[label].items():
            check(digest((base/header).read_bytes()) == expected, f'Changed header {header}')
    compilers = {manifest['compiler_sha256']: compiler}
    if compiler_502:
        other = compiler_502.resolve(strict=True)
        compilers[digest(other.read_bytes())] = other
    aliases = {unit: alias for alias, unit in names.items()}
    aliases.update({unit: unit for unit in support})
    order = [unit for units in MODULES.values() for unit in units.split()]
    check(sorted(order) == sorted(aliases), 'Incomplete or duplicate module assignment')
    out = directory / 'modules'
    out.mkdir()
    grouped = {}
    combined_flags = {}
    for module, units in MODULES.items():
        for unit in units.split():
            segment = segment_name(module)
            if unit in ('vtables', 'wndtable'):
                # These objects supply only DGROUP data. An empty, word-aligned
                # contribution after RNDEVENT would pad its last odd byte.
                obj = (directory / (aliases[unit] + '.obj')).read_bytes()
                code = next(rec for kind, rec in omf_records(obj) if kind == 0x98)
                check(code == b'\x48\0\0\x02\x03\x01', f'Expected empty code for {unit}')
                segment = '_TEXT'
            path = unit_source(source, unit)
            spec = support[unit] if unit in support else manifest['builds'][unit]
            check(digest(unit_source(templates, unit).read_bytes()) == spec['source_sha256'], f'Changed source {unit}')
            key = spec.get('compiler_sha256', manifest['compiler_sha256'])
            check(key in compilers, f'Compiler for {unit} unavailable. Check --compiler-502')
            flags = list(spec['flags'])
            # Do not execute arbitrary command-line options from a build manifest.
            check(flags[:5] == ['-c', '-a1', '-ml', '-v', '-O-'] and
                  flags[5].startswith('-I') and flags[6] == '-tW', f'Unexpected flags for {unit}')
            flags[5] = include_option(source, include, unit)
            for i in range(7, len(flags)):
                if flags[i].startswith('-I') and unit in SUBDIR_INCLUDES:
                    flags[i] = '-I' + str(source / SUBDIR_INCLUDES[unit])
                else:
                    check(flags[i] in ('-2', '-3', '-A', '-x-', '-V0', '-V1', '-RT-', '-Od', '-r-'),
                          f'Unexpected option for {unit}')
            string31 = string_header is not None and unit in bc31.STRING_CALLS
            if string31:
                flags[5] = f'-I{string_header};' + flags[5][2:]
            flags.append('-zC' + segment)
            if string_header and unit in ('oregon', 'winframe'):
                check(compilers[key] == compiler, f'Unexpected compiler for {unit}')
                combined_flags[unit] = flags
            subprocess.run([compilers[key], *flags, path], cwd=out, check=True)
            output = (out / (unit + '.obj')).read_bytes()
            staged = directory / (aliases[unit] + '.obj')
            check_regrouped(unit, staged.read_bytes(), output, segment, string31)
            staged.write_bytes(output)
            grouped[unit] = dict(module=module, segment=segment, obj_sha256=digest(output))
    order = [aliases[unit] for unit in order]
    if string_header:
        combined = bc31.combine_oregon(directory, order, compiler, combined_flags)
        for unit, info in combined.items():
            grouped[unit]['individual_obj_sha256'] = grouped[unit]['obj_sha256']
            grouped[unit]['obj_sha256'] = info['obj_sha256']
            grouped[unit]['combined'] = info
    return order, grouped


def check_layout(original, linked, directory):
    """Compare each NE segment extent. Equal sizes alone give no byte credit."""
    def segments(image):
        ne = struct.unpack_from('<I', image, 60)[0]
        table = ne + word(image, ne+0x22)
        check(word(image, ne+14) == word(image, ne+28) == len(MODULES)+2,
              'Unexpected NE segment count or data segment')
        return [(word(image, table+8*i+2), word(image, table+8*i+4))
                for i in range(len(MODULES)+2)]

    before, after = segments(original), segments(linked)
    for i, (old, new) in enumerate(zip(before, after), 1):
        check(old[1] == new[1], f'Different NE flags in segment {i}')
    text = (directory / 'OREGON.MAP').read_text(encoding='cp437')
    actual = re.findall(r'^ +([0-9A-F]{4}):0000 +[0-9A-F]+H +(\S+) +CODE *$', text, re.M)
    expected = ['_TEXT', *(segment_name(module) for module in MODULES)]
    check(actual == [(f'{i:04X}', name) for i, name in enumerate(expected, 1)],
          'Unexpected code segment order')
    return [dict(segment=i, module=module, original_bytes=old[0], linked_bytes=new[0],
                 flags=old[1])
            for i, (module, old, new) in enumerate(
                zip(['Runtime', *MODULES, 'DGROUP'], before, after), 1)]


def read_objects(build, manifest, directory):
    units = set(EXE_UNITS) | {unit for unit, _, _ in LINKED_FUNCTIONS}
    check(set(manifest['builds']) == units | {'oregonsp'}, 'Unexpected object list')
    objects = {}
    names = {}
    for i, unit in enumerate(sorted(units)):
        obj = (build / (unit + '.obj')).read_bytes()
        check(digest(obj) == manifest['builds'][unit]['obj_sha256'],
              f'Changed object {unit}')
        # Only DOS filenames need shortening. OMF module names stay intact.
        name = unit if len(unit) <= 8 else f'obj{i:03d}'
        check(name not in names, f'DOS filename collision for {unit}')
        (directory / (name + '.obj')).write_bytes(obj)
        names[name] = unit
        objects[unit] = obj
    return objects, names


def compile_support(compiler, include, directory, objects):
    source = historical_sources()
    common = ['-c', '-a1', '-ml', '-v', '-O-', f'-I{source};{include}',
              '-tW', '-3', '-RT-', '-x-']
    support = {}
    for unit, flag in [('vtables', '-V1'), ('wndtable', '-V1'), ('random', '-A')]:
        path = source / (unit + '.cpp')
        flags = [*common, flag]
        subprocess.run([compiler, *flags, path], check=True, cwd=directory)
        obj = (directory / (unit + '.obj')).read_bytes()
        support[unit] = dict(source_sha256=digest(path.read_bytes()),
                             obj_sha256=digest(obj), flags=flags)

    # About's late SDK inline has a local debug symbol, not a PUBDEF.
    # Compare its code and the call to rand with the new external definition.
    about, local = omf_code(objects['about'], True, storage_bytes={})
    external, calls = omf_code((directory / 'random.obj').read_bytes(), True,
                               storage_bytes={})
    start = sum(map(len, about.values())) - len(about[ABOUT_RANDOM])
    check(external == {ABOUT_RANDOM: about[ABOUT_RANDOM]} and
          list(calls) == [(i-start, form, name) for i, form, name in local if i >= start]
          == [(11, 'far', '_rand')], 'Different random(int) implementation')
    return support


def build_cd_runtime(directory, compiler, include, filename, shared_exit=False,
                     direct_streams=False, cd_strings=False):
    """Compile a reconstructed Win16 runtime module outside the game objects."""
    source = ROOT / 'src/otwin16'
    path = (source if shared_exit else source/'rtl') / filename
    # Stream initialization needs the same private _nfile.h as FILES and FILES2.
    headers = f'{directory};{include}' if filename == 'streams.c' else include
    flags = ['-c', '-a2', '-ml', '-tWE', '-RT-', '-x-', '-zC_TEXT', f'-I{headers}', '-O']
    if filename == 'streams.c':
        # The sole static variable is the near callback in the startup table.
        flags.extend(['-Fc', '-k-', '-Z', '-zR_INIT_', '-zTINITDATA', '-2'])
        if direct_streams:
            if not cd_strings:
                flags.append('-O2')
            flags.append('-DOTWIN_DIRECT_STREAMS')
    direct = filename in ('strncat.c', 'timecvt.c', 'xfclose.c', 'xfflush.c', 'heap.c',
                          'fflush.c', 'flushall.c')
    if direct or filename in ('atexit.c', 'exit.c', 'del.cpp', 'errormsg.c', 'tzset.c', '_stpcpy.c'):
        flags.extend(['-1-', '-k-', '-Z'])
    if filename == 'heap.c':
        flags.append('-Fc')
    if filename in ('xfclose.c', 'xfflush.c', 'fflush.c', 'flushall.c'):
        flags.append('-Ot')
    if filename in ('atexit.c', 'exit.c'):
        flags.extend([f'-I{source}', '-DOTWIN_EXE'])
        if not shared_exit:
            flags.append(f'-I{source}/rtl')
        if shared_exit and filename == 'exit.c':
            flags.append('-Fc')
    if filename == 'new.cpp':
        flags.append('-1-')
    if filename in ('setargv0.c', 'setenv.c', 'errexit.c'):
        flags.extend(['-1-', '-Fc', '-k-', '-Z'])
    # Preserve the short module name recorded by Borland for this RTL member.
    source_arg = path
    if direct or filename == '_stpcpy.c' or (filename == 'streams.c' and cd_strings):
        shutil.copyfile(path, directory/filename)
        source_arg = filename
    subprocess.run([compiler, *flags, source_arg], check=True, cwd=directory)
    obj = (directory / (path.stem + '.obj')).read_bytes()
    inputs = dict(source_sha256=digest(path.read_bytes()), obj_sha256=digest(obj), flags=flags)
    if filename == 'exit.c' and not shared_exit:
        inputs['included_sha256'] = {name: digest((source/name).read_bytes())
                                     for name in ('atexit.c', 'atexit.h', 'exit.c')}
    return obj, inputs


def build_vector_runtime(directory, compiler, include, rtl, objects, built):
    """Compile the stock helpers and both array allocation overloads from the same BC5 kit."""
    private = rtl/'RTLINC'/'COMMON16'
    headers = {}
    for filename, expected in (
            ('_PRINTF.H', '5cdc520b1abc61faf0fcd107a58e423ae45f99cddae4addfd5db78768cd7624c'),
            ('RTLDATA.H', 'ccbcad46ee39cb1437997d8d7a6f63ffe97c7877f466d9cdf64be150bfe5831b')):
        check(digest((private/filename).read_bytes()) == expected, f'Different Borland {filename}')
        headers[filename] = expected
    sources = {
        'IO/MKNAME.C': '5c1a283ea991bb125bf032708024d5546a0c36b6084b55fefef0bdf759d79336',
        'MATH/RAND.C': '857af4b24314ecbd77ce67b63d1e97cd69089b421cddf2a536b927c71620664f',
        'TIME/STIME.C': 'd07006f32cdd8403c8178775ad3475dc4fbc3ebac1d12a6f4e9687820f179e70',
        'MEMORY/NEWARRAY.CPP': '2035b55b3c83bf30f9f781584c126c7c2098bdaf042c62b608c7f61551ebfddc',
        'MEMORY/NEWFARRY.CPP': '97b43d68b0e1c27a66b90dfadba6ee435cd558e463e6a271d06d59c01f23246f',
    }
    flags = ['-c', '-a2', '-ml', '-tWE', '-RT-', '-x-', '-zC_TEXT',
             f'-I{include};{private}', '-O', '-1-', '-k-']
    for relative, expected in sources.items():
        folder, filename = relative.split('/')
        path = rtl/'SOURCE'/folder/'COMMON16'/filename
        check(digest(path.read_bytes()) == expected, f'Different Borland {filename}')
        shutil.copyfile(path, directory/filename)
        subprocess.run([compiler, *flags, filename], cwd=directory, check=True)
        name = path.stem.lower()
        objects[name] = (directory/(name+'.obj')).read_bytes()
        built[name] = dict(source_sha256=expected, obj_sha256=digest(objects[name]), flags=flags)
    built['mkname']['header_sha256'] = headers


def build_runtime_order(directory, tlib, compiler, include, objects, order, time_dir=None,
                        cd_tzset=False, cd_vprinter=False, cd_strings=False, cd_timecvt=False,
                        cd_alloc=False, cd_flush=False):
    """Split the termination units and place stock BC5 members in CD order."""
    built = {}
    for filename in ('atexit.c', 'exit.c', 'del.cpp', 'errormsg.c'):
        name = Path(filename).stem
        objects[name], built[name] = build_cd_runtime(
            directory, compiler, include, filename, shared_exit=name in ('atexit', 'exit'))

    # TLIB extracts existing library members unchanged. A library search
    # alone orders them by first reference, moving both _TEXT and DGROUP.
    modules = ('dosdfree', 'fmode', 'f_scopy', 'getdate', 'h_ldiv', 'mkname',
               'pureerr', 'rand', 'vprinter', 'getc', 'putc', 'setvbuf',
               '_timecvt', 'tzset', 'wcfncptr', 'signal')
    # The CD places the low-level file and vector routines before VPRINTER.
    # Keep each member's own alignment and the startup table unchanged.
    groups = {}
    heap_units = ()
    if cd_vprinter:
        groups = {'mkname': 'isatty longtoa lseek', 'pureerr': 'n_lxmul',
                  'streams': 'reada setdate', 'vprinter': 'stime unlink vdelf vnewf',
                  'getc': '_stpcpy atol'}
        if cd_strings:
            # Retain CD order from unlink through the vector helpers. BC5 also
            # uses two operator new[] wrappers, called from the vector allocator.
            build_vector_runtime(directory, compiler, include, time_dir.parents[2], objects, built)
            groups['vprinter'] += ' newarray newfarry'
            # Follow the sequence of I/O and string publics on the CD.
            # The separate BC5 flushout and read members stay in CWL.LIB.
            groups['getc'] += ' chmoda close closea eof fclose fflush fopen fread fseek'
            groups['putc'] = 'getenv ltoa1 memcpy memset movedata movmem open opena printf'
            groups['_timecvt'] = ('strcat strchr strcmp strcpy strlen strlwr strncat '
                                  'strncpy strrchr strstr')
            groups['errexit'] = 'write writea xfclose xfflush _fsopen fmemcpy fmemset'
            # Keep the low-level Windows heap member after the I/O helpers.
            heap_units = ('ioctl', 'wrealcvt', 'asmmem')
            modules = tuple(name for name in modules if name not in built) + heap_units
            objects['_stpcpy'], built['_stpcpy'] = build_cd_runtime(
                directory, compiler, include, '_stpcpy.c')
        modules += tuple(name for name in ' '.join(groups.values()).split() if name not in built)
    if time_dir:
        # The stock GETDATE member saves SI and DI twice. The unchanged
        # BC5 runtime source gives two 21-byte routines with these options.
        source = time_dir/'GETDATE.C'
        source_hash = digest(source.read_bytes())
        check(source_hash == '6b29d6e3e143d908026a32c561083c56e001ae2bac77ad57a5f59d690116f662',
              'Different Borland GETDATE.C')
        flags = ['-c', '-a2', '-ml', '-tWE', '-RT-', '-x-', '-zC_TEXT', f'-I{include}',
                 '-O', '-1-', '-k-', '-Z']
        subprocess.run([compiler, *flags, source], check=True, cwd=directory)
        obj = (directory/'getdate.obj').read_bytes()
        built['getdate'] = dict(source_sha256=source_hash, obj_sha256=digest(obj), flags=flags)
        objects['getdate'] = obj
        modules = tuple(name for name in modules if name != 'getdate')
    if cd_tzset:
        objects['tzset'], built['tzset'] = build_cd_runtime(
            directory, compiler, include, 'tzset.c')
        modules = tuple(name for name in modules if name != 'tzset')
    if cd_timecvt:
        # BC5 uses a pair of wrappers around _timecvt. On the CD the public
        # time conversions contain the arithmetic and call tzset directly.
        for name in ('strncat', 'timecvt', 'xfclose', 'xfflush'):
            objects[name], built[name] = build_cd_runtime(
                directory, compiler, include, name + '.c')
        modules = tuple(m for m in modules if m not in built and m != '_timecvt')
    if cd_alloc:
        # The CD's temporary-block routines and far heap follow RLSMEM.
        modules += ('winmem', 'fheap')
        heap_units += ('winmem', 'fheap', 'heap')
        objects['heap'], built['heap'] = build_cd_runtime(directory, compiler, include, 'heap.c')
    if cd_flush:
        # Replace BC5's separate output-only helper with the CD's flushall.
        # Keep the second routine after the aligned string and heap entries.
        modules = tuple(m for m in modules if m != 'fflush')
        for name in ('fflush', 'flushall'):
            objects[name], built[name] = build_cd_runtime(directory, compiler, include, name + '.c')
        heap_units += ('flushall',)
    tlib = tlib.resolve(strict=True)

    def extract(filename, names):
        library = directory/filename
        before = digest(library.read_bytes())
        subprocess.run([tlib, filename, *('*'+m for m in names)], cwd=directory, check=True)
        check(before == digest(library.read_bytes()), f'TLIB changed {filename}')
        return {m: digest((directory/(m+'.obj')).read_bytes()) for m in names}

    # IMPORT.LIB normally supplies these modules in alphabetical order.
    # Explicit inputs give each DLL its original NE module number.
    imports = ['kernel', 'user', 'gdi', 'mmsystem', 'commdlg']
    if cd_strings:
        # Extract only VPRINTER from the large-model library. Both platforms
        # use the same far calls and data layout for this particular member.
        members = extract('CWL.LIB', [m for m in modules if m != 'vprinter'])
        members.update(extract('CL.LIB', ['vprinter']))
        check(members['vprinter'] ==
              '765d2e7bed57bcef116577a456548db687e34466971a7b1d325afaafdb0ccf20',
              'Unexpected large-model VPRINTER')
    else:
        members = extract('CWL.LIB', modules)
    imported = extract('IMPORT.LIB', imports)

    # The CD's runtime publics place the type table between the callback
    # count and the stream hooks. File tables then precede the DOS errors.
    units = ('atexit ctype del dosdfree errormsg exit files files2 fmode f_scopy '
             'getdate h_ldiv ioerror mkname new pureerr rand streams vprinter '
             'getc putc setvbuf _timecvt tzset errexit setargv0 setenv wcfncptr signal').split()
    for before, members_before in groups.items():
        pos = units.index(before)
        units[pos:pos] = members_before.split()
    if cd_timecvt:
        units[units.index('_timecvt')] = 'timecvt'
    units.extend(heap_units)
    previous = [name for name in order if name not in units]
    check(sorted(previous+units) == sorted(order+list(modules)+list(built)),
          'Incomplete or duplicate runtime object list')
    order[:] = previous + units + imports
    return dict(tlib_sha256=digest(tlib.read_bytes()), members=members, imports=imported, built=built,
                header_sha256=digest((ROOT/'src/otwin16/atexit.h').read_bytes()))


def ne_imports(data):
    """Return the import tables and all ordinal fixups with their segment and site."""
    ne = struct.unpack_from('<I', data, 60)[0]
    start = ne + word(data, ne+40)
    end = ne + word(data, ne+4)
    check(word(data, ne+30) == 5 and ne+word(data, ne+42) == start+10
          and end-start == 44 and end <= len(data), 'Incorrect import table extent')
    imports = set()
    table = ne + word(data, ne+34)
    for segment in range(1, word(data, ne+28)+1):
        entry = table + 8*(segment-1)
        if not word(data, entry+4) & 0x100:
            continue
        length = word(data, entry+2) or 65536
        fixes = (word(data, entry) << word(data, ne+50)) + length
        for i in range(word(data, fixes)):
            record = struct.unpack_from('<BBHHH', data, fixes+2+8*i)
            mode, kind, site, module, ordinal = record
            if not kind & 3:
                continue
            check((mode, kind) in ((3, 1), (5, 1), (5, 5)) and 1 <= module <= 5
                  and site+(4 if mode == 3 else 2) <= length, 'Unexpected import fixup')
            check((segment, *record) not in imports, 'Duplicate import record')
            imports.add((segment, *record))
    return data[start:end], imports


def verify_import_order(original, image, runtime31=False):
    """Compare the NE module tables and the imports by segment and ordinal."""
    from collections import Counter

    cd, reference = ne_imports(original)
    linked, actual = ne_imports(image)
    check(cd == linked, 'Different NE module order or imported names')

    def counts(records):
        return Counter((seg, module, ordinal) for seg, _, _, _, module, ordinal in records)

    old, new = counts(reference), counts(actual)
    # The journal has one extra call. SetMenus and HuntDlgProc each
    # share an import. BC5 startup has one more import than BC3.1.
    added = {(26, 2, 110): 1}
    if not runtime31:
        added[1, 2, 1] = 1
    expected = 3405 if runtime31 else 3406
    check(len(reference) == 3406 and len(actual) == expected and new-old == added
          and old-new == {(34, 2, 155): 1, (28, 2, 69): 1}, 'Changed ordinal import coverage')
    return dict(table_bytes=len(cd), cd_records=len(reference), linked_records=len(actual),
                same_segment_and_site=len(reference & actual))


def verify_runtime_order(original, image, symbols, cd_getdate=False, cd_tzset=False):
    """Check CD code addresses separately from equal bodies at other offsets."""
    reference = linked_debug_index(original)[2]

    def address(names, name, segment=1):
        loc, = names[name]
        check(loc['segment'] == segment, f'Wrong runtime segment for {name}')
        return loc['value']

    # Both forwarding functions take one far pointer. Check the targets of
    # the converted near calls, including the signed displacement.
    for name, target in (('@$bdele$qnv', '_free'), ('___ErrorMessage', '__errorBox')):
        bodies = []
        for data, names in ((original, reference), (image, symbols)):
            pos = address(names, name)
            body = code_at(data, 1, pos, 20)
            check(body[12] == 0xe8 and (pos+15+word(body, 13)) & 0xffff == address(names, target),
                  f'Incorrect {name} call')
            bodies.append(body[:13]+body[15:])
        check(bodies[0] == bodies[1], f'Different {name} body')

    for name in ('___ErrorMessage', '_exit', '__exit', '__cexit', '__c_exit', 'F_SCOPY@'):
        check(address(reference, name) == address(symbols, name), f'Moved {name}')
    for name, size in (('_exit', 63), ('F_SCOPY@', 28), ('N_LDIV@', 174)):
        check(code_at(original, 1, address(reference, name), size)
              == code_at(image, 1, address(symbols, name), size), f'Different {name} code')

    matched_bytes = 63 + 28
    if cd_getdate:
        for name, size in (('_getdate', 21), ('_gettime', 21), ('N_LDIV@', 174)):
            pos = address(reference, name)
            check(address(symbols, name) == pos and
                  code_at(image, 1, pos, size) == code_at(original, 1, pos, size),
                  f'Moved or different {name}')
            matched_bytes += size

    # Initialized data from the callback count through the signal strings.
    # The five standard FILE records contain their own near addresses.
    length = address(reference, '__FPVector', 35) - address(reference, '__atexitcnt', 35)
    check(length == 1430, 'Unexpected CD runtime data extent')
    offsets, blocks, zones = [], [], []
    for data, names in ((original, reference), (image, symbols)):
        start = address(names, '__atexitcnt', 35)
        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*34
        base = word(data, entry) << word(data, ne+0x32)
        check(start+length <= word(data, entry+2) and base+start+length <= len(data),
              'Runtime data outside DGROUP')
        # Stock BC5 places the two four-byte names in the opposite order.
        # The reconstructed module restores the CD's two far-pointer targets.
        prefix = '' if names is reference else '_'
        zone = address(names, prefix+'_tzname', 35)
        bss = address(names, '__atexittbl', 35)
        last = base + word(data, entry+2)
        check(address(names, '__new_handler', 35) == bss+142
              and address(names, '_SubAllocClientData', 35) == bss+158
              and base+bss+164 == last and data[base+bss:last] == bytes(164),
              'Incorrect runtime BSS layout')
        fixes = [struct.unpack_from('<BBHHH', data, last+2+8*i) for i in range(word(data, last))]
        sites = [item for item in fixes if start-4 < item[2] < start+length]
        targets = (bss+154, bss+150)
        if names is not reference and not cd_tzset:
            targets = (bss+150, bss+154)
        hooks = address(names, '__exitbuf', 35)
        expected = [(3, 0, hooks+i, 1, address(names, '_exit')-88) for i in (0, 4, 8)]
        expected.extend([(3, 0, zone, 35, targets[0]), (3, 0, zone+4, 35, targets[1])])
        check(sorted(sites) == expected, 'Incorrect runtime data fixups')
        zones.append(zone-start)
        offsets.append(start)
        block = data[base+start:base+start+length]
        streams = address(names, '__streams', 35)
        check(all(word(block, streams-start+i+18) == streams+i for i in range(0, 100, 20)),
              'Unexpected FILE token')
        blocks.append(block)
    check(zones[0] == zones[1], 'Wrong time-zone table location')
    cd, linked = offsets
    for name in ('__ctype', '__exitbuf', '__streams', '__nfile', '__openfd', '__fmode',
                 '__notUmask', '__doserrno', '__dosErrorToSV', '__monthDay', '__argv0',
                 '__envseg', '__envLng', '__envSize', '___ReadBufFPtr', '___WriteBufFPtr'):
        check(address(reference, name, 35)-cd == address(symbols, name, 35)-linked,
              f'Unexpected relative address for {name}')
    stream = address(reference, '__streams', 35)-cd
    tokens = {stream+i+j for i in range(0, 100, 20) for j in (18, 19)}
    changes = [i for i, pair in enumerate(zip(*blocks)) if pair[0] != pair[1]]
    check(set(changes) <= tokens, 'Unexpected initialized runtime data')
    return dict(exit_offset=address(symbols, '_exit'), copy_offset=address(symbols, 'F_SCOPY@'),
                code_at_cd_address=matched_bytes, division_offset=address(symbols, 'N_LDIV@'),
                cd_division_offset=address(reference, 'N_LDIV@'), division_bytes=174,
                cd=cd, linked=linked, data_bytes=length, data_differences=len(changes),
                bss_bytes=164, timezone_buffers_reversed=not cd_tzset,
                imports=verify_import_order(original, image))


def verify_ioerror(original, image, symbols):
    """Verify the table, both routines' references and the DGROUP fixup count."""
    def inspect(data, publics):
        ne = struct.unpack_from('<I', data, 60)[0]
        group = word(data, ne+14)
        entry = ne + word(data, ne+0x22) + 8*(group-1)
        base = word(data, entry) << word(data, ne+0x32)
        end = base + (word(data, entry+2) or 65536)

        def address(name, segment):
            public, = publics[name]
            check(public['segment'] == segment, f'Wrong segment for {name}')
            return public['value']

        start = address('__doserrno', group)
        table = address('__dosErrorToSV', group)
        check(table == start+2 and base+table+89 <= end <= len(data)-2,
              'Wrong DOS error table extent')
        count = word(data, end)
        check(end+2+8*count <= len(data), 'Truncated DGROUP fixups')
        records = [struct.unpack_from('<BBHHH', data, end+2+8*i) for i in range(count)]
        check(all(r[:2] == (3, 0) and not start-4 < r[2] < table+89 for r in records)
              and sum(r[3] == group for r in records) == 3, 'Unexpected DGROUP fixups')

        io = address('__IOERROR', 1)
        dos = address('__DOSERROR', 1)
        # BC5 currently negates the error via AX, adding four bytes to __IOERROR.
        extra = dos - io - 57
        check(extra in (0, 4), 'Unexpected __IOERROR size')
        body = code_at(data, 1, io, dos-io)
        check(word(body, 21) == word(body, 41+extra) == start and word(body, 25) == table
              and word(body, 47+extra) == address('_errno', group)
              and body[34+extra:37+extra] == b'\x83\xfe\x30', 'Incorrect __IOERROR references')
        wrapper = code_at(data, 1, dos, 18)
        check(wrapper[8] == 0xe8 and dos+11+struct.unpack_from('<h', wrapper, 9)[0] == io,
              'Incorrect __DOSERROR call')
        return start, data[base+start:base+table+89], count, body + wrapper

    cd, reference, old_count, old_code = inspect(original, debug_publics(BorlandDebug(original)))
    linked, candidate, count, code = inspect(image, symbols)
    check(reference == candidate and not {'__sys_nerr', '__sys_errlist'} & symbols.keys(),
          'Incorrect DOS error translation or BC5 error messages linked')
    return dict(cd=cd, linked=linked, bytes=len(reference), data_exact=True,
                cd_fixups=old_count, linked_fixups=count, cd_code_bytes=len(old_code),
                linked_code_bytes=len(code), code_exact=code == old_code)


def verify_allocator(original, image, symbols):
    """Check both operator new overloads, including their calls and handler references."""
    setter = '@set_new_handler$qnqv$v'

    def inspect(data, publics, cd):
        def offset(name, segment=1):
            loc, = publics[name]
            check(loc['segment'] == segment, f'Wrong allocator segment for {name}')
            return loc['value']

        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*(word(data, ne+14)-1)
        base = word(data, entry) << word(data, ne+0x32)
        handler = offset('__new_handler', 35)
        check(handler+4 <= word(data, entry+2) and data[base+handler:base+handler+4] == bytes(4),
              'Unexpected new handler initializer')
        start = offset(setter)
        change = code_at(data, 1, start, 44)
        # The setter passes the two halves in the opposite AX/DX order under BC5.
        refs = (8, 12, 27, 31) if cd else (9, 12, 28, 31)
        check([word(change, i) for i in refs] == [handler+2, handler]*2,
              'Incorrect new handler setter')
        return start, handler, change

    publics = debug_publics(BorlandDebug(original))
    old = inspect(original, publics, True)
    new = inspect(image, symbols, False)
    results = {}
    for name, allocator, relative, size, call, refs in (
            ('@$bnew$qui', '_malloc', 44, 68, 34, (28, 48, 52)),
            ('@$bnew$qul', '_farmalloc', 112, 83, 49, (38, 64, 68))):
        bodies = []
        for data, names, (start, handler, _) in ((original, publics, old), (image, symbols, new)):
            proc, = names[name]
            target, = names[allocator]
            pos = start + relative
            check(proc['segment'] == target['segment'] == 1 and proc['value'] == pos,
                  f'Unexpected {name} layout')
            body = code_at(data, 1, pos, size)
            check([word(body, i) for i in refs] == [handler, handler, handler+2]
                  and body[call-1] == 0xe8
                  and pos+call+2+struct.unpack_from('<h', body, call)[0] == target['value'],
                  f'Incorrect {name} references')
            bodies.append(body)
        operands = {i+byte for i in (*refs, call) for byte in (0, 1)}
        check(all(a == b for i, (a, b) in enumerate(zip(*bodies)) if i not in operands),
              f'Unexpected {name} code')
        results[name] = dict(bytes=size, references=4, exact=bodies[0] == bodies[1])
    return dict(cd=old[0], linked=new[0], cd_handler=old[1], linked_handler=new[1],
                setter_exact=old[2] == new[2], overloads=results)


def verify_windows_target(original, image):
    """Compare the heap, stack and expected Windows version in both NE headers."""
    def target(data):
        ne = struct.unpack_from('<I', data, 60)[0]
        check(data[:2] == b'MZ' and data[ne:ne+2] == b'NE' and data[ne+0x36] == 2,
              'Expected a Windows NE application')
        return word(data, ne+16), word(data, ne+18), word(data, ne+62)

    actual = target(image)
    check(actual == target(original) == (1024, 12288, 0x0300),
          'Incorrect NE heap, stack or Windows version. Check TLINK 7.0 and BC5 RLINK.')
    return dict(heap=actual[0], stack=actual[1], windows_version=actual[2])


def verify_ctype(original, image, symbols):
    """Check EOF and all 256 byte classifications in the runtime's C locale."""
    def table(data, names):
        loc, = names['__ctype']
        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*34
        base = word(data, entry) << word(data, ne+0x32)
        pos = loc['value']
        check(loc['segment'] == 35 and 0 <= pos and pos+257 <= word(data, entry+2)
              and base+pos+257 <= len(data), 'Invalid character table')
        return pos, data[base+pos:base+pos+257]

    cd, expected = table(original, linked_debug_index(original)[2])
    linked, actual = table(image, symbols)
    check(actual == expected, 'Character classes differ')
    return dict(cd=cd, linked=linked, bytes=len(actual), exact=True)


def verify_exit(original, image, symbols):
    """Verify atexit, the reverse callback walk and all four exit modes."""
    def inspect(data, names):
        def address(name, segment=1):
            item, = names[name]
            check(item['segment'] == segment, f'Incorrect exit segment for {name}')
            return item['value']

        count = address('__atexitcnt', 35)
        table = address('__atexittbl', 35)
        callbacks = address('__exitbuf', 35)
        start = address('_exit') - 88
        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*34
        base = word(data, entry) << word(data, ne+0x32)
        size = word(data, entry+2)
        end = base + size
        check(0 <= count and end+2 <= len(data) and end+2+8*word(data, end) <= len(data)
              and count+2 <= callbacks and callbacks+12 <= table and table+128 <= size
              and data[base+count:base+count+2] == bytes(2)
              and data[base+table:base+table+128] == bytes(128)
              and data[base+callbacks:base+callbacks+12] == b'\xff\xff\0\0'*3,
              'Incorrect exit tables')
        fixes = [struct.unpack_from('<BBHHH', data, end+2+8*i) for i in range(word(data, end))]
        relevant = [r for r in fixes if count-4 < r[2] < count+2 or table-4 < r[2] < table+128
                    or callbacks-4 < r[2] < callbacks+12]
        check(sorted(relevant) == [(3, 0, callbacks+i, 1, start) for i in (0, 4, 8)]
              and address('__exitfopen', 35) == callbacks+4
              and address('__exitopen', 35) == callbacks+8, 'Wrong exit callback fixups')

        registration = code_at(data, 1, address('_atexit'), 47)
        refs = {6: count, 18: count, 32: table+2, 36: table, 40: count}
        check(all(word(registration, i) == target for i, target in refs.items()),
              'Wrong atexit registration operands')

        finish = code_at(data, 1, start, 88)
        targets = {16: count, 20: count, 28: table, 32: count,
                   44: callbacks, 68: callbacks+4, 72: callbacks+8}
        for i, name in ((40, '__cleanup'), (49, '__restorezero'),
                        (54, '__checknull'), (80, '__terminate')):
            targets[i] = (address(name) - (start+i+2)) & 0xffff
        check(all(word(finish, i) == target for i, target in targets.items()),
              'Incorrect exit routine operands')
        wrappers = {}
        for name, offset, length in (('_exit', 0, 17), ('__exit', 17, 20),
                                     ('__cexit', 37, 14), ('__c_exit', 51, 12)):
            check(address(name) == start+88+offset, f'Unexpected position for {name}')
            wrappers[name] = code_at(data, 1, address(name), length)
        return registration, finish, wrappers, refs, targets

    old, cleanup, modes, refs, targets = inspect(original, linked_debug_index(original)[2])
    new, finish, wrappers, _, _ = inspect(image, symbols)
    # The five DGROUP addresses were checked against both sets of symbols.
    checked = {i+j for i in refs for j in (0, 1)}
    check(all(a == b for i, (a, b) in enumerate(zip(old, new)) if i not in checked),
          'Unexpected atexit code')
    checked = {i+j for i in targets for j in (0, 1)}
    check(all(a == b for i, (a, b) in enumerate(zip(cleanup, finish)) if i not in checked),
          'Unexpected termination code')
    check(modes == wrappers, 'Exit wrappers differ from CD')
    return dict(atexit_exact=old == new, cleanup_exact=cleanup == finish,
                exact_wrappers=list(wrappers), wrapper_bytes=sum(map(len, wrappers.values())))


def verify_errexit(original, image, symbols):
    """Validate the runtime's signal, error dialog and immediate exit paths."""
    def inspect(data, names, cd):
        def address(name, segment=1):
            loc, = names[name]
            check(loc['segment'] == segment, f'Incorrect error handler segment for {name}')
            return loc['value']

        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22)
        end = (word(data, entry) << word(data, ne+0x32)) + (word(data, entry+2) or 65536)
        check(end+2 <= len(data) and end+2+8*word(data, end) <= len(data),
              'Invalid runtime relocation table')
        records = [struct.unpack_from('<BBHHH', data, end+2+8*i) for i in range(word(data, end))]
        bodies = {}
        for name, length, calls in (('_abort', 11, [(7, '_raise')]),
                                    ('__errorBox', 88, [(22, '_strrchr')]),
                                    ('__errorExitBox', 28, [(12, '__errorBox'), (22, '__exit')])):
            start = address(name)
            code = code_at(data, 1, start, length)
            for i, target in calls:
                check(code[i-1] == 0xe8 and start+i+2+struct.unpack_from('<h', code, i)[0]
                      == address(target), f'Incorrect {name} call to {target}')
            imports = [r for r in records if start-4 < r[2] < start+length]
            expected = {57: 286, 79: 1} if name == '__errorBox' else {}
            check(len(imports) == len(expected), f'Wrong relocation count for {name}')
            for kind, action, site, module, ordinal in imports:
                check((kind, action) == (3, 1) and 1 <= module <= word(data, ne+0x1e)
                      and expected.pop(site-start, None) == ordinal, 'Incorrect error dialog import')
                pos = ne + word(data, ne+0x2a) + word(data, ne+word(data, ne+0x28)+2*(module-1))
                check(data[pos:pos+5] == b'\x04USER', 'Wrong error dialog import module')
            bodies[name] = code

        path = address('__argv0', 35)
        box = bodies['__errorBox']
        check(word(box, 13) == path+2 and word(box, 17) == path, 'Wrong error dialog path')
        # Falling back to the full path, BC5 loads the two words into DX:AX.
        # The CD uses AX:DX and swaps the two stores accordingly.
        if cd:
            fallback = struct.pack('<BHBBH', 0xa1, path+2, 0x8b, 0x16, path) + b'\x89\x46\xfe\x89\x56\xfc'
        else:
            fallback = struct.pack('<BBHBH', 0x8b, 0x16, path+2, 0xa1, path) + b'\x89\x56\xfe\x89\x46\xfc'
        check(box[38:51] == fallback, 'Incorrect error dialog fallback')
        return bodies, len(records)

    cd, old_count = inspect(original, debug_publics(BorlandDebug(original)), True)
    linked, count = inspect(image, symbols, False)
    # Each excluded operand or instruction sequence is checked against its
    # own image above. Report exactness only for unmodified linked bytes.
    ranges = {'_abort': [(7, 9)], '__errorBox': [(13, 15), (17, 19), (22, 24), (38, 51)],
              '__errorExitBox': [(12, 14), (22, 24)]}
    for name, sites in ranges.items():
        check(all(a == b for i, (a, b) in enumerate(zip(cd[name], linked[name]))
                  if not any(lo <= i < hi for lo, hi in sites)), f'Unexpected code in {name}')
    return dict(cd_code_fixups=old_count, linked_code_fixups=count,
                bytes=sum(map(len, cd.values())), exact={n: cd[n] == linked[n] for n in cd})


def verify_environment(original, image, symbols, link_map):
    """Check three Win16 startup callbacks, their priorities and shared data."""
    def contribution(filename, kind, size):
        section = '_DATA' if kind == 'DATA' else r'\S+'
        row, = re.findall(r'^ ([0-9A-F]{4}):([0-9A-F]+) ([0-9A-F]+) C=' + kind +
                          ' +S=' + section + r' +G=\S+ +M=(?:.*[\\/])?' + re.escape(filename) +
                          ' +ACBP=', link_map, re.M | re.I)
        segment, address, length = (int(v, 16) for v in row)
        check(segment == (1 if kind == 'CODE' else 35) and (size is None or size == length),
              f'Wrong {filename} {kind} contribution')
        return address, length

    argv, _ = contribution('setargv0.c', 'CODE', 62)
    env, _ = contribution('setenv.c', 'CODE', 264)
    init, _ = contribution('setargv0.c', 'INITDATA', 6)
    check(contribution('setenv.c', 'INITDATA', 12)[0] == init+6, 'Discontinuous environment startup')
    # The two communal declarations must resolve to C0WL's existing words.
    base, size = contribution('c0w.asm', 'DATA', None)
    for name in ('__hInstance', '__WinAllocFlag'):
        public, = symbols[name]
        check(public['segment'] == 35 and base <= public['value'] <= base+size-2,
              f'Incorrect startup owner for {name}')

    def inspect(data, publics, slot, targets, cd):
        def position(name, segment=35):
            entry, = publics[name]
            check(entry['segment'] == segment, f'Incorrect startup segment for {name}')
            return entry['value']

        def segment(number):
            entry = ne + word(data, ne+0x22) + 8*(number-1)
            start = word(data, entry) << word(data, ne+0x32)
            end = start + (word(data, entry+2) or 65536)
            check(0 < start < end <= len(data)-2 and end+2+8*word(data, end) <= len(data),
                  'Invalid startup segment bounds')
            return data[start:end], [struct.unpack_from('<BBHHH', data, end+2+8*i)
                                     for i in range(word(data, end))]

        ne = struct.unpack_from('<I', data, 60)[0]
        dgroup, records = segment(35)
        code, calls = segment(1)
        start = position('__argv0')
        names = ('__envseg', '__envLng', '__envSize', '_environ' if cd else '__environ')
        check([position(n) for n in names] == [start+32, start+34, start+36, start+38]
              and start+42 <= len(dgroup), 'Wrong environment data layout')
        check(not any(start-4 < r[2] < start+42 for r in records), 'Unexpected environment fixup')
        for i, priority in enumerate((9, 8, 9)):
            pos = slot+6*i
            check(dgroup[pos:pos+6] == bytes((1, priority, 255, 255, 0, 0))
                  and [r for r in records if pos-4 < r[2] < pos+6] == [(3, 0, pos+2, 1, targets[i])],
                  'Wrong environment startup record')
        for function, ordinal in ((targets[0], 49), (targets[1], 131)):
            site = function + (57 if ordinal == 49 else 8 if cd else 9)
            record, = [r for r in calls if r[2] == site]
            module = record[3]
            check(record[:2] == (3, 1) and 1 <= module <= word(data, ne+0x1e)
                  and record[4] == ordinal and code[site-1] == 0x9a, 'Wrong startup import')
            name = ne + word(data, ne+0x2a) + word(data, ne+word(data, ne+0x28)+2*(module-1))
            check(data[name:name+7] == b'\x06KERNEL', 'Wrong startup import module')

        body = code[targets[0]:targets[0]+62]
        refs = {12: start+2, 15: start, 19: start+2, 29: start+4,
                42: position('__hInstance'), 46: start+2, 50: start}
        for site, name in ((7, '_malloc'), (35, '__errorExitBox')):
            refs[site] = (position(name, 1) - targets[0] - site - 2) & 0xffff
        check(all(word(body, site) == value for site, value in refs.items()), 'Incorrect argv0 operand')
        flags = position('__WinAllocFlag')
        check(all(word(code, targets[2]+i) == flags for i in (9, 16, 175 if cd else 178)),
              'Incorrect environment allocation flags')
        return dgroup[start:start+42], body, {i+b for i in refs for b in (0, 1)}

    old = inspect(original, debug_publics(BorlandDebug(original)), 0x26f0, (0x34aa, 0x34e8, 0x3538), True)
    new = inspect(image, symbols, init, (argv, env, env+78), False)
    check(old[0] == new[0] and all(old[1][i] == new[1][i] for i in range(62) if i not in old[2]),
          'Incorrect environment data or argv0 code')
    return dict(data_bytes=42, startup_records=3, cd_init=0x26f0, linked_init=init,
                argv0_bytes=62, argv0_exact=old[1] == new[1])


def build_file_tables(directory, compiler, include, source):
    """Build the two static Win16 RTL modules with the CD's 20-file limit."""
    sources = {
        'files': '179cf68b097c057abcb1eded184b5c34f801b169dbb6472e23e5100baf8fc80d',
        'files2': '7568ba8d7a7577c032c3a1575ef9819f2e37ab878d89b46fc268c27cb736ec36',
    }
    header = directory / '_nfile.h'
    header.write_text('#ifndef ___NFILE_H\n#define ___NFILE_H\n#define _NFILE_ 20\n#endif\n',
                      encoding='ascii')
    flags = ['-c', '-a2', '-ml', '-tWE', '-O', '-Z', '-k-', '-RT-', '-x-', f'-I{directory};{include}']
    tables = {}
    for unit, expected in sources.items():
        path = (source / (unit + '.c')).resolve(strict=True)
        check(digest(path.read_bytes()) == expected, f'Unexpected Borland RTL source {unit}')
        subprocess.run([compiler, *flags, path], check=True, cwd=directory)
        obj = (directory / (unit + '.obj')).read_bytes()
        tables[unit] = dict(source_sha256=expected, flags=flags, obj_sha256=digest(obj),
                            nfile_header_sha256=digest(header.read_bytes()))
    return tables


def verify_vprinter(original, image, symbols, cd_strings=False):
    """Compare the common formatter region and both tables used to dispatch format codes."""
    reference = linked_debug_index(original)[2]
    # The first data displacement is 197 bytes from the public entry.
    # Its target is the 96-byte character map in verify_runtime_order's
    # checked data block. The next table holds 24 near branch addresses.
    def region(data, names):
        first, = names['__VPRINTER']
        following, = names['__stpcpy']
        base, = names['__atexitcnt']
        check(first['segment'] == following['segment'] == 1 and base['segment'] == 35,
              'Unexpected formatter segment')
        pos = first['value']
        code = code_at(data, 1, pos, following['value'] - pos)
        check(len(code) >= 217, 'Short formatter region')
        classes = word(code, 197) - base['value']
        targets = word(code, 212) - pos
        check(0 <= classes <= 1430 - 96 and targets + 49 == len(code)
              and code[209:212] == b'\x2e\xff\xa7', 'Incorrect formatter tables')
        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*34
        group = word(data, entry) << word(data, ne+0x32)
        offset = word(code, 197)
        check(group and offset+96 <= word(data, entry+2) and group+offset+96 <= len(data),
              'Formatter classifier outside DGROUP')
        if cd_strings:
            check(offset >= 7 and word(code, 0x2cf) == offset-7 and
                  data[group+offset-7:group+offset] == b'(null)\0', 'Wrong null string')
            for site, helper in ((0x220, '__LONGTOA'), (0x31b, '__REALCVT')):
                target, = names[helper]
                check(target['segment'] == 1 and code[site] == 0xe8 and
                      (pos+site+3+word(code, site+1)) & 0xffff == target['value'],
                      f'Wrong formatter call to {helper}')
        return pos, code, classes, data[group+offset:group+offset+96], code[targets:targets+48]

    pos, cd, classes, table, targets = region(original, reference)
    linked, code, index, classifier, jumps = region(image, symbols)
    expected = 1220 if cd_strings else 1218
    check(pos == linked and len(cd) == 1220 and len(code) == expected,
          'Moved or resized __VPRINTER')
    check(cd[:197] == code[:197] and classes == index and table == classifier and targets == jumps,
          'Different formatter setup or dispatch')
    if cd_strings:
        # Both forms double BX before dispatch. The BC5 unsigned decimal
        # branch also clears the optional sign, which the CD skips.
        check(cd[0xcf:0xd1] == b'\xd1\xe3' and code[0xcf:0xd1] in (cd[0xcf:0xd1], b'\x03\xdb'),
              'Unexpected formatter table index')
        check(table[ord('u')-32] == 12 and word(targets, 24) == pos+0x1b4 and
              cd[0x1b6:0x1b8] == b'\xeb\x0a' and code[0x1b7] in (6, 10),
              'Unexpected unsigned decimal branch')
        # The classifier, null text and two call destinations were checked above.
        for start, end in ((0xc7, 0xcf), (0xd1, 0x1b7), (0x1b8, 0x221),
                           (0x223, 0x2cf), (0x2d1, 0x31c), (0x31e, len(cd))):
            check(code[start:end] == cd[start:end], 'Different 8086 formatter instructions')
    matched = sum(a == b for a, b in zip(cd, code))
    check(matched >= (1210 if cd_strings else 1172), 'Fewer matching __VPRINTER bytes')
    return dict(offset=pos, cd_bytes=len(cd), linked_bytes=len(code),
                matching_bytes=matched, classifier_bytes=len(table), dispatch_entries=24)


def verify_stpcpy(original, image, symbols):
    """Check string helpers and the relocated references in _stpcpy and atol."""
    reference = linked_debug_index(original)[2]

    def address(names, name, segment=1):
        item, = names[name]
        check(item['segment'] == segment, f'Wrong segment for {name}')
        return item['value']

    pos = address(reference, '__stpcpy')
    for name, offset in (('__stpcpy', 0), ('_atol', 54), ('_atoi', 173)):
        check(address(reference, name) == address(symbols, name) == pos+offset, f'Moved {name}')
    cd = code_at(original, 1, pos, 173)
    code = code_at(image, 1, pos, 173)
    for body, names in ((cd, reference), (code, symbols)):
        for site, name in ((13, '_strlen'), (36, '_memcpy')):
            check(body[site] == 0xe8 and (pos+site+3+word(body, site+1)) & 0xffff
                  == address(names, name), f'Wrong _stpcpy call to {name}')
        check(word(body, 75) == address(names, '__ctype', 35)+1, 'Wrong atol whitespace table')
    for start, end in ((0, 14), (16, 37), (39, 75), (77, 173)):
        check(cd[start:end] == code[start:end], 'Different _stpcpy or atol code')
    first = address(reference, '_strcmp')
    for name, offset in (('_strcmp', 0), ('_strcpy', 50), ('_strlen', 94)):
        check(address(reference, name) == address(symbols, name) == first+offset, f'Moved {name}')
    check(code_at(original, 1, first, 94) == code_at(image, 1, first, 94),
          'Different strcmp or strcpy region')
    return dict(offset=pos, bytes=len(cd), matching_bytes=sum(a == b for a, b in zip(cd, code)),
                strcmp=first, strcpy=first+50, strlen=first+94, exact_string_region_bytes=94)


def verify_timecvt(original, image, symbols):
    """Check the direct conversion entries and CD string and stream landmarks."""
    reference = linked_debug_index(original)[2]

    def location(names, name, segment=1):
        item, = names[name]
        check(item['segment'] == segment, f'Wrong segment for {name}')
        return item['value']

    def call(name, site, destination):
        address = location(symbols, name) + site
        code = code_at(image, 1, address, 3)
        check(code[0] == 0xe8 and (address+3+word(code, 1)) & 0xffff == location(symbols, destination),
              f'Incorrect call from {name} to {destination}')

    for name in ('_strncpy', '_strrchr', '_dostounix', '_unixtodos', '_tzset'):
        check(location(reference, name) == location(symbols, name), f'Moved {name}')
    copy = location(symbols, '_strncpy')
    check(location(symbols, '_strrchr') == copy+52 and
          code_at(original, 1, copy, 52) == code_at(image, 1, copy, 52), 'Different strncpy region')
    for site, name in ((20, '_strlen'), (36, '_strlen'), (68, '_movmem')):
        call('_strncat', site, name)
    start = location(symbols, '_dostounix')
    split = location(symbols, '_unixtodos')
    end = location(symbols, '_tzset')
    check(split-start == 300 and end-split == 518, 'Incorrect DOS conversion extent')
    cd = code_at(original, 1, start, end-start)
    code = code_at(image, 1, start, end-start)
    for name, tz, dst in (('_dostounix', 11, 213), ('_unixtodos', 6, 305)):
        call(name, tz, '_tzset')
        call(name, dst, '__ISDST')
    check(cd[328:552] == code[328:552] and cd[554:606] == code[554:606]
          and cd[608:659] == code[608:659], 'Different UNIX conversion arithmetic')
    for name, entry, site, target in (('__xfclose', 16, 40, '_fclose'),
                                      ('__xfflush', 17, 37, '_fflush')):
        address = location(symbols, name)
        check(word(code_at(image, 1, address+entry, 2), 0) == location(symbols, '__streams', 35),
              f'Incorrect stream table in {name}')
        call(name, site, target)
    matched = sum(x == y for x, y in zip(cd, code))
    check(matched >= 476, 'Fewer matching DOS time conversion bytes')
    return dict(strncpy=copy, strncpy_region_bytes=52, dostounix=start, unixtodos=split,
                conversion_bytes=len(code), matching_bytes=matched)


def verify_heap_api(original, image, symbols):
    """Compare the eight allocation wrappers and check every relocated operand."""
    reference = linked_debug_index(original)[2]
    start = symbols['_farmalloc'][0]['value']
    end = start
    matched = 0
    for name, size, call, target in (
            ('_farmalloc', 25, 16, '__farmallocf'), ('_farcalloc', 31, 22, '__farcallocf'),
            ('_farfree', 25, 16, '__farfreef'), ('_farrealloc', 31, 22, '__farreallocf'),
            ('_malloc', 25, 16, '__farmallocf'), ('_realloc', 31, 22, '__farreallocf'),
            ('_calloc', 29, 20, '__farcallocf'), ('_free', 25, 16, '__farfreef')):
        bodies = []
        for data, names in ((original, reference), (image, symbols)):
            proc, = names[name]
            flags, = names['__WinAllocFlag']
            dest, = names[target]
            pos = proc['value']
            body = code_at(data, 1, pos, size)
            check(proc['segment'] == dest['segment'] == 1 and flags['segment'] == 35
                  and word(body, 6) == flags['value'] and body[call] == 0xe8
                  and (pos+call+3+word(body, call+1)) & 0xffff == dest['value'],
                  f'Incorrect allocation operands in {name}')
            bodies.append(body)
        check(pos == end and all(a == b for i, (a, b) in enumerate(zip(*bodies))
                                  if i not in (6, 7, call+1, call+2)),
              f'Unexpected allocation wrapper {name}')
        matched += sum(a == b for a, b in zip(*bodies))
        end += size
    return dict(offset=start, bytes=end-start, matching_bytes=matched)


def verify_flush(original, image, symbols):
    """Trace fflush(NULL) through flushall and back to each open stream."""
    reference = linked_debug_index(original)[2]
    for data, names, cd in ((original, reference, True), (image, symbols, False)):
        def address(name, segment=1):
            entry, = names[name]
            check(entry['segment'] == segment, f'Incorrect segment for {name}')
            return entry['value']

        one = address('_fflush')
        every = address('_flushall')
        for entry, site, dest in ((one, 15, every), (one, 172 if cd else 179, address('___write')),
                                  (every, 42 if cd else 41, one)):
            pos = entry + site
            op = code_at(data, 1, pos-2, 5)
            check(op[:3] == b'\x90\x0e\xe8' and (pos+3+word(op, 3)) & 0xffff == dest,
                  'Incorrect flush call')
        loop = code_at(data, 1, every, 68)
        check(word(loop, 13) == address('__nfile', 35)
              and word(loop, 21) == address('__streams', 35)
              and loop[28:34] == (b'\x26\xf7\x47\x02\x03\x00' if cd else b'\x26\xf6\x47\x02\x03\x74')
              and loop[48:52] == b'\x83\x46\xfc\x14', 'Incorrect open-stream iteration')
    return dict(fflush=one, flushall=every)


def verify_heap_order(original, image, symbols, cd_tzset):
    """Compare the size and release routines and resolve all four calls."""
    def location(names, name):
        item, = names[name]
        check(item['segment'] == 1, f'Wrong segment for {name}')
        return item['value']

    reference = linked_debug_index(original)[2]
    # The stock time zone member adds four bytes before the heap routines.
    original_pos = location(reference, '__SIZMEM')
    linked_pos = original_pos if cd_tzset else original_pos + 4
    bodies = []
    # The CD release path has a POP SI at +200. BC5 omits it, so the
    # branches crossing that instruction and the final call shift by one.
    for data, names, pos, extra in ((original, reference, original_pos, 1),
                                    (image, symbols, linked_pos, 0)):
        check(location(names, '__SIZMEM') == pos and location(names, '__RLSMEM') == pos+22,
              'Moved heap size or release function')
        body = code_at(data, 1, pos, 214+extra)
        for site, target in ((18, location(names, '__SIZ_TEMP_BLOCK')),
                             (35, location(names, '__INITMEM')-14),
                             (169, location(names, '__RLS_TEMP_BLOCK')),
                             (206+extra, location(names, '__RLS_TEMP_BLOCK'))):
            check(body[site] == 0xe8 and (pos+site+3+word(body, site+1)) & 0xffff == target,
                  'Incorrect heap helper call')
        for site, target in ((85, 204+extra), (111, 209+extra), (183, 209+extra), (200+extra, 165)):
            check(body[site] == 0xeb and site+2+struct.unpack_from('b', body, site+1)[0] == target,
                  'Incorrect heap release branch')
        bodies.append(body)

    cd, code = bodies
    for start, end in ((0, 19), (21, 36), (38, 86), (87, 112), (113, 170), (172, 184), (185, 200)):
        check(cd[start:end] == code[start:end], 'Different heap size or release body')
    check(cd[200] == 0x5e and cd[203:208] == code[202:207] and cd[210:] == code[209:],
          'Different heap release tail')
    return dict(sizmem=linked_pos, rlsmem=linked_pos+22, cd_bytes=len(cd), linked_bytes=len(code),
                matching_bytes=sum(a == b for a, b in zip(cd, code)))


def verify_vector_order(image, symbols):
    """Verify the Windows vector helpers and the two BC5 new[] forwarding calls."""
    def address(name):
        item, = symbols[name]
        check(item['segment'] == 1, f'Moved vector helper {name}')
        return item['value']

    def call(pos, target):
        code = code_at(image, 1, pos, 3)
        check(code[0] == 0xe8 and (pos+3+word(code, 1)) & 0xffff == target,
              'Incorrect vector allocator call')

    delete = address('@_vector_delete_$qnvuiuluie')
    allocate = address('@_vector_new_$qnvuiuluie')
    normal = address('@$bnwa$qui')
    large = address('@$bnwa$qul')
    check(address('_unlink') < delete < allocate < normal < large < address('__VPRINTER'),
          'Different vector helper order')
    for pos in (delete, allocate):
        check(code_at(image, 1, pos, 4) == b'\x45\x55\x8b\xec', 'Missing Windows frame')
    call(allocate+171, large)
    call(allocate+305, normal)
    call(normal+9, address('@$bnew$qui'))
    call(large+12, address('@$bnew$qul'))
    return dict(unlink=address('_unlink'), vector_delete=delete, vector_new=allocate,
                new_array=normal, far_new_array=large)


def verify_stream_startup(original, image, symbols, link_map, direct=False, cd_strings=False):
    """Check the application's near stream initializer and both buffer setup calls."""
    def contribution(kind, name, segment, length):
        part, = re.findall(r'^ ([0-9A-F]{4}):([0-9A-F]+) ([0-9A-F]+) C=' + kind +
                           ' +S=' + name + r' +G=\S+ +M=(?:.*[\\/])?streams\.c +ACBP=',
                           link_map, re.M | re.I)
        group, offset, size = (int(v, 16) for v in part)
        check(group == segment and length == size, 'Wrong stream initializer contribution')
        return offset

    def address(publics, name, segment):
        item, = publics[name]
        check(item['segment'] == segment, f'Wrong stream setup segment for {name}')
        return item['value']

    def verify_entry(data, publics, slot):
        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*(word(data, ne+14)-1)
        base = word(data, entry) << word(data, ne+0x32)
        end = base + word(data, entry+2)
        pos = address(publics, '__setupio', 1)
        check(base+slot+6 <= end <= len(data)-2 and end+2+8*word(data, end) <= len(data)
              and data[base+slot:base+slot+6] == struct.pack('<BBHH', 0, 2, pos, 0)
              and not any(slot-4 < word(data, end+4+8*i) < slot+6 for i in range(word(data, end))),
              'Invalid near stream initializer')
        return pos

    init = contribution('INITDATA', '_INIT_', 35, 6)
    size = 150 if cd_strings else 169 if direct else 123
    start = contribution('CODE', '_TEXT', 1, size)
    cd = verify_entry(original, debug_publics(BorlandDebug(original)), 0x26e4)
    setup = verify_entry(image, symbols, init)
    check(setup == start + (0 if direct else 61) and '__freeio' not in symbols,
          'Wrong stream setup routine')
    code = code_at(image, 1, start, size)
    streams = address(symbols, '__streams', 35)
    openfd = address(symbols, '__openfd', 35)
    nfile = address(symbols, '__nfile', 35)
    isatty = address(symbols, '_isatty', 1)
    setvbuf = address(symbols, '_setvbuf', 1)
    if cd_strings:
        calls = ((44, isatty), (86, setvbuf), (99, isatty), (141, setvbuf))
        refs = {6: streams+100, 16: openfd, 33: nfile, 38: streams+4, 54: streams+2,
                63: streams+3, 82: streams, 93: streams+24, 109: streams+22,
                118: streams+23, 137: streams+20}
    elif direct:
        calls = ((58, isatty), (102, setvbuf), (115, isatty), (159, setvbuf))
        refs = {12: streams+100, 17: openfd+10, 47: nfile, 52: streams+4, 70: streams+2,
                79: streams+3, 98: streams, 109: streams+24, 127: streams+22,
                136: streams+23, 155: streams+20}
    else:
        calls = ((14, isatty), (52, setvbuf), (103, start), (114, start))
        refs = {67: streams+100, 77: openfd, 94: nfile, 101: streams, 112: streams+20}
    for site, target in calls:
        check(code[site] == 0xe8 and start+site+3+struct.unpack_from('<h', code, site+1)[0] == target,
              'Incorrect stream buffer call')
    check(all(word(code, off) == dest for off, dest in refs.items()), 'Wrong stream setup data')
    return dict(cd=cd, linked=setup, cd_init=0x26e4, linked_init=init,
                cd_code_bytes=186, linked_code_bytes=len(code), code_exact=False)


def verify_file_tables(original, image, symbols):
    """Check both 20-entry arrays, including all five initialized stream pointers."""
    def tables(data, publics):
        ne = struct.unpack_from('<I', data, 60)[0]
        segment = word(data, ne+14)
        entry = ne + word(data, ne+0x22) + 8*(segment-1)
        base = word(data, entry) << word(data, ne+0x32)
        position = []
        for name in ('__streams', '__nfile', '__openfd'):
            loc, = publics[name]
            check(loc['segment'] == segment, f'Wrong runtime data segment for {name}')
            position.append(loc['value'])
        start, count, modes = position
        check(count == start+400 and modes == count+2 and modes+40 <= word(data, entry+2)
              and word(data, base+count) == 20, 'Incorrect RTL file limit or extent')
        block = data[base+start:base+modes+40]
        check(len(block) == 442 and all(word(block, i+18) == start+i for i in range(0, 100, 20)),
              'Incorrect stream pointer')
        return start, block

    cd, reference = tables(original, debug_publics(BorlandDebug(original)))
    linked, candidate = tables(image, symbols)
    pointers = {i+offset for i in range(0, 100, 20) for offset in (18, 19)}
    check(all(a == b for i, (a, b) in enumerate(zip(reference, candidate)) if i not in pointers),
          'Incorrect RTL file tables')
    return dict(cd=cd, linked=linked, bytes=len(reference), exact=reference == candidate)


def run_linker(dosbox, directory, names, with_resources, group_modules, cd_heap=False,
               runtime31=False):
    # TLINK 7.1 raises smaller heaps to 4096. TLINK 7.0 accepts 1024 but
    # does not pass /V3.0 to RLINK. Run BC5 RLINK separately in that case.
    definition = (ROOT/'src/otwin16/oregon.def').read_text(encoding='ascii')
    if not cd_heap:
        definition = definition.replace('HEAPSIZE 1024', 'HEAPSIZE 4096')
    bind = ''
    if cd_heap and with_resources:
        bind = 'rlink -V3.0 oregon.res oregon.exe >>link.txt\nif errorlevel 1 goto finish\n'
    (directory / 'oregon.def').write_text(definition, encoding='ascii', newline='\r\n')
    libraries = 'import noehwl cwl' if group_modules and not runtime31 else 'import cwl'
    packing = '/P=16 ' if group_modules else ''
    inputs = ['c0wl', *names]
    lines = [' '.join(inputs[i:i+7]) for i in range(0, len(inputs), 7)]
    (directory / 'link.rsp').write_text(
        '/Twe /c /s /M /v /A=512 /V3.0 ' + packing + '+\n'.join(lines) +
        f',oregon.exe,oregon.map,{libraries},oregon.def' +
        (',oregon.res' if with_resources and not cd_heap else '') + '\n',
        encoding='ascii', newline='\r\n')
    (directory / 'link.bat').write_text(
        '@echo off\ntlink @link.rsp >link.txt\nif errorlevel 1 goto finish\n'
        f'{bind}echo ok>linked.ok\n:finish\nexit\n', encoding='ascii', newline='\r\n')
    (directory / 'headless.conf').write_text(
        '[sdl]\noutput=surface\nfullscreen=false\nshowmenu=false\n'
        '[dosbox]\nmemsize=32\n[cpu]\ncycles=max\n[mixer]\nnosound=true\n'
        '[midi]\nmididevice=none\n[sblaster]\nsbtype=none\n', encoding='ascii')
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    with (directory / 'dosbox.log').open('wb') as log:
        subprocess.run([dosbox, '-silent', '-fastlaunch', '-nomenu', '-nogui',
                        '-noautoexec', '-noconsole', '-conf', 'headless.conf',
                        '-c', f'mount c "{directory}"', '-c', 'c:', '-c', 'link.bat',
                        '-c', 'exit'], cwd=directory, env=env, timeout=120,
                       check=True, stdout=log, stderr=subprocess.STDOUT)
    check((directory / 'LINKED.OK').is_file(), f'TLINK failed. See {directory}/LINK.TXT')


def code_at(image, segment, offset, length):
    """Read bytes as stored in one NE code segment, without applying fixups."""
    ne = struct.unpack_from('<I', image, 60)[0]
    check(0 < segment <= word(image, ne+28), 'Invalid NE segment')
    entry = ne + word(image, ne+0x22) + 8*(segment-1)
    start = word(image, entry) << word(image, ne+0x32)
    size = word(image, entry+2) or 65536
    check(start and start+size <= len(image) and not word(image, entry+4) & 1
          and 0 <= offset < offset+length <= size, 'Function outside NE code segment')
    return image[start+offset:start+offset+length]


def compare_public_code(original, image, manifest, symbols, owners):
    """Compare the actual linked bodies separately from the CD-context projection."""
    aliases = {cd: obj for obj, cd in manifest['object_to_cd_names'].items()}
    rows = {}
    private = {}
    for group in ('exe_functions', 'exe_linked', 'exe_work_in_progress'):
        for row in manifest[group]:
            scope = row.get('ne_code', row)
            address = row['address']
            name = aliases.get(scope['name'], scope['name'])
            check(address not in rows and address not in private, f'Repeated scope {address}')
            # The file-local SDK routine in ABOUT and the static initializer
            # in USERMSG have no public in the object that supplied the scope.
            if owners.get(name) != row['unit']:
                private[address] = name
                continue
            segment, offset = address.split(':')
            segment, offset = int(segment), int(offset, 16)
            ref = code_at(original, segment, offset, scope['original_size'])
            check(digest(ref) == scope['original_sha256'], f'Wrong CD scope {address}')
            loc, = symbols[name]
            seg, off = loc['segment'], loc['value']
            body = code_at(image, seg, off, scope['candidate_size'])
            rows[address] = dict(symbol=name, linked_address=f'{seg}:{off:04x}',
                                 same_segment=seg == segment, same_address=(seg, off) == (segment, offset),
                                 same_bytes=ref == body, original_size=len(ref), linked_size=len(body))
    check(private == {'3:0a54': ABOUT_RANDOM, '6:0dfd': '@_STCON0_$qv'} and
          len(rows) + len(private) == manifest['exe_coverage']['top_level_scopes'],
          'Incomplete linked function inventory')
    both = [item for item in rows.values() if item['same_address'] and item['same_bytes']]
    return dict(compared=len(rows), private=private,
                same_segment=sum(item['same_segment'] for item in rows.values()),
                same_address=sum(item['same_address'] for item in rows.values()),
                same_bytes=sum(item['same_bytes'] for item in rows.values()),
                same_address_and_bytes=len(both), bytes_at_cd_address=sum(r['original_size'] for r in both),
                functions=rows)


def verify_audio_link(original, image, manifest, symbols, link_map):
    """Account for every byte difference in the first complete module, MCIWRAP."""
    def segment(data, number):
        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*(number-1)
        start = word(data, entry) << word(data, ne+0x32)
        end = start + (word(data, entry+2) or 65536)
        check(0 < start < end <= len(data), 'Invalid audio segment bounds')
        return data[start:end], end

    def calls(data):
        ne = struct.unpack_from('<I', data, 60)[0]
        modules = {}
        for i in range(word(data, ne+0x1e)):
            pos = ne + word(data, ne+0x2a) + word(data, ne+word(data, ne+0x28)+2*i)
            modules[i+1] = data[pos+1:pos+1+data[pos]].decode('ascii')
        code, end = segment(data, 9)
        check(word(data, end) == 45, 'Unexpected MCIWRAP fixup count')
        targets = {}
        for i in range(word(data, end)):
            mode, action, site, target, value = struct.unpack_from('<BBHHH', data, end+2+8*i)
            check(mode == 3 and action in (0, 1) and site not in targets and
                  0 < site <= len(code)-4 and code[site-1] == 0x9a, 'Invalid MCIWRAP call')
            if action:
                check(target in modules, 'Missing audio import module')
                target = modules[target]
            targets[site] = (target, value)
        return targets

    cd, linked = (segment(data, 9)[0] for data in (original, image))
    check(len(cd) == len(linked) == 1620, 'Unexpected MCIWRAP extent')
    cd_data, data = (segment(exe, 35)[0] for exe in (original, image))
    cd_calls, linked_calls = calls(original), calls(image)
    storage = {row['name']: row for row in manifest['exe_storage']}
    # no_sound is private. Its object contribution also contains the strings.
    pool, = re.findall(r'^ 0023:([0-9A-F]+) ([0-9A-F]+) C=DATA +S=_DATA +G=DGROUP +'
                       r'M=(?:.*[\\/])?mciwrap\.cpp ACBP=', link_map, re.M | re.I)
    offset, size = (int(v, 16) for v in pool)
    old = storage['no_sound']['dgroup_offset']
    check(size == 339 and cd_data[old:old+size] == data[offset:offset+size],
          'MCIWRAP strings or flag changed')
    fields = {'no_sound': (old, offset, size)}
    for label, row in storage.items():
        if label in ('@Main@working', '_exe_path') or label in MCI_BSS:
            loc, = symbols[row.get('object_symbol', label)]
            start, dest, length = row['dgroup_offset'], loc['value'], row['size']
            check(loc['segment'] == 35 and 0 <= start < start+length <= len(cd_data)
                  and 0 <= dest < dest+length <= len(data)
                  and cd_data[start:start+length] == data[dest:dest+length],
                  f'Audio storage mismatch for {label}')
            fields[label] = (start, dest, length)

    operands = set()
    references = imports = runtime = 0
    for row in manifest['exe_linked']:
        if row['unit'] != 'mciwrap':
            continue
        base = int(row['address'].split(':')[1], 16)
        for ref in row['resolved']:
            at, name = base + ref['offset'], ref['name']
            if ref['kind'] == 'far':
                check(at in cd_calls and at in linked_calls, f'Missing audio call to {name}')
                target, ordinal = cd_calls.pop(at)
                address = linked_calls.pop(at)
                if isinstance(target, str):
                    check(address == (target, ordinal), f'Wrong audio import for {name}')
                    imports += 1
                else:
                    loc, = symbols[name]
                    check(address == (loc['segment'], loc['value']), f'Wrong audio call to {name}')
                    runtime += 1
            elif ref['kind'] in ('owned', 'data', 'literal'):
                if name == '_no_sound' or ref['kind'] == 'literal':
                    name = 'no_sound'
                start, dest, length = fields[name]
                delta = word(cd, at) - start
                check(0 <= delta < length and word(linked, at) == dest + delta and
                      operands.isdisjoint((at, at+1)), f'Wrong audio data reference to {name}')
                operands.update((at, at+1))
                references += 1
    check(not cd_calls and not linked_calls and (imports, runtime, references) == (35, 10, 121),
          'Incomplete MCIWRAP references')
    differences = {i for i, (a, b) in enumerate(zip(cd, linked)) if a != b}
    check(differences <= operands, 'MCIWRAP differs outside its data references')
    return dict(bytes=len(cd), differing_bytes=len(differences), data_references=references,
                imports=imports, runtime_calls=runtime, exact=cd == linked,
                data_offsets={k: dict(cd=x, linked=y, size=n) for k, (x, y, n) in fields.items()})


def table_offsets(original, symbols):
    """Check each virtual table family in CD order and report the remaining DGROUP shift."""
    publics = debug_publics(BorlandDebug(original))
    result = {}
    for group, classes in [('RNDEVENT', ('CRandomEvent', *EVENT_CLASSES)),
                           ('OREGON', ('MainWindow', 'Window'))]:
        shifts = set()
        for cls in classes:
            name = f'@{cls}@'
            cd, = publics[name]
            candidate, = symbols[name]
            shifts.add(candidate['value'] - cd['value'])
        check(len(shifts) == 1, f'Unexpected {group} virtual table order')
        result[group] = shifts.pop()
    return result


def verify_main_data(original, image, manifest, symbols, link_map, joined=False):
    """Check the data from Intro through Main and the far pointer to the INI file."""
    _, cd, fields = OWNED_SEGMENTS[SIM_SPEED_PROC][2]
    size = sum(field[2] for field in fields)
    pool, = re.findall(r'^ 0023:([0-9A-F]+) ([0-9A-F]+) C=DATA +S=_DATA +G=DGROUP +'
                       r'M=(?:.*[\\/])?oregon\.cpp ACBP=', link_map, re.M | re.I)
    linked, extent = (int(v, 16) for v in pool)
    # The Borland startup data before Intro varies by runtime. From Intro
    # through Main the entire sequence must retain its relative layout.
    intro = 0x56
    shift = linked - cd
    contributions = re.findall(
        r'^ 0023:([0-9A-F]+) ([0-9A-F]+) C=DATA +S=_DATA +G=DGROUP +'
        r'M=(?:.*[\\/])?(intro|trvdlg)\.cpp ACBP=', link_map, re.M | re.I)
    check([(name.lower(), int(at, 16) - shift, int(n, 16)) for at, n, name in contributions]
          == [('intro', intro, 41), ('trvdlg', 0xc00, 912)], 'Unexpected Intro or TRVDLG data layout')
    ini, = [row for row in manifest['exe_storage'] if row['name'] == '@Main@iniFileName']
    # Both builds emit the INI filename after the dialog literals.
    cd_ini = ini['literal_offset']
    if joined:
        # BC3.1 link: mainwin.cpp's 131 bytes follow the same OREGON prefix.
        check(extent == 344, 'Incorrect combined OREGON and mainwin data extent')
        extent -= 131
    keys = extent - size - len(INI_TEXT)
    linked_ini = linked + size + keys
    check(size == 68 and keys == 134 and cd_ini == 0x1c7f + keys,
          'Unexpected OREGON data extent')

    def block(data, publics, start, filename, strings):
        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*34
        base = word(data, entry) << word(data, ne+0x32)
        length = word(data, entry+2) or 65536
        table = base + length
        check(word(data, ne+14) == 35 and word(data, entry+4) & 0x101 == 0x101
              and 0 < base < table <= len(data)-2
              and table+2+8*word(data, table) <= len(data), 'Invalid Main data segment')
        first = start - (cd - intro)
        ranges = [(start, size), (filename, len(INI_TEXT)), (strings, keys)]
        check(0 <= first < start, 'Invalid Intro data address')
        check(all(0 <= pos < pos+n <= length for pos, n in ranges), 'Main data outside DGROUP')
        offset = start
        for name, _, width, _ in fields:
            check(len(publics.get(name, [])) == 1 and publics[name][0]['segment'] == 35
                  and publics[name][0]['value'] == offset, f'Wrong Main data address for {name}')
            offset += width
        site = publics['@Main@iniFileName'][0]['value']
        records = [struct.unpack_from('<BBHHH', data, table+2+8*i)
                   for i in range(word(data, table))]
        # Every DGROUP fixup is a single far pointer. Reject a chain
        # starting elsewhere that could reach one of the checked fields.
        check(all(mode == 3 and action == 0 and off+4 <= length
                  and word(data, base+off) == 0xffff
                  for mode, action, off, _, _ in records), 'Unexpected DGROUP fixup chain')
        overlaps = [r for r in records if any(pos-4 < r[2] < pos+n for pos, n in ranges)]
        check(overlaps == [(3, 0, site, 35, filename)]
              and data[base+site:base+site+4] == b'\xff\xff\0\0', 'Wrong Main INI loader record')
        check(data[base+filename:base+filename+len(INI_TEXT)] == INI_TEXT, 'Wrong Main INI target')
        return data[base+first:base+start+size], data[base+strings:base+strings+keys]

    reference = block(original, debug_publics(BorlandDebug(original)), cd, cd_ini, 0x1c7f)
    candidate = block(image, symbols, linked, linked_ini, linked + size)
    check(candidate == reference, 'Incorrect data from Intro through Main or setting strings')
    return dict(cd=cd, linked=linked, bytes=size, publics=len(fields), cd_ini=cd_ini,
                linked_ini=linked_ini, ini_bytes=len(INI_TEXT), setting_bytes=keys)


def verify_app_bss(original, image, manifest, symbols, link_map, cd_new=False, ordered=False):
    """Check the complete uninitialized application data in the grouped link."""
    rows = sorted((r for r in manifest['exe_storage'] if r['segment'] == 3),
                  key=lambda r: r['dgroup_offset'])
    cd = end = 0x2702
    shifts = set()
    count = 0
    for row in rows:
        check(row['dgroup_offset'] == end and row['size'] > 0, 'Discontinuous CD BSS')
        name = row.get('object_symbol', row['name'])
        if name.startswith(('@', '_')):
            entry, = symbols[name]
            check(entry['segment'] == 35, f'Incorrect BSS segment for {name}')
            shifts.add(entry['value'] - end)
            count += 1
        end += row['size']
    check(end == 0x2e0c and count == 24 and len(shifts) == 1, 'Incorrect application BSS layout')
    shift, = shifts
    linked = cd + shift
    # The TLINK detailed map also locates units containing only private
    # variables, including the two distinct current_item definitions.
    units = {name: unit for unit, name, _ in LINKED_FUNCTIONS}
    expected = []
    for name, layout in OWNED_SEGMENTS.items():
        if 3 in layout:
            _, address, fields = layout[3]
            expected.append((address + shift, sum(item[2] for item in fields), units[name]))
    parts = re.findall(r'^ 0023:([0-9A-F]+) ([0-9A-F]+) C=BSS +S=_BSS +G=DGROUP +'
                       r'M=(?:.*[\\/])?(\w+)\.cpp ACBP=', link_map, re.M | re.I)
    actual = [(int(a, 16), int(n, 16), unit.lower()) for a, n, unit in parts if int(n, 16)]
    if cd_new:
        handler, = symbols['__new_handler']
        start = linked + end - cd
        if ordered:
            # As on CD, atexit's table and the 13-byte temporary filename
            # precede the word-aligned new handler.
            table, = symbols['__atexittbl']
            check(table['value'] == start, 'Unexpected atexit table position')
            start += 32*4 + 14
        check(handler['value'] == start, 'Unexpected new handler position')
        expected.append((handler['value'], 4, 'new'))
    check(actual == sorted(expected), 'Incorrect application BSS contributions')
    for data, start in ((original, cd), (image, linked)):
        ne = struct.unpack_from('<I', data, 60)[0]
        entry = ne + word(data, ne+0x22) + 8*(word(data, ne+14)-1)
        base = word(data, entry) << word(data, ne+0x32)
        check(0 <= start < start+end-cd <= word(data, entry+2)
              and data[base+start:base+start+end-cd] == bytes(end-cd), 'Unexpected BSS data')
    return dict(cd=cd, linked=linked, bytes=end-cd, definitions=len(rows), publics=count)


def map_symbols(link_map):
    """Collect the distinct TLINK addresses of each public symbol."""
    symbols = {}
    for seg, off, name in re.findall(
            r'^ ([0-9A-F]{4}):([0-9A-F]{4}) +(?:idle +)?(\S+)', link_map, re.M):
        loc = dict(segment=int(seg, 16), value=int(off, 16))
        # TLINK lists the same publics by name and then by address.
        entries = symbols.setdefault(name, [])
        if loc not in entries:
            entries.append(loc)
    return symbols


def verify_exports(original, image, symbols):
    """Resolve the three movable entries against the CD debug records and TLINK map."""
    names = ('@LOGWNDPROC$QUIUIUIL', '@FIND_PREV_WND$QUIL', '@WNDPROC$QUIUIUIL')
    resident = bytearray()
    for ordinal, name in enumerate(('OREGON', *names)):
        resident.append(len(name))
        resident.extend(name.encode('ascii'))
        resident.extend(struct.pack('<H', ordinal))
    resident.append(0)
    description = b'\x10The Oregon Trail\0\0\0'

    def entries(data, publics):
        ne = struct.unpack_from('<I', data, 60)[0]
        first = ne + word(data, ne+0x26)
        end = ne + word(data, ne+0x28)
        table = ne + word(data, ne+4)
        text = struct.unpack_from('<I', data, ne+0x2c)[0]
        check(data[first:end] == resident, 'Wrong resident module or export names')
        check(text == table+word(data, ne+6) and word(data, ne+0x20) == len(description)
              and data[text:text+len(description)] == description, 'Wrong module description')
        check(word(data, ne+0x30) == len(names) and text-table == 4+6*len(names)
              and data[table:table+2] == bytes((len(names), 0xff)) and word(data, text-2) == 0,
              'Wrong movable entry bundle')
        result = {}
        for i, name in enumerate(names):
            flags, marker, segment, offset = struct.unpack_from('<BHBH', data, table+2+6*i)
            check(flags == 1 and marker == 0x3fcd, f'Invalid movable entry for {name}')
            locations = publics.get(name, ())
            check(len(locations) == 1 and locations[0]['segment'] == segment
                  and locations[0]['value'] == offset, f'Wrong export target for {name}')
            code_at(data, segment, offset, 1)
            result[name] = f'{segment}:{offset:04x}'
        return result

    return dict(cd=entries(original, linked_debug_index(original)[2]), linked=entries(image, symbols))


def verify_link(directory, image, objects, original, manifest, grouped=False, cd_vprinter=False,
                joined_oregon=False):
    ne = struct.unpack_from('<I', image, 60)[0]
    check(image[:2] == b'MZ' and image[ne:ne+2] == b'NE' and image[ne+0x36] == 2
          and not word(image, ne+12) & 0xa000, 'Expected a Windows NE application')
    dgroup = word(image, ne+14)
    link_map = (directory / 'OREGON.MAP').read_text(encoding='cp437')
    symbols = map_symbols(link_map)
    owners = {}
    for unit in [*objects, 'vtables', 'wndtable', 'random']:
        obj = objects[unit] if unit in objects else (directory / (unit+'.obj')).read_bytes()
        for kind, record in omf_records(obj):
            if kind == 0x90:
                name = record[3:-3].decode('ascii')
                check(name not in owners, f'Duplicate PUBDEF {name}')
                check(name in symbols and len(symbols[name]) == 1 and symbols[name][0]['segment'],
                      f'Missing or ambiguous linked public {name}')
                owners[name] = unit
    check(owners.get('WINMAIN') == 'startup' and owners.get(ABOUT_RANDOM) == 'random',
          'Unexpected application entry or random owner')
    for cls in ('CRandomEvent', *EVENT_CLASSES):
        name = f'@{cls}@'
        dest = symbols[name][0]
        check(owners.get(name) == 'vtables' and dest['segment'] == dgroup,
              f'Incorrect table ownership for {name}')
        verify_event_vtable(image, ne, dgroup, symbols, cls, dest['value'])

    table = ne + word(image, ne+0x22) + 8*(dgroup-1)
    base = word(image, table) << word(image, ne+0x32)
    end = base + word(image, table+2)
    for name, method in [('@Window@', '__fpure_error_'),
                         ('@MainWindow@', '@MainWindow@LocalWndProc$quiuil')]:
        dest, target = symbols[name][0], symbols[method][0]
        site = dest['value']
        fixups = [struct.unpack_from('<BBHHH', image, end+2+8*i)
                  for i in range(word(image, end)) if word(image, end+4+8*i) == site]
        check(owners.get(name) == 'wndtable' and dest['segment'] == dgroup and
              base+site+4 <= end and image[base+site:base+site+4] == b'\xff\xff\0\0'
              and fixups == [(3, 0, site, target['segment'], target['value'])],
              f'Unexpected dispatch target for {name}')
    result = dict(publics=len(owners), virtual_tables=len(EVENT_CLASSES)+3,
                  exports=verify_exports(original, image, symbols),
                  table_offset_deltas=table_offsets(original, symbols),
                  linked_code=compare_public_code(original, image, manifest, symbols, owners),
                  segments=word(image, ne+0x1c), dgroup=dgroup,
                  heap=word(image, ne+16), stack=word(image, ne+18))
    if 'ctype' in objects:
        check(owners.get('__ctype') == 'ctype', 'Wrong character table owner')
        result['ctype'] = verify_ctype(original, image, symbols)
    if 'exit' in objects:
        storage = 'atexit' if 'atexit' in objects else 'exit'
        check(all(owners.get(name) == storage for name in ('_atexit', '__atexitcnt', '__atexittbl'))
              and all(owners.get(name) == 'exit' for name in
                      ('_exit', '__exit', '__cexit', '__c_exit', '__exitbuf', '__exitfopen',
                       '__exitopen')), 'Wrong exit owner')
        if 'atexit' in objects:
            check(owners.get('@$bdele$qnv') == 'del' and owners.get('___ErrorMessage') == 'errormsg',
                  'Wrong runtime forwarding routine owner')
            if 'getdate' in objects:
                check(all(owners.get(n) == 'getdate' for n in ('_getdate', '_gettime')),
                      'Wrong date and time routine owner')
            if 'tzset' in objects:
                check(all(owners.get(n) == 'tzset' for n in
                          ('_tzset', '__ISDST', '__monthDay', '__tzname', '__timezone', '__daylight')),
                      'Wrong time-zone routine or table owner')
            result['runtime_order'] = verify_runtime_order(
                original, image, symbols, 'getdate' in objects, 'tzset' in objects)
        result['exit'] = verify_exit(original, image, symbols)
    if 'errexit' in objects:
        check(all(owners.get(name) == 'errexit' for name in
                  ('_abort', '__errorBox', '__errorExitBox')), 'Wrong error handler owner')
        result['errexit'] = verify_errexit(original, image, symbols)
    if 'setargv0' in objects:
        check(owners.get('__argv0') == 'setargv0' and all(owners.get(name) == 'setenv'
              for name in ('__envseg', '__envLng', '__envSize', '__environ')),
              'Wrong process environment owner')
        result['environment'] = verify_environment(original, image, symbols, link_map)
    if 'new' in objects:
        check(all(owners.get(name) == 'new' for name in
                  ('@set_new_handler$qnqv$v', '__new_handler', '@$bnew$qui', '@$bnew$qul')),
              'Wrong allocator owner')
        result['allocator'] = verify_allocator(original, image, symbols)
    if 'ioerror' in objects:
        check(all(owners.get(name) == 'ioerror' for name in
                  ('__IOERROR', '__DOSERROR', '__doserrno', '__dosErrorToSV')),
              'Wrong DOS error module owner')
        result['ioerror'] = verify_ioerror(original, image, symbols)
    if 'streams' in objects:
        check(owners.get('__setupio') == 'streams' and owners.get('__openfd') == 'files2',
              'Wrong stream initializer ownership')
        result['stream_startup'] = verify_stream_startup(
            original, image, symbols, link_map, cd_vprinter, '_stpcpy' in objects)
        if cd_vprinter:
            result['vprinter'] = verify_vprinter(original, image, symbols, '_stpcpy' in objects)
            if '_stpcpy' in objects:
                check(owners.get('__stpcpy') == '_stpcpy', 'Wrong string copy owner')
                result['stpcpy'] = verify_stpcpy(original, image, symbols)
                if 'timecvt' in objects:
                    check(all(owners.get(name) == unit for name, unit in (
                        ('_strncat', 'strncat'), ('_dostounix', 'timecvt'),
                        ('_unixtodos', 'timecvt'), ('__xfclose', 'xfclose'),
                        ('__xfflush', 'xfflush'))), 'Incorrect conversion or cleanup owner')
                    result['timecvt'] = verify_timecvt(original, image, symbols)
                if 'heap' in objects:
                    result['heap_api'] = verify_heap_api(original, image, symbols)
                if 'flushall' in objects:
                    result['flush'] = verify_flush(original, image, symbols)
                result['vector_order'] = verify_vector_order(image, symbols)
                result['heap_order'] = verify_heap_order(original, image, symbols, 'tzset' in objects)
    if 'files' in objects:
        check(owners.get('__streams') == 'files' and owners.get('__nfile') == 'files2'
              and owners.get('__openfd') == 'files2', 'Unexpected RTL file table owner')
        result['file_tables'] = verify_file_tables(original, image, symbols)
    if grouped:
        result['main_data'] = verify_main_data(original, image, manifest, symbols, link_map,
                                               joined_oregon)
        result['app_bss'] = verify_app_bss(original, image, manifest, symbols, link_map,
                                           'new' in objects, 'atexit' in objects)
        result['audio'] = verify_audio_link(original, image, manifest, symbols, link_map)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path, help='Folder containing match.json')
    parser.add_argument('--bin-dir', type=Path, required=True)
    parser.add_argument('--lib-dir', type=Path, required=True)
    parser.add_argument('--cd-heap', type=Path, metavar='TLINK70_DIR',
                        help='Use TLINK 7.0, RTM and DPMI from this folder with BC5 RLINK '
                             'for the CD 1024-byte heap and Windows 3.0 target')
    parser.add_argument('--include-dir', type=Path)
    parser.add_argument('--bc31-include-dir', type=Path, metavar='BC31_INCLUDE',
                        help='Use Borland C++ 3.1 STRING.H and the 3.1 runtime from --lib-dir '
                             'with the BC5 application build')
    parser.add_argument('--cd-runtime-order', type=Path, metavar='TLIB.EXE',
                        help='Order the full reconstructed runtime using stock BC5 library members')
    parser.add_argument('--cd-getdate', action='store_true',
                        help='Build BC5 TIME/COMMON16/GETDATE.C for the ordered runtime')
    parser.add_argument('--cd-strings', type=Path, metavar='CL.LIB',
                        help='Use the 8086 formatter, vector allocation wrappers and CD string order')
    parser.add_argument('--cd-alloc', action='store_true',
                        help='Rebuild the eight large-model allocation wrappers')
    parser.add_argument('--cd-flush', action='store_true',
                        help='Use the CD stream traversal for fflush(NULL)')
    parser.add_argument('--cd-timecvt', action='store_true',
                        help='Restore direct DOS time conversions, strncat and stream cleanup')
    parser.add_argument('--cd-vprinter', action='store_true',
                        help='Order file and vector helpers and restore direct stream setup calls')
    parser.add_argument('--cd-tzset', action='store_true',
                        help='Use the CD time-zone buffers and daylight-saving rule')
    parser.add_argument('--cd-ctype', action='store_true',
                        help='Build the CD C locale character classes ahead of the file tables')
    parser.add_argument('--cd-exit', action='store_true',
                        help='Use the CD termination callbacks and four exit modes')
    parser.add_argument('--cd-setupio', action='store_true',
                        help='Initialize the 20-file tables with the CD near startup convention')
    parser.add_argument('--cd-errexit', action='store_true',
                        help='Use the reconstructed CD abort and desktop error dialog routines')
    parser.add_argument('--cd-environment', action='store_true',
                        help='Link the reconstructed Win16 program name and environment startup')
    parser.add_argument('--cd-new', action='store_true',
                        help='Link the two reconstructed operator new overloads in grouped builds')
    parser.add_argument('--cd-ioerror', action='store_true',
                        help='Link the reconstructed DOS error module in grouped builds')
    parser.add_argument('--rtl-source-dir', type=Path,
                        help='BC5 SOURCE/RTL/SOURCE/IO/COMMON16 for the 20-file CD configuration')
    parser.add_argument('--dosbox', type=Path, required=True)
    parser.add_argument('--group-modules', action='store_true',
                        help='Recompile with CD module segments and use NOEHWL.LIB for BC5')
    parser.add_argument('--compiler-502', type=Path, help='Second compiler for mixed builds')
    parser.add_argument('--res', type=Path, help='Existing Win16 application RES file')
    parser.add_argument('--original-dir', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/otwin16')
    parser.add_argument('--require-exact', action='store_true')
    args = parser.parse_args()
    if args.bc31_include_dir:
        if not (args.group_modules and args.cd_heap):
            parser.error('--bc31-include-dir requires --group-modules and --cd-heap')
        if args.rtl_source_dir or any(value for flag, value in vars(args).items()
                                      if flag.startswith('cd_') and flag != 'cd_heap'):
            parser.error('The BC3.1 libraries replace all BC5 runtime options')
    if args.cd_runtime_order and not (args.cd_exit and args.cd_ctype and args.cd_new
                                      and args.cd_ioerror and args.cd_errexit and args.cd_setupio):
        parser.error('--cd-runtime-order requires --cd-exit --cd-ctype --cd-new '
                     '--cd-ioerror --cd-errexit --cd-setupio')
    if args.cd_getdate and not args.cd_runtime_order:
        parser.error('--cd-getdate requires --cd-runtime-order')
    if (args.cd_alloc or args.cd_flush) and not args.cd_strings:
        parser.error('--cd-alloc and --cd-flush require --cd-strings')
    if args.cd_timecvt and not args.cd_strings:
        parser.error('--cd-timecvt requires --cd-strings')
    if args.cd_strings and not args.cd_vprinter:
        parser.error('--cd-strings requires --cd-vprinter')
    if args.cd_vprinter and not args.cd_getdate:
        parser.error('--cd-vprinter requires --cd-getdate')
    if args.cd_tzset and not args.cd_runtime_order:
        parser.error('--cd-tzset requires --cd-runtime-order')
    if args.cd_ctype and not args.group_modules:
        parser.error('--cd-ctype requires --group-modules')
    if args.cd_exit and not args.group_modules:
        parser.error('--cd-exit requires --group-modules')
    if args.cd_setupio and not (args.group_modules and args.rtl_source_dir):
        parser.error('--cd-setupio requires --group-modules and --rtl-source-dir')
    if args.cd_errexit and not args.cd_environment:
        parser.error('--cd-errexit requires --cd-environment to initialize the program path')
    if args.cd_environment and not args.group_modules:
        parser.error('--cd-environment requires --group-modules')
    if args.cd_new and not args.group_modules:
        parser.error('--cd-new requires --group-modules')
    if args.cd_ioerror and not args.group_modules:
        parser.error('--cd-ioerror requires --group-modules')
    manifest = json.loads((args.build/'match.json').read_text(encoding='utf-8'))
    original = (args.original_dir / 'OREGON.EXE').read_bytes()
    check(digest(original) == manifest['exe_sha256'], 'Different reference executable')
    compiler = (args.bin_dir / 'BCC.EXE').resolve(strict=True)
    check(digest(compiler.read_bytes()) == manifest['compiler_sha256'], 'Different compiler')
    include = (args.include_dir or compiler.parent.parent/'INCLUDE').resolve(strict=True)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    directory = Path(tempfile.mkdtemp(prefix='exe-', dir=args.output_dir.resolve()))
    print(directory, flush=True)
    objects, names = read_objects(args.build, manifest, directory)
    support = compile_support(compiler, include, directory, objects)
    order = [*names, *support]
    grouped = None
    libraries = ['C0WL.OBJ', 'CWL.LIB', 'IMPORT.LIB']
    if args.group_modules:
        string_header = None
        if args.bc31_include_dir:
            string_header = bc31.stage_header(directory, args.bc31_include_dir)
        else:
            libraries.append('NOEHWL.LIB')
        source = stage_bc5(historical_sources(), directory/'src', original)
        order, grouped = group_modules(directory, manifest, compiler, args.compiler_502,
                                       include, names, support, source, string_header)
    rtl = {}
    if args.rtl_source_dir:
        rtl = build_file_tables(directory, compiler, include, args.rtl_source_dir)
        for unit in rtl:
            objects[unit] = (directory / (unit + '.obj')).read_bytes()
            order.append(unit)
    if args.cd_ioerror:
        objects['ioerror'], ioerror = build_cd_runtime(directory, compiler, include, 'ioerror.c')
        order.append('ioerror')
    if args.cd_new:
        objects['new'], allocator = build_cd_runtime(directory, compiler, include, 'new.cpp')
        order.append('new')
    environment = {}
    if args.cd_environment:
        units = ['setargv0', 'setenv']
        if args.cd_errexit:
            units.append('errexit')
        for unit in units:
            objects[unit], environment[unit] = build_cd_runtime(directory, compiler, include, unit+'.c')
            order.append(unit)
    if args.cd_setupio:
        objects['streams'], startup = build_cd_runtime(
            directory, compiler, include, 'streams.c', direct_streams=args.cd_vprinter,
            cd_strings=bool(args.cd_strings))
        order.append('streams')
    if args.cd_exit and not args.cd_runtime_order:
        objects['exit'], termination = build_cd_runtime(directory, compiler, include, 'exit.c')
        order.append('exit')
    if args.cd_ctype:
        objects['ctype'], locale = build_cd_runtime(directory, compiler, include, 'ctype.c')
        # Keep the new handler first in runtime BSS. Exit state and character
        # classes precede the stream table in the CD's initialized data.
        early = [unit for unit in ('new', 'exit') if unit in order]
        order = [unit for unit in order if unit not in early]
        pos = order.index('files') if 'files' in order else len(order)
        order[pos:pos] = [*early, 'ctype']
    tools = {}
    for folder, files in [(args.cd_heap or args.bin_dir, ('TLINK.EXE', 'RTM.EXE', 'DPMI16BI.OVL')),
                          (args.bin_dir, ('RLINK.EXE',)),
                          (args.lib_dir, libraries)]:
        for name in files:
            shutil.copyfile(folder / name, directory / name)
            tools[name] = digest((directory / name).read_bytes())
    if args.bc31_include_dir:
        runtime31 = bc31.stage_runtime(directory, order)
    if args.cd_strings:
        shutil.copyfile(args.cd_strings, directory/'CL.LIB')
        tools['CL.LIB'] = digest((directory/'CL.LIB').read_bytes())
    if args.cd_runtime_order:
        time_dir = None
        if args.cd_getdate:
            time_dir = args.rtl_source_dir.resolve().parent.parent/'TIME'/'COMMON16'
        ordered = build_runtime_order(directory, args.cd_runtime_order, compiler, include,
                                      objects, order, time_dir, args.cd_tzset, args.cd_vprinter,
                                      bool(args.cd_strings), args.cd_timecvt, args.cd_alloc, args.cd_flush)
        termination = ordered['built']['exit']
    if args.res:
        shutil.copyfile(args.res, directory / 'oregon.res')
    run_linker(args.dosbox.resolve(strict=True), directory, order, bool(args.res),
               args.group_modules, bool(args.cd_heap), bool(args.bc31_include_dir))
    linked = (directory / 'OREGON.EXE').read_bytes()
    checks = verify_link(directory, linked, objects, original, manifest, args.group_modules,
                         args.cd_vprinter, bool(args.bc31_include_dir))
    if args.cd_heap:
        checks.update(verify_windows_target(original, linked))
    if args.bc31_include_dir:
        symbols = map_symbols((directory / 'OREGON.MAP').read_text(encoding='cp437'))
        checks['file_tables'] = verify_file_tables(original, linked, symbols)
        checks['imports'] = verify_import_order(original, linked, runtime31=True)
        checks['runtime31'] = bc31.verify_runtime(original, linked, symbols, objects['msginit'])
    if grouped:
        checks['segment_layout'] = check_layout(original, linked, directory)
    if args.res:
        expected, reference = read_resources(original)
        actual, offsets = read_resources(linked)
        check(expected == actual and list(expected) == list(actual),
              'Resource order, names, flags or payloads differ')
        checks.update(resources=len(actual), res_sha256=digest(args.res.read_bytes()))
        checks['resource_layout'] = compare_layout(original, linked, expected, reference, offsets)
    report = dict(build_sha256=digest((args.build/'match.json').read_bytes()),
                  objects=names, support=support, tools=tools, checks=checks,
                  definition_sha256=digest((directory/'oregon.def').read_bytes()),
                  original_sha256=digest(original), original_bytes=len(original),
                  linked_sha256=digest(linked), linked_bytes=len(linked),
                  whole_exe_exact=linked == original)
    if args.bc31_include_dir:
        report['rtl31'] = runtime31
    if args.cd_runtime_order:
        report['rtl_order'] = ordered
    if args.cd_setupio:
        report['rtl_stream_startup'] = startup
    if args.cd_exit:
        report['rtl_exit'] = termination
    if args.cd_ctype:
        report['rtl_ctype'] = locale
    if environment:
        report['rtl_environment'] = environment
    if args.cd_new:
        report['rtl_allocator'] = allocator
    if args.cd_ioerror:
        report['rtl_ioerror'] = ioerror
    if rtl:
        report['rtl_file_tables'] = rtl
    if grouped:
        report.update(grouped_objects=grouped, link_order=order)
    (directory/'report.json').write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    if rtl:
        tables = checks['file_tables']
        print(f"Linked two 20-file runtime modules, CD offset {tables['cd']:#06x}, "
              f"linked offset {tables['linked']:#06x}, exact={tables['exact']}.")
    if args.cd_ioerror:
        errors = checks['ioerror']
        print(f"Verified {errors['bytes']} bytes of DOS error data. DGROUP fixups "
              f"{errors['linked_fixups']} linked, {errors['cd_fixups']} on CD.")
    units = (len(rtl) + int(args.cd_ioerror) + int(args.cd_new) + len(environment)
             + int(args.cd_setupio) + int(args.cd_exit) + int(args.cd_ctype))
    application_objects = len(names)
    if args.bc31_include_dir:
        application_objects -= sum(len(group) - 1 for group in bc31.OREGON_GROUPS)
        units = len(runtime31['members'])
        result = checks['runtime31']
        print(f"BC3.1 runtime at CD addresses, {result['matching_bytes']}/{result['code_bytes']} "
              f"bytes equal. Loader records exact={result['fixups_exact']}.")
    if args.cd_runtime_order:
        units += len(ordered['built']) - 1
        print(f"Runtime code at CD addresses, "
              f"{checks['runtime_order']['code_at_cd_address']} bytes exact.")
    runtime = f" and {units} RTL unit{'s' if units != 1 else ''}" if units else ""
    print(f"Linked {application_objects} objects and three support units{runtime}. Verified "
          f"{checks['publics']} publics and {checks['virtual_tables']} virtual tables.")
    code = checks['linked_code']
    print(f"Raw linked bodies at the CD address: {code['same_address_and_bytes']} "
          f"of {code['compared']} public functions, {code['bytes_at_cd_address']} bytes.")
    print(f"Resources verified {checks.get('resources', 0)}. Whole EXE exact={linked == original}")
    if args.require_exact:
        check(linked == original, 'Whole executable differs')


if __name__ == '__main__':
    main()
