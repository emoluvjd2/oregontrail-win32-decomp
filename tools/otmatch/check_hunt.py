"""Check Hunt, Hunt Results, Image and AnimationObject against both CDs.

The Win16 debug scopes identify the source methods. The VC4 map must place
each decorated public at its CD address. Compare the complete Win95 spans,
including switch tables, exception cleanup code, both sprite routines and
alignment bytes.
"""

import argparse
from pathlib import Path
import re
import struct

from check_change_dialogs import Image, Original, check, dword, word
from check_main_layout import code_references
from verify_cd_images import IMAGES, ROOT
from win16.dump_otwin16_debug import BorlandDebug


# Win16 segment:offset, Borland public, Win95 address and decorated VC4 public.
METHODS = (
    ('34:0323', '@HUNTRESULTSDLGPROC$QUIUSUSL', 0x4023b0, '?HuntResultsDlgProc@@YGHPAXIIJ@Z'),
    ('34:06d3', '@PaintHuntResultsDlg$quin15HuntResultsInfo',
     0x4027b0, '?PaintHuntResultsDlg@@YAXPAXPBUHuntResultsInfo@@@Z'),
    ('27:0000', '@Image@$bctr$quiuiuiui', 0x410490, '??0Image@@QAE@PAXHHPBX@Z'),
    ('27:00ea', '@Image@$bdtr$qv', 0x410550, '??1Image@@QAE@XZ'),
    ('27:0159', '@Image@DrawImage$quiuiui', 0x4105a0, '?DrawImage@Image@@QAEXPAXHH@Z'),
    ('27:02cc', '@AnimationObject@$bctr$qv',    0x410660, '??0AnimationObject@@QAE@XZ'),
    ('27:03c1', '@AnimationObject@$bdtr$qv',    0x4106c0, '??1AnimationObject@@QAE@XZ'),
    ('27:0411', '@AnimationObject@DrawAnimationObject$quim5Imageupzc',
     0x4106e0, '?DrawAnimationObject@AnimationObject@@QAEXPAXPAUImage@@PBX@Z'),
    ('27:0541', '@AnimationObject@InitFrameBits$qv',
     0x4107b0, '?InitFrameBits@AnimationObject@@QAEXXZ'),
    ('27:0d92', '@AnimationObject@GetPixel$qii', 0x410cf0, '?GetPixel@AnimationObject@@QBEFFF@Z'),
    ('28:0000', '@Hunt@$bctr$qv',               0x4122b0, '??0Hunt@@QAE@XZ'),
    ('28:0535', '@Hunt@$bdtr$qv',               0x412730, '??1Hunt@@QAE@XZ'),
    ('28:0713', '@Hunt@AnimalChance$qi',        0x4128c0, '?AnimalChance@Hunt@@QAEHH@Z'),
    ('28:081d', '@Hunt@AddAnimal$qv',           0x4129d0, '?AddAnimal@Hunt@@QAEXXZ'),
    ('28:0c80', '@Hunt@InsertObject$qi',        0x412dd0, '?InsertObject@Hunt@@QAEHH@Z'),
    ('28:0df8', '@Hunt@RemoveObject$qi',        0x412ea0, '?RemoveObject@Hunt@@QAEXH@Z'),
    ('28:0e96', '@Hunt@Background$qv',          0x412ee0, '?Background@Hunt@@QAEHXZ'),
    ('28:0ff3', '@Hunt@CheckAnimalBounds$qi',   0x413030, '?CheckAnimalBounds@Hunt@@QAEHH@Z'),
    ('28:1cbc', '@Hunt@CheckWater$qi',          0x4138d0, '?CheckWater@Hunt@@QAEHH@Z'),
    ('28:229f', '@Hunt@MoveAnimal$qui',         0x413d20, '?MoveAnimal@Hunt@@QAEXPAX@Z'),
    ('28:2e37', '@Hunt@RefreshObjects$quii',    0x414340, '?RefreshObjects@Hunt@@QAEXPAXH@Z'),
    ('28:2f24', '@Hunt@EraseBullet$quii',       0x4143c0, '?EraseBullet@Hunt@@QAEXPAXH@Z'),
    ('28:3015', '@Hunt@MoveBullet$qui',         0x414450, '?MoveBullet@Hunt@@QAEXPAX@Z'),
    ('28:32b0', '@Hunt@FireGun$qv',            0x414620, '?FireGun@Hunt@@QAEXXZ'),
    ('28:370f', '@Hunt@CheckHit$qv',           0x414860, '?CheckHit@Hunt@@QAEXXZ'),
    ('28:3bd3', '@Hunt@HuntMessageLoop$qui',   0x414ba0, '?HuntMessageLoop@Hunt@@QAEHPAX@Z'),
)
PIXEL_LOOPS = (
    ('27:0661', '@AnimationObject@ClearOffscreen$qm5Imageupzc',
     0x410840, '?ClearOffscreen@AnimationObject@@QAEXPAUImage@@PAE@Z'),
    ('27:09ab', '@AnimationObject@CopyObject$qm15AnimationObjectupzcm5Image',
     0x410a30, '?CopyObject@AnimationObject@@QAEXPAU1@PAEPAUImage@@@Z'),
)
RESULTS = range(0x4023b0, 0x402d50)
SPRITE_DTOR = range(0x4106c0, 0x4106e0)
PIXEL = range(0x410cf0, 0x410da0)
HUNT = range(0x4122b0, 0x414d00)
SPANS = (RESULTS, range(0x410490, 0x410cf0), PIXEL, HUNT)


