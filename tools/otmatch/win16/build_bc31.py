"""Build the Win16 EXE with the DOS Borland C++ 3.1 compiler and linker.

Stage DOS filenames and quoted includes in a fresh directory. Compile the
original module groups for the link. Optionally build separate objects for
check_bc31_objects.py. DOSBox-X runs the tools only, never the game.
"""
import argparse
import csv
import json
import os
from datetime import datetime
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile

import bc31
import check_bc31_link
from build_resources import compare_layout, read_resources
from link_exe import MODULES, check_layout, segment_name
from match_win16 import ROOT, check, digest, omf_records
from win16_sources import SUBDIR_INCLUDES, cd_messages, historical_sources, unit_source


TOOLS = {
    'BCC.EXE': '87c6dfbad817eeca31c069043f08063f7122663e51932ad089e6d1c563450d3b',
    'DPMI16BI.OVL': 'ab194635a1b7dce76a5da94322dee0e4764e44c2695e95b8f78dd5add8871de2',
    'DPMILOAD.EXE': '3532fa13f0bfae5b7942d4e969e009986993fcf694721ddc7efc320bf8c81fe6',
    'DPMIMEM.DLL': '49cb706f2207f546e6f9c0a1a83885476b265edc5d64fbc3599e2997cec4c4d3',
    'TLINK.EXE': 'ab8b8b96c1bde5ff6f56c8be2c3b928d21ead7430e72b01e3b22f1fa179ad006',
    'RLINK.EXE': '7e08e28a6da28673b06e235c38c8116eb65a960e2b1ef92a53f95d4e0bb747dd',
}
# DOS.H from the later SDK declares the Windows selector step (__SegIncr).
# Use only these two headers from that kit, under distinct DOS filenames.
SELECTOR_HEADERS = {
    '_DEFS.H': ('SEGDEFS.H', 'b3ad3aea6d9cbfbd1448294cd001fcfa2936cbeca34a2e2ab816eb31424e7854'),
    'DOS.H': ('SEGDOS.H', '9cd6c3a499cf7de8a1f9f49c066ceadf9650a52f995a57b57a31470ac09fda7f'),
}
SOURCE = ROOT/'src/otwin16'
# 3.1 supplies random, randomize and atoi from STDLIB.H. It emits the
# virtual tables in the owning modules. Keep a separate atoi control.
UNITS = {u: module for module, group in MODULES.items() for u in group.split()
         if u not in ('random', 'vtables', 'wndtable')}
# Standalone object checks compile these methods in their own units.
# The full build emits them from headers. LANDMARK.INL includes
# the pointer definition from LANDMARK.CPP before the first method.
ACCESSOR_UNITS = frozenset("""
    landmark center aboutani usermsg gameitems health shopinfo boxstate trailinfo
    riverframes travelstate animate hunting
""".split())
CONFIG = """[sdl]
output=surface
fullscreen=false
showmenu=false
[dosbox]
memsize=32
[cpu]
cycles=max
[mixer]
nosound=true
[midi]
mididevice=none
[sblaster]
sbtype=none
[dos]
network redirector=false
automountall=false
startcmd=false
dos clipboard api=false
dos clipboard device enable=false
lfn=false
[ipx]
ipx=false
[ne2000]
ne2000=false
"""


def write(path, text):
    path.write_text(text, encoding='latin1', newline='\r\n')


def stage_tools(args, folder, *, link=False):
    for name, expected in TOOLS.items():
        if (name == 'BCC.EXE' and link) or (name in ('TLINK.EXE', 'RLINK.EXE') and not link):
            continue
        path = args.rlink if name == 'RLINK.EXE' else args.bin_dir/name
        if not path.is_file():
            path = path.with_name(path.name+'.dos')
        data = path.read_bytes()
        check(digest(data) == expected, f'Unexpected tool version for {name}')
        (folder/name).write_bytes(data)


