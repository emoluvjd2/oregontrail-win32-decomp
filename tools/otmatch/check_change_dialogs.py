"""Verify the Win32 change dialogs outside the fixed 857-entry manifest.

Use the direct VC4 build's objects, before link-time address assignment.
Every COFF fixup must identify an original target. Compare the other bytes
directly, including each owner's cleanup thunks and C++ exception table.
"""

import argparse
from collections import Counter
import csv
from hashlib import sha256
import json
from pathlib import Path
import re
from struct import unpack_from


ROOT = Path(__file__).resolve().parents[2]
SHA256 = "c81585430a7918f64e4f1af13177c4b533a42179b508c43bb2ab5bcced24c35f"
GLOBALS = {
    "__except_list": 0,  # fs:[0] is the thread's exception registration chain.
    "?hInstance@Main@@2PAXA": 0x4390a8,
    "?hPal@Main@@2PAXA": 0x4390bc,
    "?hBackBrush@Main@@2PAXA": 0x4390c0,
    "?hFont@Main@@2PAXA": 0x4390d4,
    "?hSmallFont@Main@@2PAXA": 0x4390d8,
    "?working@Main@@2HA": 0x439100,
}
DIALOGS = [
    # Name, callback, EH table, placement name, action, pointer operand
    ("Rations", 0x41fd20, 0x438218, 0x439fe4, 0x42b610, 0x2f),
    ("Pace", 0x4206a0, 0x4382c0, 0x439ff4, 0x42b3d0, 0x34),
]


def check(condition, description):
    if not condition:
        raise ValueError(description)


def word(data, pos):
    return unpack_from("<H", data, pos)[0]


def dword(data, pos):
    return unpack_from("<I", data, pos)[0]


class Image:
    def __init__(self, path):
        data = self.data = path.read_bytes()
        pe = dword(data, 60)
        optional = self.optional = pe + 24
        check(data[:2] == b'MZ' and data[pe:pe+4] == b'PE\0\0' and
              word(data, pe + 4) == 0x14c and word(data, optional) == 0x10b,
              "Expected an x86 PE32 image")
        base = self.base = dword(data, optional + 28)
        first = optional + word(data, pe + 20)
        self.sections = []
        for index in range(word(data, pe + 6)):
            rva, length, raw = unpack_from("<III", data, first + 40 * index + 12)
            check(raw + length <= len(data), "Truncated PE section")
            self.sections.append((base + rva, length, raw))

    def file_offset(self, address, size):
        for start, length, raw in self.sections:
            if start <= address and address + size <= start + length:
                return address - start + raw
        raise ValueError(f"Unmapped address {address:#x}")

    def read(self, address, size):
        offset = self.file_offset(address, size)
        return self.data[offset:offset + size]


class Original(Image):
    def __init__(self, path):
        super().__init__(path)
        data, base, optional = self.data, self.base, self.optional
        check(sha256(data).hexdigest() == SHA256, "Wrong Oregon32.exe revision")
        self.imports = {}
        descriptor = base + dword(data, optional + 104)
        while True:
            names, _, _, _, slots = unpack_from("<5I", self.read(descriptor, 20))
            if not slots:
                break
            names = names or slots
            while True:
                entry = dword(self.read(base + names, 4), 0)
                if not entry:
                    break
                if entry < 0x80000000:
                    pos = self.file_offset(base + entry + 2, 1)
                    name = data[pos:data.index(b"\0", pos)].decode("ascii")
                    self.imports[name] = base + slots
                names += 4
                slots += 4
            descriptor += 20


class Object:
    def __init__(self, path):
        data = path.read_bytes()
        check(word(data, 0) == 0x14c and not word(data, 16), f"Expected x86 COFF in {path}")
        pos, count = unpack_from("<II", data, 8)
        strings = pos + 18 * count
        index = 0
        self.symbols = {}
        while index < count:
            slot = pos + 18 * index
            if dword(data, slot):
                name = data[slot:slot + 8].split(b"\0")[0]
            else:
                begin = strings + dword(data, slot + 4)
                name = data[begin:data.index(b"\0", begin)]
            self.symbols[index] = (name.decode("ascii"), dword(data, slot + 8), word(data, slot + 12))
            index += 1 + data[slot + 17]
        self.sections = {}
        for idx in range(word(data, 2)):
            slot = 20 + 40 * idx
            size, start, rel = unpack_from("<III", data, slot + 16)
            entries = [unpack_from("<IIH", data, rel + j * 10) for j in range(word(data, slot + 32))]
            self.sections[idx + 1] = (data[start:start + size], entries)

    def find(self, name):
        entries = [(offset, section) for sym, offset, section in self.symbols.values()
                   if sym == name and section]
        check(len(entries) == 1, f"Missing or ambiguous definition of {name}")
        return entries[0]