def verify_sprite_fields(header, fields):
    # VC4 has a four-byte HGLOBAL at +18. Its Win16 equivalent is a word.
    # Read the declarations up to the first method, excluding line comments.
    code = re.sub(r'//[^\n]*', '', header)
    match = re.search(r'struct AnimationObject\s*\{(.*?)\bvoid SetCurrentFrame\(', code, re.S)
    check(match, 'Missing AnimationObject data members')
    sizes = {'AnimationTime': 4, 'unsigned char*': 4, 'unsigned short': 2, 'short': 2,
             'void*': 4, 'tagBITMAPINFO*': 4}
    offsets = {}
    offset = 0
    for declaration in match[1].strip().split(';'):
        if not declaration.strip():
            continue
        kind, name = declaration.strip().rsplit(None, 1)
        check(kind in sizes and name not in offsets, f'Unexpected sprite field {declaration}')
        offsets[name] = offset
        offset += sizes[kind]
    expected = [0, 4, 8, 12, 14, 16, 18, 22, *range(26, 56, 2)]
    check(list(offsets) == fields and offset == 56 and list(offsets.values()) == expected,
          'Wrong Win95 AnimationObject names or widths')


def verify_debug(path):
    data = path.read_bytes()
    debug = BorlandDebug(data)
    check(debug.sha256 == IMAGES['win31_exe'][1], 'Wrong Win16 OREGON.EXE revision')
    hunt = debug.class_info(239)
    sprite = debug.class_info(13)
    fields = (
        'cycle_tic hoffscreen offscreen food_shot bullets_used shots hFrame frame hBullet bullet '
        'hunt_animal tumble_dir bullet_slope bullet_y_int last_add_time hgunshot hgunclick hhitsnd '
        'hsmhitsnd hsplash gunshot gunclick hitsnd smhitsnd splash start_animation animate hit '
        'hunt_done huntDC moveBtnUp moveBtnDown stopBtnUp stopBtnDown scare_timer background_frame '
        'hunt_background bullet_end_x bullet_end_y arrow gun_sight background object'
    ).split()
    check((hunt['name'], hunt['size']) == ('Hunt', 342) and
          [f['name'] for f in hunt['fields']] == fields and
          hunt['fields'][-1]['type'] == 'AnimationObject far *[20]', 'Wrong Win16 Hunt layout')
    sprite_fields = (
        'last_time_drawn tic_delta bits current_frame total_frames transparent_color hbi bi '
        'direction id status back_x back_y back_w back_h x y width height old_x old_y endy depth'
    ).split()
    check((sprite['name'], sprite['size']) == ('AnimationObject', 54) and
          [f['name'] for f in sprite['fields']] == sprite_fields, 'Wrong Win16 AnimationObject layout')
    header = ROOT / 'src/otwin32/graphics/sprite_blitter_runtime.h'
    verify_sprite_fields(header.read_text('latin1'), sprite_fields)

    entries = {f['address']: f for f in debug.functions() if f['symbol'] and f['lines']}
    sources = {'27': 'ANIMATE.CPP', '28': 'HUNTING.CPP', '34': 'OREGON.CPP'}
    for offset, name, _, _ in METHODS + PIXEL_LOOPS:
        source = sources[offset[:2]]
        entry = entries.get(offset)
        check(entry and entry['symbol']['name'] == name and entry['lines'][0]['source'] == source,
              f'Wrong {source} public at {offset}')

    # Borland's same-segment call pushes CS before calling a far procedure.
    base, _ = debug.segments[34]
    site = base + 0x05b1
    callback = entries['34:0323']
    check(callback['offset'] <= 0x05b1 and 0x05b5 <= callback['offset'] + callback['size'] and
          data[site:site+2] == b'\x0e\xe8' and
          0x05b5 + struct.unpack_from('<h', data, site+2)[0] == 0x06d3,
          'Missing Win16 call to PaintHuntResultsDlg')
    paint = entries['34:06d3']
    names = {s['name'] for scope in paint['scopes'] for s in scope['symbols']}
    check(names == set('hr hDlg theString tm ps dlgRect hDC numStr text textHeight'.split()),
          'Unexpected PaintHuntResultsDlg locals')

    # Hunt calls into ANIMATE across NE segments. The loader fixes up the
    # far pointers, so inspect their targets in the relocation table.
    start, size = debug.segments[28]
    end = start + size
    count = word(data, end)
    fixups = set(struct.iter_unpack('<BBHHH', data[end+2:end+2+8*count]))
    destructor = entries['28:0535']
    check(destructor['offset'] <= 0x0573 and 0x0578 <= destructor['offset'] + destructor['size'] and
          data[start+0x0573] == 0x9a and (3, 0, 0x0574, 27, 0x03c1) in fixups,
          'Missing Win16 call to the AnimationObject destructor')
    caller = entries['28:370f']
    check(caller['offset'] <= 0x38b1 and 0x38b6 <= caller['offset'] + caller['size'] and
          data[start+0x38b1] == 0x9a and (3, 0, 0x38b2, 27, 0x0d92) in fixups,
          'Missing Win16 CheckHit call to AnimationObject::GetPixel')