def execute(dosbox, folder, commands):
    write(folder/'build.conf', CONFIG)
    lines = ['@echo off', 'set PATH=C:\\;%PATH%', 'set TEMP=C:\\']
    for command in commands:
        check(len(command) < 126, f'DOS command too long: {command}')
        lines.extend((command, 'if errorlevel 1 goto finish'))
    write(folder/'build.bat', '\n'.join(lines + ['echo ok>build.ok', ':finish', 'exit', '']))
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
               TEMP=str(folder), TMP=str(folder))
    with (folder/'dosbox.log').open('wb') as log:
        subprocess.run([dosbox, '-silent', '-fastlaunch', '-nomenu', '-nogui',
                        '-noautoexec', '-noconsole', '-conf', 'build.conf',
                        '-c', f'mount c "{folder}"', '-c', 'c:', '-c', 'config -securemode',
                        '-c', 'build.bat', '-c', 'exit'], cwd=folder, env=env, timeout=600,
                       stdout=log, stderr=subprocess.STDOUT, check=True,
                       creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    check((folder/'build.ok').is_file(), f'Build failed, see *.txt and dosbox.log in {folder}')


# Eight SDK headers appear in the CD debug records. Three internal
# headers appear only in the object dependencies. All eleven share
# the same distribution time in the 3.1 kit. Check each before dating it.
SDK_PATH = r'C:\BORLANDC\INCLUDE'
SDK_HEADERS = {
    '_DEFS.H': '650a4264602e05373f4a89be0b0e3385ee029cd54c39090ab1d3a34b71735db9',
    '_NFILE.H': 'f6cf70ec6fe8197383998907461e7c5b029ba6dae30ccdd73341e25c7230f691',
    '_NULL.H': 'f6f0a111fb3efa55b0ba557d81076586d3a888ba0af0b6823700c8008137fdf8',
    'COMMDLG.H': 'bacfcc552a532046b6998d869af3d14d49edb9a698838e977fb74d14dd372c23',
    'DOS.H': '62da21330e10b095897056e85c13d7d026da4006488e282752f018556ea5ed86',
    'MMSYSTEM.H': '50f267f83f79d191284c644136e42fc9ed7881247f135023a4786183f89f1a9b',
    'STDIO.H': 'a11e0f45a8ef21d9ea702b49001da1e9980ef664c999b1c88a78ef7571c594ac',
    'STDLIB.H': 'bc63b47de5cd3741912dd5ff606e12a29892c3a1387feca4f1429150ceaa3fa5',
    'STRING.H': bc31.SDK['STRING.H'],
    'TIME.H': '0463a44c84f31fff01811ad374f0a81778cd7ff40ab95fcd3519411cea284785',
    'WINDOWS.H': '9c53eddce7bd08237aee8ca40c6f5d16be9c22b8aef33f7b71e00389029b6eb0',
}


def date_compatibility_header(path):
    # No date survives for these supplemental inputs. Use the first DOS
    # date for deterministic object dependencies and the SEGDOS.H record.
    epoch = datetime(1980, 1, 1).timestamp()
    os.utime(path, (epoch, epoch))


def date_project_sources(folder):
    """Restore DOS local times on the private grouped build inputs only."""
    # The CD debugger stores a date for every inclusion. Repeated uses of
    # the same name agree, so each input needs only a single timestamp.
    with Path(__file__).with_name('bc31-source-dates.csv').open(encoding='ascii', newline='') as file:
        dates = list(csv.DictReader(file))
    names = {row['file'] for row in dates}
    check(len(names) == len(dates) == 54 and
          {name for name in names if name.endswith('.CPP')} == {m+'.CPP' for m in MODULES},
          'Incomplete Borland project dates')
    for row in dates:
        name = row['file']
        # BCC retains the long spelling CONSTANTS.H in five modules.
        check(name == 'CONSTANTS.H' or re.fullmatch(r'[A-Z0-9_]{1,8}\.(CPP|H)', name),
              f'Invalid DOS project filename {name}')
        stamp = datetime.fromisoformat(row['modified']).timestamp()
        os.utime(folder/name.lower(), (stamp, stamp))


def stage_sources(folder, source, messages):
    """Resolve each project include before shortening its name for DOS."""
    files = {}
    templates = historical_sources()
    include_dirs = [templates / path for path in SUBDIR_INCLUDES.values()]
    units = {unit_source(templates, u).resolve(): u[:8]+'.cpp' for u in UNITS}
    check(len(set(units.values())) == len(UNITS) == 64, 'Duplicate DOS object name')

    def stage(path):
        check(path.is_relative_to(templates), f'Not a Win16 source: {path}')
        key = 'src/otwin16/' + path.relative_to(templates).as_posix()
        if key in files:
            return files[key]['name']
        # Keep the root header names in the debugger. Nested headers with
        # the same basename still need distinct aliases.
        header = path.suffix.lower() == '.h'
        if header and len(path.stem) <= 8 and (path.parent == templates or
                                              not (templates/path.name).exists()):
            name = path.name
        else:
            name = units.get(path, f'i{len(files):03d}{path.suffix}')
        check(not any(r['name'].lower() == name.lower() for r in files.values()),
              f'Duplicate staged filename {name} for {key}')
        data = path.read_bytes()
        files[key] = dict(name=name, sha256=digest(data))

        def include(match):
            for root in (templates, path.parent, *include_dirs):
                target = (root/match[2]).resolve()
                if target.is_file():
                    return match[1]+stage(target)+'"'
            raise ValueError(f'Unresolved include in {key}: {match[2]}')

        text = data.decode('latin1').replace('\r\n', '\n')
        text = cd_messages.expand(text, messages)
        dest = folder if header else source
        write(dest/name, re.sub(r'(?m)^([ \t]*#include[ \t]*")([^"]+)"', include, text))
        return name

    for path in units:
        stage(path)
    return files


# Preserve the common header order in the original source records. Among
# other things this determines which header supplies size_t and wchar_t.
MODEL_MODULES = ('USERGAME', 'LANDMARK', 'USERMSG', 'RNDEVENT', 'TRDMODEL',
                 'RIVMODEL', 'GRAVES', 'LOADSAVE')


def module_headers(module):
    if module in MODEL_MODULES:
        sdk = 'windows mmsystem stdio stdlib'
    elif module == 'MCIWRAP':
        sdk = 'windows string mmsystem'
    elif module in ('WHOAMI', 'STRTDATE'):
        sdk = 'string stdlib windows mmsystem'
    elif module in ('STORE', 'OREGON'):
        sdk = 'stdlib stdio windows mmsystem'
    elif module == 'ANIMATE':
        # The two SDK versions share a guard for _DEFS.H. Load the
        # selector declarations' calling conventions before STRING.H.
        sdk = 'segdefs string windows mmsystem'
    elif module in ('LOG', 'TRVBOX'):
        sdk = 'string windows mmsystem'
    else:
        sdk = 'stdlib windows mmsystem'
    # STDLIB supplies size_t and wchar_t here, so STRING contributes no
    # source entry of its own. Its position before WINDOWS reproduces
    # the order of the CD function types.
    if module in ('GENDLG', 'OTCTRL', 'LEGENDS', 'TITLE', 'STORE', 'TRVDLG',
                  'GB', 'RIVER', 'TRAVEL', 'DEATH', 'SCORE', 'OREGON'):
        sdk = sdk.replace('windows', 'string windows')
    headers = ''.join(f'#include <{name}.h>\n' for name in sdk.split())
    # The original unit lists put the model declarations first, then
    # the window types used by each screen. Keep these dependencies in
    # the grouped build so a standalone source only needs its own headers.
    project = []
    if module not in ('GENDLG', 'MCIWRAP'):
        # In nine modules the journey record preceded the general
        # constants. Four of those used the plural spelling.
        constants = ('constants' if module in ('OTCTRL', 'LEGENDS', 'TITLE', 'WELCOME', 'WHOAMI')
                     else 'constant')
        if module in ('LEGENDS', 'TITLE', 'WELCOME', 'WHOAMI', 'STRTDATE',
                      'STORE', 'LOG', 'TRVBOX', 'OREGON'):
            project.extend(('usergame', constants))
        else:
            project.extend((constants, 'usergame'))
        if module in MODEL_MODULES or module == 'TRAVEL':
            project.append('usermsg')
        if module != 'SCORE':
            project.append('landmark')
    if module in MODEL_MODULES:
        project.extend(('rndevent', 'rivmodel', 'graves'))
    elif module in ('TRVDLG', 'TRAVEL', 'RAFTING'):
        project.append('rndevent')
    elif module == 'OREGON':
        project.append('usermsg')
    project.append('oregon')
    if module == 'LOADSAVE':
        project.append('animate')
    if module == 'TRVBOX':
        project.append('rndevent')
    if module == 'LOADSAVE' or module not in (*MODEL_MODULES, 'MCIWRAP', 'LEGENDS', 'ANIMATE'):
        project.append('otctrl')
    screens = {
        'ABOUT': 'animate',
        'LEGENDS': 'legends',
        'TITLE': 'legends title log',
        'WELCOME': 'welcome',
        'STORE': 'usermsg log',
        'LOG': 'log',
        'TRVBOX': 'trvbox log animate river travel',
        'TRADE': 'log trvbox animate river travel',
        'TRVDLG': 'log trvbox animate hunting rivmodel river graves travel',
        'ANIMATE': 'animate',
        'HUNTING': 'animate hunting',
        'RIVER': 'animate rivmodel river',
        'RAFTING': 'animate rafting',
        'TRAVEL': 'log trvbox animate hunting rivmodel river travel',
        'DEATH': 'graves',
        'LOADSAVE': 'trvbox log river travel',
        'SCORE': 'legends score',
        'OREGON': 'animate legends title welcome log trvbox hunting rafting river travel',
    }
    project.extend(screens.get(module, '').split())
    headers += ''.join(f'#include "{name}.h"\n' for name in project)
    if module == 'ANIMATE':
        # Only the selector constant is needed. In ANSI mode the later
        # vendor header omits four unrelated inline DOS memory helpers.
        # Restore Borland extensions before compiling any game code.
        headers += '#pragma option -A\n#include <segdos.h>\n#pragma option -A-\n'
    return headers


# Only the original project headers belong in Borland's per-module
# source list. Assemble local implementation fragments at the include
# site, leaving the original project headers as separate files.
PROJECT_INCLUDE = re.compile(r'(?m)^[ \t]*#include[ \t]*"([^"]+)"')


SDK_INCLUDE = re.compile(r'(?m)^[ \t]*#include[ \t]*<([^>]+)>[ \t]*\n')


# The later Borland compiler is used for the independent object checks.
# Select only literal, unnested compiler-version branches when assembling
# the 3.1 implementation. The 5.x workarounds would otherwise occupy
# source lines in the debugger even when BCC skips their instructions.
# Leave header guards, nested conditions and all other tests to BCC.
BC31_BRANCHES = {'== 0x410': True, '!= 0x410': False,
                 '< 0x500': True, '>= 0x500': False}
COMPILER_BLOCK = re.compile(
    r'^#if __BORLANDC__ (?P<test>== 0x410|!= 0x410|< 0x500|>= 0x500)[ \t]*(?://[^\n]*)?\n'
    r'(?P<yes>(?:(?![ \t]*#\s*(?:if|elif|else|endif))[^\n]*\n)*)'
    r'(?:^#else[ \t]*\n(?P<no>(?:(?![ \t]*#\s*(?:if|elif|else|endif))[^\n]*\n)*))?'
    r'^#endif[ \t]*(?:\n|\Z)', re.MULTILINE)


def bc31_implementation(text):
    def choose(match):
        branch = 'yes' if BC31_BRANCHES[match['test']] else 'no'
        return match[branch] or ''

    return COMPILER_BLOCK.sub(choose, text)


# The CD puts the crossing animation on RIVMODEL.CPP line 18 and the
# portraits on TRDMODEL.CPP lines 23-31. In those files, assemble each
# private state header as a single declaration. The original includes
# already declare the classes. Leave anything beyond a simple guarded
# struct with optional declarations and prototypes to the compiler.
STATE_HEADER = re.compile(
    r'#ifndef (\w+) #define \1 '
    r'(?:class \w+; )?(struct \w+ \{ (?:static [\w *]+(?:\[\d*\])?; )+\};)'
    r'((?: [\w *]+\([\w *,]*\);)*) #endif')


# Several modules also build as sets of separate objects.
# Select their simple module guards before expanding includes so each
# method appears once and the compiler sees the original method order.
GROUPED_BLOCK = re.compile(
    r'^#(ifdef|ifndef) OTWIN_GROUPED[ \t]*\n'
    r'((?:(?![ \t]*#\s*(?:if|elif|else|endif))[^\n]*\n)*)'
    r'(?:^#else[ \t]*\n((?:(?![ \t]*#\s*(?:if|elif|else|endif))[^\n]*\n)*))?'
    r'^#endif[ \t]*(?:\n|\Z)', re.MULTILINE)


def event_ids(text):
    """Group the named resource numbers in the dialog's compact prelude."""
    code = ' '.join(re.sub(r'//[^\n]*', '', text).split())
    table = re.fullmatch(r'#ifndef (\w+) #define \1 enum TrailEventId \{ (.+) \}; #endif', code)
    if not table:
        return None
    names = table[2].split(', ')
    check(all(re.fullmatch(r'\w+ = \d+', item) for item in names), 'Unexpected event identifier')
    # Keep each line short enough for the DOS compiler. RNDEVENT uses
    # the same header, with the full source layout at its own include.
    groups = [', '.join(names[i:i+9]) for i in range(0, len(names), 9)]
    return 'enum TrailEventId { ' + ',\n    '.join(groups) + ' };'


def state_declaration(text):
    """Retain the declaration and any flag tested by the landmark methods."""
    code = ' '.join(re.sub(r'//[^\n]*', '', text).split())
    match = STATE_HEADER.fullmatch(code)
    if not match:
        return None
    guard, declaration, prototypes = match.groups()
    # LANDMARK.H tests these two guards before defining inline methods.
    if guard in ('OTWIN16_GAMEVARS_H', 'OTWIN16_STORE_PRICES_H'):
        declaration = '#define ' + guard + '\n' + declaration
    if prototypes:
        declaration += '\n' + prototypes.strip().replace('; ', ';\n')
    return declaration


# Put private declarations next to the header that defines their type when
# the CD has room before the first executable line. Moving them across an
# inline method in other units would change its recorded source location.
STATE_HEADERS = {
    'Messages': ('usermsg.h', ('usergame', 'landdata', 'evtbase', 'trdmodel',
                              'rivmodel', 'travel', 'oregon')),
    'Graveyard': ('graves.h', ('usergame', 'evtbase')),
    'Events': ('rndevent.h', ('trvbox', 'travel', 'trvdlg', 'rivmodel', 'evtbase')),
    'Route': ('landmark.h', ('trvbox', 'loadsave', 'oregon')),
}


def group_state(module, text):
    if module == 'oregon':
        # The main window needs the two lifetime functions before the
        # journey record. The defining unit sees them after the price table.
        include = '#include "usergame.h"\n'
        declarations = 'void InitGameData();\nvoid CleanupGameData();\n'
        check(text.count(include) == 1 and text.count(declarations) == 1,
              'Unexpected game data prototypes')
        text = text.replace(declarations, '').replace(include, declarations + include)
    for owner, (header, modules) in STATE_HEADERS.items():
        if module not in modules:
            continue
        include = f'#include "{header}"\n'
        declaration = re.findall(r'^struct ' + owner + r' \{[^\n]*\};\n', text, re.M)
        check(len(declaration) == 1 and text.count(include) == 1,
              f'Unexpected {owner} declaration in {module}')
        # The event record precedes the entry points in RNDEVENT.H.
        # Declare CurrentEvent with the static member so the defining
        # unit can omit the entire declaration in the file-scope build.
        if owner == 'Events':
            block = declaration[0] + include
        else:
            block = include + declaration[0]
        text = text.replace(declaration[0], '').replace(include, block)
    if module == 'rivmodel':
        # USERMSG.H already includes USERGAME.H before its first declaration.
        # This keeps crossinganimation on RIVMODEL.CPP line 18.
        text = text.replace('#include "usergame.h"\n', '', 1)
    return text


def grouped_source(folder, source, prefix, group, dependencies):
    headers = set(PROJECT_INCLUDE.findall(prefix))
    sdk = set(SDK_INCLUDE.findall(prefix))
    if 'usergame.h' in headers:
        sdk.add('string.h')  # USERGAME.H uses strncpy in the grouped build.
    # Both spellings can reach the same guarded constants via other headers.
    if 'constants.h' in headers:
        headers.add('constant.h')
    # LANDMARK.H uses the journey and price data only in modules which
    # include those private declarations. Keep the declarations in the
    # owning .CPP, ahead of the first inline method that refers to them.
    # Includes inside an implementation fragment stay at their point
    # of use, as in GetSceneID after InitData has loaded the landmark.
    early = {}
    # Keep each private model declaration once, at its first use.
    # Consume the entire include line when the prefix already supplies it.
    model = group[0] in ('landdata', 'graves', 'rivmodel', 'trdmodel', 'usergame', 'trvbox',
                         'supply', 'loadsave', 'score', 'mciwrap', 'evtbase', 'trade',
                         'trvdlg', 'travel', 'riverani', 'rafting', 'huntgame', 'oregon')
    includes = PROJECT_INCLUDE
    if model:
        if 'stdlib.h' in sdk:
            headers.add('random.h')
        includes = re.compile(PROJECT_INCLUDE.pattern + r'[ \t]*\n')
    declarations = set()

    def expand(name, parents=()):
        check(name not in parents, f'Recursive implementation include: {name}')
        path = (folder if name.endswith('.h') else source)/name
        text = path.read_text('latin1')
        if not name.endswith('.h'):
            text = bc31_implementation(text)
        if group[0] in ('landdata', 'supply', 'evtbase', 'trvdlg', 'travel', 'riverani',
                        'rafting', 'huntgame', 'oregon'):
            text = GROUPED_BLOCK.sub(lambda m: m[2] if m[1] == 'ifdef' else m[3] or '', text)

        def include(match):
            child = match[1]
            if child == 'midi.h':
                # As with STRING after STDLIB, these prototypes supply
                # types but introduce no source entry of their own.
                return match[0]
            if child in headers:
                return ''
            if child in dependencies and 'landmark.h' in headers and not name.endswith('.inl'):
                if child not in early:
                    declaration = expand(child, (*parents, name))
                    # In STORE and TRDMODEL the price array precedes the journey record.
                    prices = (group[0] in ('store', 'trdmodel') and
                              'OTWIN16_STORE_PRICES_H' in declaration)
                    early[child] = ('usergame' if prices else 'landmark', declaration)
                return ''
            # The nine window units include the same guarded declarations.
            # Keep their first expansion, as the preprocessor does for a
            # single OREGON.CPP. Method fragments stay at the use site.
            if group[0] == 'oregon' and child.endswith('.h'):
                headers.add(child)
            body = expand(child, (*parents, name)).removesuffix('\n')
            # In OREGON the AppState tag precedes Main in declaration
            # order. It is private to the window and title sources.
            if group[0] == 'oregon' and body.startswith('#ifndef OTWIN16_APP_STATE_H\n'):
                early[child] = ('oregon', body + '\n')
                return ''
            return body + '\n' if model else body

        # BCC starts another line group at an include even if the
        # include guard rejects it. Supply the module headers once.
        text = SDK_INCLUDE.sub(lambda m: '' if m[1] in sdk else m[0], text)
        # Taking STRING into the prelude also moves the first window
        # header there. Consume its full line as in the model groups.
        if (group[0] in ('otctrl', 'legends', 'title', 'store', 'guide', 'death')
                and name == group[0]+'.cpp'):
            text = re.sub(r'^#include "(otctrl|oregon)\.h"\n', '', text, count=1, flags=re.M)
        text = includes.sub(include, text)
        if model and name.endswith('.h'):
            declaration = state_declaration(text)
            if not declaration and group[0] == 'trvdlg':
                declaration = event_ids(text)
            if declaration:
                check(name not in declarations, f'Repeated model state declaration: {name}')
                declarations.add(name)
                return declaration + '\n'
        return text

    body = '\n'.join(expand(u[:8]+'.cpp') for u in group)
    for header, declaration in early.values():
        include = f'#include "{header}.h"'
        check(prefix.count(include) == 1, f'Missing or repeated {header} header in {group[0]}')
        prefix = prefix.replace(include, declaration + include, 1)
    return group_state(group[0], prefix + body)


def compile_sources(args, root, separate, *, cpu_edits=None, file_globals=False):
    folder = root/('objects' if separate else 'modules')
    folder.mkdir()
    stage_tools(args, folder)
    source = folder if separate else folder/'src'
    source.mkdir(exist_ok=True)
    messages = cd_messages.messages((args.original_dir/'OREGON.EXE').read_bytes(), 'win31_exe')
    files = stage_sources(folder, source, messages)
    if cpu_edits is not None:
        # Keep the command-line CPU choice, all non-CPU settings and even
        # the line numbers. Leave SDK and project headers untouched.
        def without_cpu(match):
            options = [s for s in match[1].split() if s not in ('-2', '-3')]
            return '#pragma option ' + ' '.join(options) if options else ''

        for name, entry in files.items():
            path = source/entry['name']
            if path.suffix not in ('.cpp', '.inl'):
                continue
            text = path.read_text('latin1')
            trial = re.sub(r'(?m)^#pragma option ([^\n]+)', without_cpu, text)
            if trial != text:
                write(path, trial)
                cpu_edits[name] = sum(a != b for a, b in zip(text.splitlines(), trial.splitlines()))
    include = folder/'BORLANDC'/'INCLUDE'
    include.mkdir(parents=True)
    headers = {}
    for path in sorted(args.include_dir.iterdir()):
        if path.suffix.lower() == '.h' and path.is_file() and len(path.stem) <= 8:
            data = path.read_bytes()
            (include/path.name).write_bytes(data)
            headers[path.name] = digest(data)
    stamp = datetime(1992, 6, 10, 3, 10).timestamp()
    for name, sha256 in SDK_HEADERS.items():
        check(digest((include/name).read_bytes()) == sha256, f'Unexpected SDK header {name}')
        os.utime(include/name, (stamp, stamp))
    later = args.bc5_include_dir or (args.rlink.parent.parent/'INCLUDE')
    for header, (alias, expected) in SELECTOR_HEADERS.items():
        data = (later/header).read_bytes()
        check(digest(data) == expected, f'Unexpected BC5 selector header {header}')
        check(not (include/alias).exists(), f'Conflicting SDK header {alias}')
        (include/alias).write_bytes(data)
        date_compatibility_header(include/alias)
        headers[alias] = expected
    commands = []
    if separate:
        inputs = {u[:8]: module for u, module in UNITS.items()}
    else:
        inputs = {module.lower(): module for module in MODULES}
        # Five original module lists spell CONSTANT.H with a final S.
        # Both names describe the same declarations, including their lines.
        shutil.copy2(folder/'constant.h', folder/'constants.h')
        dependencies = {entry['name'] for path, entry in files.items()
                        if Path(path).name in ('gamevars.h', 'store_prices.h')}
        for name, module in inputs.items():
            group = [u for u, owner in UNITS.items()
                     if owner == module and u not in ACCESSOR_UNITS and u != 'dialognum']
            # RIVER includes the constructor and setup methods between
            # RefreshObject and SinkSound in the main unit.
            if module == 'RIVER':
                group.remove('riverobj')
            prefix = '#define OTWIN_GROUPED 1\n'
            prefix += module_headers(module)
            # Compile each group as its original .CPP. A chain of #includes
            # made Borland record each split .CPP as another header.
            text = grouped_source(folder, source, prefix, group, dependencies)
            if file_globals:
                from link_bc31_names import file_scope
                text = file_scope(name, text)
            write(folder/(name+'.cpp'), text)
        if file_globals:
            # Two inline LANDMARK.H accessors use data defined in USERGAME.
            from link_bc31_names import consumer_references
            header = folder/'landmark.h'
            write(header, consumer_references(header.read_text('latin1')))
        date_project_sources(folder)
        # BCC records both dependencies even though neither header has
        # a dated source entry on the CD. Keep repeat builds identical.
        for name in ('module.h', 'midi.h'):
            date_compatibility_header(folder/name)
    for name, module in inputs.items():
        # RIVMODEL uses 286 instructions for the river calculations.
        cpu = '-2' if module == 'RIVMODEL' else '-3'
        if separate and name == 'dialognu':
            cpu += ' -A'
        headers_arg = SDK_PATH if separate else 'src;' + SDK_PATH
        browser = '-R ' if args.browser and not separate else ''
        commands.append(f'bcc -c -a- -ml -v {browser}-O- -I{headers_arg} -W {cpu} '
                        f'-zC{segment_name(module)} {name}.cpp >{name}.txt')
    execute(args.dosbox, folder, commands)
    objects = {}
    for name in inputs:
        data = (folder/(name+'.obj')).read_bytes()
        list(omf_records(data))
        objects[name] = digest(data)
    return dict(sources=files, sdk_headers=headers, commands=commands, objects=objects)


def compare_cpu_options(args, root, original, baseline, projection):
    """Measure the effects of local CPU options without changing the product."""
    import check_bc31_objects as checker

    trial = root/'cpu-trial'
    trial.mkdir()
    edits = {}
    inputs = compile_sources(args, trial, True, cpu_edits=edits)
    for key in ('sources', 'sdk_headers', 'commands'):
        check(inputs[key] == baseline[key], f'Changed {key} during CPU trial')
    changed = []
    for unit in UNITS:
        path = Path('objects')/(unit[:8] + '.obj')
        before = checker.read_unit(unit, (root/path).read_bytes())
        after = checker.read_unit(unit, (trial/path).read_bytes())
        # Code, fixups and owned storage. Debug records are excluded.
        if before[:3] != after[:3]:
            changed.append(unit)
    result = checker.verify(original, trial/'objects')
    (trial/'projection.json').write_text(json.dumps(result, indent=2, sort_keys=True)+'\n')
    old = {n for n, row in projection['functions'].items() if row['exact']}
    new = {n for n, row in result['functions'].items() if row['exact']}
    print(f'CPU trial: {sum(edits.values())} directives in {len(edits)} files, '
          f'{len(changed)} changed units, {len(old-new)} losses, {len(new-old)} gains.')
    return dict(removed_by_file=edits, changed_units=changed, objects=inputs['objects'],
                losses=sorted(old-new), gains=sorted(new-old), coverage=result['coverage'])


def link(args, root, *, cd_names=False, file_globals=False, c_declarations=False):
    check(not c_declarations or (file_globals and args.cd_link and not cd_names),
          'C declarations require the file-scope CD build')
    folder = root/('abi' if c_declarations else 'names' if cd_names else 'link')
    folder.mkdir()
    stage_tools(args, folder, link=True)
    # Let TLINK search IMPORT before CWL. Listing extracted runtime
    # members here reverses GLOBALREALLOC and GLOBALSIZE in the debugger.
    libraries = ('IMPORT.LIB', 'CWL.LIB')
    runtime = {}
    for name in ('C0WL.OBJ', *libraries):
        data = bc31.sdk_file(args.lib_dir, name)
        (folder/name).write_bytes(data)
        runtime[name] = digest(data)
    order = [key.lower() for key in MODULES]
    for name in order:
        shutil.copyfile(root/'modules'/(name+'.obj'), folder/(name+'.obj'))
    selectors = None
    if args.cd_link:
        from link_bc31_imports import stage_selectors
        selectors = stage_selectors(folder, file_globals=file_globals)
    bindings = None
    if cd_names or file_globals:
        from link_bc31_names import stage_names
        bindings = stage_names(folder, order, file_globals=file_globals)
    if c_declarations:
        from link_bc31_declarations import stage_declarations
        bindings['declarations'] = stage_declarations(folder, order)
    shutil.copyfile(args.res, folder/'oregon.res')
    write(folder/'oregon.def', (SOURCE/'oregon.def').read_text('ascii'))
    objects = ['c0wl', *order]
    lines = [' '.join(objects[i:i+7]) for i in range(0, len(objects), 7)]
    # TLINK 5.1 treats /V3.0 as /V, which merges duplicate debug types.
    # Preserve the CD's per-module definitions. RLINK sets the Windows version.
    search = ' '.join(Path(lib).stem.lower() for lib in libraries)
    write(folder/'link.rsp', '/Twe /c /s /v /A=512 /P=16 ' + '+\n'.join(lines) +
          f',oregon.exe,oregon.map,{search},oregon.def\n')
    execute(args.dosbox, folder, ['tlink @link.rsp >link.txt',
                                  'rlink -V3.0 oregon.res oregon.exe >bind.txt'])
    return dict(inputs=objects, libraries=libraries, runtime=runtime, selector_imports=selectors,
                name_bindings=bindings, resources=digest(args.res.read_bytes()),
                definition=digest((folder/'oregon.def').read_bytes()))


def compare(original, folder):
    """Measure the unmodified file, then explain the segment and resource results."""
    image = (folder/'oregon.exe').read_bytes()
    expected, reference = read_resources(original)
    actual, offsets = read_resources(image)
    check(expected == actual and list(expected) == list(actual), 'Different resources')
    layout = compare_layout(original, image, expected, reference, offsets)
    segments = check_layout(original, image, folder)
    for row in segments:
        start, data, fixups = bc31.segment(original, row['segment'])
        pos, rebuilt, records = bc31.segment(image, row['segment'])
        row.update(original_offset=start, linked_offset=pos, bytes_exact=data == rebuilt,
                   matching_bytes=sum(a == b for a, b in zip(data, rebuilt)),
                   original_fixups=len(fixups), linked_fixups=len(records),
                   fixups_exact=fixups == records)
    check(segments[0]['bytes_exact'] and segments[0]['original_offset'] == segments[0]['linked_offset'],
          'Different startup or runtime code')

    def debug_start(data):
        signature, size = struct.unpack_from('<4sI', data, len(data)-8)
        pos = len(data)-size
        check(signature == b'NB02' and pos > 0 and data[pos:pos+4] == signature,
              'Missing Borland debug records')
        return pos

    cd_start, new_start = debug_start(original), debug_start(image)
    return dict(original_bytes=len(original), linked_bytes=len(image), sha256=digest(image),
                exact=image == original, original_debug=cd_start,
                linked_debug=new_start, segments=segments, resources=len(actual),
                exact_before_debug=original[:cd_start] == image[:new_start],
                resource_layout=layout, different_bytes=max(len(image), len(original)) -
                sum(a == b for a, b in zip(image, original)))


def build_globals(args, root, original, baseline):
    """Repeat BCC with ordinary file-scope definitions in the eight data owners."""
    from check_bc31_types import GLOBAL_CONSUMERS

    project = root/'globals'
    project.mkdir()
    units = compile_sources(args, project, False, file_globals=True)
    for key in ('sources', 'sdk_headers', 'commands'):
        check(units[key] == baseline[key], f'Changed {key} between grouped builds')
    changed = {name for name, sha in units['objects'].items() if baseline['objects'][name] != sha}
    check(changed == {name.lower() for name in GLOBAL_CONSUMERS}, 'Changed global data consumers')
    info = link(args, project, file_globals=True)
    image = compare(original, project/'link')
    result = check_bc31_link.compare(original, (project/'link/oregon.exe').read_bytes(),
                                     browser=project/'modules')
    check_bc31_link.check_recovered_debug(result, file_globals=True)
    check(image['exact_before_debug'] and result['same_address_and_bytes'] == 545,
          'Changed program in the compiler globals link')
    (project/'linked.json').write_text(json.dumps(result, indent=2, sort_keys=True)+'\n')
    report = dict(tools=TOOLS, original_sha256=check_bc31_link.CD_EXE, file_globals=True,
                  modules=units, link=info, image=image,
                  linked={k: v for k, v in result.items() if k != 'functions'})
    (project/'build.json').write_text(json.dumps(report, indent=2, sort_keys=True)+'\n')
    count = result['headers']['matching_definitions']
    print(f"Compiler globals link matched {count:,} definitions. "
          f"{image['different_bytes']:,} differing file positions.", flush=True)
    return dict(image=image, changed_modules=sorted(changed), matching_definitions=count)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bin-dir', type=Path, required=True, help='Borland C++ 3.1 DOS tools')
    parser.add_argument('--include-dir', type=Path, required=True, help='3.1 SDK headers')
    parser.add_argument('--bc5-include-dir', type=Path,
                        help='BC5 DOS.H and _DEFS.H (default: INCLUDE alongside BIN)')
    parser.add_argument('--lib-dir', type=Path, required=True, help='3.1 large model library directory')
    parser.add_argument('--rlink', type=Path, required=True, help='Borland Resource Linker 5.0')
    parser.add_argument('--dosbox', type=Path, required=True, help='DOSBox-X SDL2 executable')
    parser.add_argument('--res', type=Path, required=True, help='build_resources.py exe-probe/oregon.res')
    parser.add_argument('--original-dir', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/otwin16')
    parser.add_argument('--objects', action='store_true', help='Also build and compare 64 separate objects')
    parser.add_argument('--cd-link', action='store_true',
                        help='Link the ANIMATE selector constants as data imports')
    parser.add_argument('--cd-names', action='store_true',
                        help='Also link the compiled modules with historical C symbol names')
    parser.add_argument('--cd-globals', action='store_true',
                        help='Compile file-scope definitions and typed consumers and check a new link')
    parser.add_argument('--browser', action='store_true',
                        help='Compile the linked modules with -R and verify browser lines')
    parser.add_argument('--compare-cpu-options', action='store_true',
                        help='Repeat the separate build without local -2 and -3 options')
    parser.add_argument('--require-exact', action='store_true', help='Fail unless the entire EXE matches')
    args = parser.parse_args()
    if (args.cd_names or args.cd_globals) and not (args.cd_link and args.browser):
        parser.error('--cd-names and --cd-globals require --cd-link and --browser')
    args.dosbox = args.dosbox.resolve(strict=True)
    original = (args.original_dir/'OREGON.EXE').read_bytes()
    check(digest(original) == check_bc31_link.CD_EXE, 'Expected Windows 3.1 CD EXE')
    args.output_dir.mkdir(parents=True, exist_ok=True)
    root = Path(tempfile.mkdtemp(prefix='bc31-', dir=args.output_dir.resolve()))
    print(root, flush=True)
    report = dict(tools=TOOLS, original_sha256=check_bc31_link.CD_EXE)
    report['modules'] = compile_sources(args, root, False)
    report['link'] = link(args, root)
    result = report['image'] = compare(original, root/'link')
    scopes = check_bc31_link.compare(original, (root/'link/oregon.exe').read_bytes(),
                                    browser=root/'modules' if args.browser else None)
    if args.browser:
        print(f"Checked {scopes['browser']['entries']} linked browser references.")
    (root/'linked.json').write_text(json.dumps(scopes, indent=2, sort_keys=True)+'\n')
    report['linked'] = {key: value for key, value in scopes.items() if key != 'functions'}
    print(f"Linked EXE: {result['different_bytes']:,} differing file positions. "
          f"{result['resources']} resources verified.", flush=True)
    print(f"Same bytes and address in the link: {scopes['same_address_and_bytes']}/"
          f"{scopes['scopes']} scopes.", flush=True)
    if result['exact_before_debug']:
        print(f"All {result['original_debug']:,} bytes before the debug directory match.", flush=True)
    if args.cd_names or args.cd_globals:
        check_bc31_link.check_recovered_debug(scopes)
    if args.cd_names:
        from check_bc31_names import verify_link
        info = link(args, root, cd_names=True)
        named_image = compare(original, root/'names')
        named = verify_link(root, original, info['name_bindings'])
        (root/'names.json').write_text(json.dumps(named, indent=2, sort_keys=True)+'\n')
        report['names'] = dict(link=info, image=named_image, public_symbols=named['public_symbols'])
        print(f"Second link verified all {named['public_symbols']['rebuilt']:,} original names. "
              f"{named_image['different_bytes']:,} differing file positions.", flush=True)
    if args.cd_globals:
        report['globals'] = build_globals(args, root, original, report['modules'])
    if args.objects or args.compare_cpu_options:
        import check_bc31_objects
        report['objects'] = compile_sources(args, root, True)
        check(report['objects']['sources'] == report['modules']['sources'] and
              report['objects']['sdk_headers'] == report['modules']['sdk_headers'],
              'Sources changed between builds')
        projection = check_bc31_objects.verify(original, root/'objects')
        (root/'projection.json').write_text(json.dumps(projection, indent=2, sort_keys=True)+'\n')
        coverage = report['projected'] = projection['coverage']
        print(f"Separate objects at CD addresses: {coverage['matched_scopes']}/"
              f"{coverage['top_level_scopes']} scopes.")
        if args.compare_cpu_options:
            report['cpu_trial'] = compare_cpu_options(args, root, original, report['objects'], projection)
    (root/'build.json').write_text(json.dumps(report, indent=2, sort_keys=True)+'\n')
    return int(args.require_exact and not result['exact'])


if __name__ == '__main__':
    raise SystemExit(main())