def inspect(original, objects, functions, spec):
    name, code, eh, placement, action, operand = spec
    obj = Object(objects / f"construct_change_{name.lower()}_dialog_state.obj")
    callback = f"?Change{name}DlgProc@@YGHPAXIIJ@Z"
    start, body = obj.find(callback)
    check(start == 0, "Expected one callback per translation unit")
    table, = [section for section, (raw, entries) in obj.sections.items()
              if len(raw) == 168 and len(entries) == 18]
    sections = {body: code, table: eh}
    placement_text = (name + " Dialog\0").encode("ascii")
    for section, (raw, entries) in obj.sections.items():
        if raw == placement_text:
            check(not entries and original.read(placement, len(raw)) == raw, "Wrong dialog text")
            sections[section] = placement
    check(len(sections) == 3, "Missing dialog placement string")

    # VC4 pools these literals across the route, rations, pace and event dialogs.
    route = Object(objects / "trail_divide_dialog_runtime.obj")
    shared = {}
    # VC4 stores the two NUL-terminated strings at these addresses.
    for address, length in ((0x439ea0, 29), (0x439ec0, 14)):
        text = original.read(address, length)
        names = [sym for sym, offset, section in route.symbols.values()
                 if sym.startswith("??_C@") and not offset and route.sections.get(section) == (text, [])]
        check(len(names) == 1 and text.endswith(b"\0"),
              f"Incorrect route dialog text at {address:#x}")
        symbol = names[0]
        offset, section = obj.find(symbol)
        check(not offset and obj.sections[section] == (text, []), f"Incorrect shared text for {symbol}")
        shared[symbol] = address
        sections[section] = address

    def verify(section, size, expected_relocations):
        address = sections[section]
        raw, entries = obj.sections[section]
        check(len(raw) == size and len(entries) == expected_relocations,
              f"{name} section size/relocations changed at {address:#x}")
        target = original.read(address, size)
        counts = Counter()
        operands = set()
        literals = Counter()
        for offset, index, kind in entries:
            span = set(range(offset, offset + 4))
            check(offset + 4 <= size and operands.isdisjoint(span), "Bad COFF relocation extent")
            operands.update(span)
            symbol, value, owner = obj.symbols[index]
            if symbol in shared:
                destination = shared[symbol]
                check(not value and sections.get(owner) == destination, f"Wrong {symbol} definition")
                literals[symbol] += 1
                counts["shared_text"] += 1
            elif owner:
                destination = sections[owner] + value
                counts["local"] += 1
            elif symbol.startswith("__imp__"):
                api = re.fullmatch(r"__imp__(\w+)@\d+", symbol).group(1)
                destination = original.imports[api]
                counts["import"] += 1
            elif symbol in GLOBALS:
                destination = GLOBALS[symbol]
                counts["global"] += 1
            else:
                destination = functions[symbol]
                counts["direct"] += 1
            check(kind in (6, 20), f"Unknown relocation kind {kind}")
            if kind == 20:
                destination -= address + offset + 4
            expected = (destination + dword(raw, offset)) & 0xffffffff
            check(expected == dword(target, offset), f"Wrong {symbol} target at {address + offset:#x}")
        if section == body:
            check(literals == Counter(shared.keys()), f"Missing {name} allocation error text")
        errors = [hex(i) for i in range(size) if i not in operands and raw[i] != target[i]]
        return dict(bytes=size, relocations=dict(counts), differences=errors)

    owner = functions["actions"][action]
    expected = f"change_{name.lower()}.obj"
    check(owner["candidate_object"] == "src_otwin_trail_" + expected, "Wrong dialog owner")
    caller = Object(objects / expected)
    offset, section = caller.find(owner["candidate_symbol"])
    raw, entries = caller.sections[section]
    refs = [(caller.symbols[idx], kind) for pos, idx, kind in entries if pos == offset + operand]
    check(refs == [((callback, 0, 0), 6)] and dword(raw, offset + operand) == 0
          and dword(original.read(action + operand, 4), 0) == code, "Wrong callback pointer")
    return dict(name=callback, address=hex(code), action=hex(action),
                body=verify(body, 0x97c, 131), exceptions=verify(table, 168, 18))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("objects", type=Path, help="VC4 period output directory")
    parser.add_argument("--linked", type=Path, help="Also compare raw callback and EH bytes in the CD-order EXE")
    parser.add_argument("--original", type=Path, default=ROOT / "Sample/Oregon Trail CD/OTWIN32/Oregon32.exe")
    parser.add_argument("--manifest", type=Path, default=ROOT / "tools/otmatch/functions.vc40-real-cpp.csv")
    args = parser.parse_args()
    with args.manifest.open(encoding="utf-8-sig", newline="") as file:
        rows = [row for row in csv.DictReader(file) if row["program"].lower() == "oregon32.exe"]
    functions = {row["candidate_symbol"]: int(row["original_va"], 0) for row in rows}
    functions["actions"] = {int(row["original_va"], 0): row for row in rows}
    original = Original(args.original)
    report = [inspect(original, args.objects, functions, spec) for spec in DIALOGS]
    if args.linked:
        check(not args.linked.samefile(args.original), "Use a separately linked executable")
        candidate = Image(args.linked)
        for item, (name, code, table, _, action, operand) in zip(report, DIALOGS):
            for start, size in ((action + operand, 4), (code, 0x97c), (table, 168)):
                check(candidate.read(start, size) == original.read(start, size),
                      f"{name} differs in the linked range starting at {start:#x}")
            item["linked_exact"] = True
    print(json.dumps(report, indent=2))
    return int(any(item[key]["differences"] for item in report for key in ("body", "exceptions")))


if __name__ == "__main__":
    raise SystemExit(main())