def verify_layout(image):
    # InitHuntDlg allocates Hunt. Its constructor fills the last 20 pointer
    # slots, and InsertObject recycles the pointer in the last one.
    size = dword(image.read(0x415435, 5), 1)
    first = dword(image.read(0x412688, 6), 2)
    last = dword(image.read(0x412e68, 6), 2)
    count = image.read(0x4126b9, 3)[2]
    check(size == 0x1cc and first == 0x17c and count == 20 and
          first + 4*count == last + 4 == size, 'Wrong VC4 Hunt object array')
    check(image.read(0x41268e, 2) == b'\x6a\x38', 'Wrong VC4 AnimationObject allocation')

    # CheckHit passes two coordinates. GetPixel reads bits, width, height,
    # total_frames and current_frame through ECX, then pops both arguments.
    check(image.read(0x410cf0, 4) == b'\x83\x79\x08\x00' and
          image.read(0x410d05, 4) == b'\x66\x8b\x51\x2c' and
          image.read(0x410d27, 4) == b'\x66\x8b\x41\x2e' and
          image.read(0x410d34, 4) == b'\x66\x8b\x41\x0e' and
          image.read(0x410d61, 4) == b'\x66\x8b\x41\x0c' and
          image.read(0x410d84, 3) == b'\xc2\x08\x00', 'Wrong VC4 GetPixel field access or ABI')
    for site, target in ((0x4149a4, PIXEL.start), (0x412773, SPRITE_DTOR.start), (0x402491, 0x4027b0)):
        call = image.read(site, 5)
        check(call[0] == 0xe8 and site + 5 + struct.unpack_from('<i', call, 1)[0] == target,
              f'Wrong VC4 call at {site:#x}, expected {target:#x}')


def sprite_calls(image):
    # Direct E8 rel32 references to these three routines in the original code span.
    start = 0x401000
    code = image.read(start, 220508)
    sites = {0x4106e0: [], 0x410840: [], 0x410a30: []}
    for call in re.finditer(b'\xe8', code[:-4]):
        pos = call.start()
        target = start + pos + 5 + struct.unpack_from('<i', code, pos + 1)[0]
        if target in sites:
            sites[target].append(start + pos)
    check(all(len(s) == 10 for s in sites.values()), 'Missing or extra sprite calls')
    return sites


def verify_link(original, candidate, table):
    for _, _, address, symbol in METHODS + PIXEL_LOOPS:
        pattern = (r'^\s+0001:([\da-fA-F]{8})\s+' + re.escape(symbol)
                   + r'\s+([\da-fA-F]{8})\s+f\s+\S+\.obj\b')
        locations = [(int(off, 16), int(va, 16)) for off, va in re.findall(pattern, table, re.M)]
        check(locations == [(address - 0x401000, address)],
              f'Expected one {symbol} at {address:#x}, found {locations}')

    verify_layout(original)
    verify_layout(candidate)
    check(sprite_calls(original) == sprite_calls(candidate), 'Changed sprite call sites')
    for span in SPANS:
        expected = original.read(span.start, len(span))
        actual = candidate.read(span.start, len(span))
        if expected != actual:
            offset = next(i for i, (a, b) in enumerate(zip(expected, actual)) if a != b)
            raise ValueError(f'First changed byte at {span.start+offset:#x}. '
                             f'Expected {expected[offset]:02x}, found {actual[offset]:02x}')

    # HuntResultsDlgProc has one exception handler and one callback pointer.
    results = {0x4023bc: 0x402727, 0x404178: 0x4023b0}
    check(code_references(original, RESULTS) == code_references(candidate, RESULTS) == results,
          'Changed Hunt Results handler or callback relocation')

    # Two exception handlers and the Background and MoveBullet switch tables.
    references = code_references(original, HUNT)
    check(len(references) == 13 and code_references(candidate, HUNT) == references,
          'Changed Hunt handler or switch table relocations')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='Product cd-order directory')
    parser.add_argument('--cd', type=Path, default=ROOT / 'Sample/Oregon Trail CD')
    args = parser.parse_args()
    verify_debug(args.cd / IMAGES['win31_exe'][0])
    reference = args.cd / IMAGES['win95_exe'][0]
    exe = args.directory / 'OREGON.cd.exe'
    check(not exe.samefile(reference), 'Use a separately linked executable')
    table = (args.directory / 'OREGON.map').read_text('latin1')
    verify_link(Original(reference), Image(exe), table)
    print(f'{len(METHODS + PIXEL_LOOPS)} Win16 and VC4 functions verified. '
          f'All {sum(map(len, SPANS))} linked bytes and 15 code relocations match.')
    print('23 sprite fields and 30 call sites verified, including all three pixel loops.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, struct.error) as error:
        raise SystemExit(str(error)) from error
