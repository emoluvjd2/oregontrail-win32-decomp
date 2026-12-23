#!/usr/bin/env python3
"""Measure both untouched Win95 builds against the original CD files.

The objdiff v2 code and data measures count instructions and body bytes
respectively. A function earns both only when its entire manifest range
matches at its original address. The separate image totals count every
byte in the files, including headers, timestamps, padding and resources.
"""
import argparse
from collections import defaultdict
import csv
from hashlib import sha256
import io
import json
from pathlib import Path
import re
import struct
from typing import NamedTuple

if __package__:
    from .verify_cd_images import IMAGES as CD_IMAGES, compare_bytes, read_pair
else:
    from verify_cd_images import IMAGES as CD_IMAGES, compare_bytes, read_pair


ROOT = Path(__file__).resolve().parents[2]
TOOLS = Path(__file__).resolve().parent
METRICS = TOOLS / "win32-progress.csv"
FIELDS = ("program", "original_rva", "instruction_count", "body_bytes")
METRICS_HASH = "c79fa5f8687d7a774eae95fffe898aa55424e63950861599c86921a12c29fe17"
# Lock the range sizes as well as the historical instruction inventory.
RANGES_HASH = "e3058e2103dba4fd488bb9d694faf5fcdddadc944b8e6818c82d9fa996bd2cc0"
# CD identity, period map, function count, instructions and body bytes.
IMAGES = {
    "Oregon32.exe": ("win95_exe", "OREGON.map", 788, 61746, 199963),
    "OREGON32.DLL": ("win95_dll", "OREGON32-DLL.map", 69, 2753, 7765),
}


class Function(NamedTuple):
    record: dict
    instructions: int
    body_bytes: int
    exact: bool


def require(ok, message):
    if not ok:
        raise ValueError(message)


def load(paths):
    """Join on image and RVA. The same RVA can occur in both images."""
    rows = {}
    for path in paths:
        with path.open(encoding="utf-8-sig", newline="") as f:
            reader = csv.DictReader(f, strict=True)
            require(reader.fieldnames and len(set(reader.fieldnames)) == len(reader.fieldnames),
                    f"Missing or duplicate CSV columns in {path.name}")
            for row in reader:
                require(None not in row and None not in row.values(), f"Malformed row in {path.name}")
                key = row["program"], int(row["original_rva"], 0)
                require(key[0] in IMAGES and key not in rows, f"Unexpected or duplicate entry {key}")
                rows[key] = row
    return rows


def inventory(paths):
    """Accept the public counts or both original function_metrics CSVs."""
    counts = {}
    text = io.StringIO()
    writer = csv.writer(text, lineterminator="\n")
    writer.writerow(FIELDS)
    for key, row in sorted(load(paths).items()):
        program, rva = key
        counts[key] = int(row["instruction_count"]), int(row["body_bytes"])
        writer.writerow((program, f"0x{rva:08x}", *counts[key]))
    require(sha256(text.getvalue().encode("ascii")).hexdigest() == METRICS_HASH,
            "Changed function boundaries or instruction inventory")
    for program, (_, _, functions, code, data) in IMAGES.items():
        entries = [v for (image, _), v in counts.items() if image == program]
        require((len(entries), *map(sum, zip(*entries))) == (functions, code, data),
                f"Changed totals for {program}")
    return counts


def text_section(image, program):
    """Locate the file-backed .text bytes of a VC4 i386 image."""
    error = f"Invalid or truncated PE image for {program}"
    require(len(image) >= 64 and image[:2] == b"MZ", error)
    pe, = struct.unpack_from("<I", image, 0x3c)
    require(64 <= pe <= len(image) - 120, error)
    magic, cpu, sections = struct.unpack_from("<4sHH", image, pe)
    optional_size, flags, kind = struct.unpack_from("<HHH", image, pe + 20)
    require(magic == b"PE\0\0" and cpu == 0x14c and kind == 0x10b
            and bool(flags & 0x2000) == program.endswith(".DLL")
            and optional_size >= 96 and sections > 0, error)
    base, = struct.unpack_from("<I", image, pe + 52)
    first = pe + 24 + optional_size
    end = first + 40 * sections
    require(end <= len(image) and image[first:first+8] == b".text\0\0\0", error)
    for header in range(first, end, 40):
        length, start = struct.unpack_from("<II", image, header + 16)
        require(not length or end <= start < start + length <= len(image), error)
    rva, length, start = struct.unpack_from("<III", image, first + 12)
    require(length > 0, error)
    return base, rva, image[start:start+length]


def compare_timestamps(reference, rebuilt):
    """Inspect all date fields at their original offsets, including nested resources.

    Walk only the hash-verified CD image. These diagnostics have no bearing
    on the complete-file comparison or the matching of function ranges.
    """
    pe, = struct.unpack_from("<I", reference, 0x3c)
    count, = struct.unpack_from("<H", reference, pe + 6)
    size, = struct.unpack_from("<H", reference, pe + 20)
    first = pe + 24 + size

    def offset(rva):
        for header in range(first, first + count * 40, 40):
            base, length, start = struct.unpack_from("<III", reference, header + 12)
            if base <= rva < base + length:
                return start + rva - base
        raise ValueError("Date outside the CD sections")

    exports, = struct.unpack_from("<I", reference, pe + 120)
    resources, = struct.unpack_from("<I", reference, pe + 136)
    base = offset(resources)
    fields = {"link": [pe + 8], "resources": []}
    if exports:
        fields["exports"] = [offset(exports) + 4]

    def visit(directory, level=0):
        require(level <= 2, "Unexpected nesting in CD resource directories")
        fields["resources"].append(directory + 4)
        named, numbered = struct.unpack_from("<HH", reference, directory + 12)
        for index in range(named + numbered):
            child, = struct.unpack_from("<I", reference, directory + 20 + index * 8)
            if child & 0x80000000:
                visit(base + (child & 0x7fffffff), level + 1)

    visit(base)
    return {kind: dict(total=len(offsets),
                       matched=sum(reference[p:p+4] == rebuilt[p:p+4] for p in offsets))
            for kind, offsets in fields.items()}


def read_map(path, image):
    """Collect public and private code symbols, retaining duplicate static names."""
    pe, = struct.unpack_from("<I", image, 0x3c)
    timestamp, = struct.unpack_from("<I", image, pe + 8)
    base, = struct.unpack_from("<I", image, pe + 52)
    text = path.read_text(encoding="latin-1")
    stamp = re.search(r"Timestamp is ([0-9a-fA-F]+)\b", text)
    address = re.search(r"Preferred load address is ([0-9a-fA-F]+)\b", text)
    require(stamp and address and int(stamp[1], 16) == timestamp and int(address[1], 16) == base,
            f"Missing or stale link information in {path.name}")
    symbols = defaultdict(list)
    for line in text.splitlines():
        match = re.fullmatch(r"\s*0001:[\da-fA-F]{8}\s+(\S+)\s+([\da-fA-F]{8})"
                             r"\s+(?:f\s+)?(\S+)\s*", line)
        if match:
            symbols[match[1]].append((int(match[2], 16), match[3]))
    return symbols


def source_units(source_root):
    # VC4 names each object after the source basename. Only repository-relative
    # names go into the public report, even when the checkout is elsewhere.
    units = {}
    for path in source_root.glob("*/*.cpp"):
        obj = path.stem + ".obj"
        require(obj not in units, f"Ambiguous object name {obj}")
        units[obj] = path.relative_to(source_root).with_suffix("").as_posix()
    return units


def unit_name(row, obj, sources):
    expected = row["candidate_object"]
    if row["implementation_kind"] == "toolchain-lib":
        require(re.fullmatch(r"[a-zA-Z0-9]+:[\w.-]+\.(?:obj|dll)", obj),
                f"Invalid runtime object {obj}")
        library, member = obj.split(":")
        canonical = library.upper() + ":" + member
        unit = canonical.removesuffix(".obj")
    else:
        require(row["implementation_kind"] in ("cpp", "asm") and obj in sources,
                f"Missing source unit for {obj}")
        path = sources[obj]
        canonical = "src_otwin_" + path.replace("/", "_") + ".obj"
        unit = "src/otwin32/" + path
    require(not expected or expected == canonical,
            f"Wrong owner for {row['candidate_symbol']}: expected {expected}, found {canonical}")
    return unit


def display_name(symbol):
    """Show qualified names and keep offsets for separately inventoried helpers."""
    base, plus, offset = symbol.partition("+")
    if base.startswith(("??0", "??1")):
        cls = base[3:].split("@", 1)[0]
        name = cls + "::" + ("~" if base[2] == "1" else "") + cls
    elif base.startswith("??"):
        code = base.split("@", 1)[0]
        name = {"??2": "operator new", "??3": "operator delete",
                "??_L": "vector constructor iterator",
                "??_M": "vector destructor iterator"}.get(code, base)
    elif base.startswith("?"):
        name = "::".join(reversed(base[1:].split("@@", 1)[0].split("@")))
    else:
        name = base[1:].split("@", 1)[0]
    return name + plus + offset


def measure_range(key, row, original, rebuilt, symbols, sources):
    _, rva = key
    base, text_rva, reference = original
    address = base + rva
    start = rva - text_rva
    end = start + int(row["size"], 0)
    require(int(row["original_va"], 0) == address and 0 <= start < end <= len(reference),
            f"Invalid original range at {key}")
    symbol = row["candidate_symbol"].replace(" ", "")
    require(re.fullmatch(r"[_?][\w?@$]+(?:\+0x[0-9a-fA-F]+)?", symbol),
            f"Unexpected MAP symbol at {key}")
    name, _, delta = symbol.partition("+")
    # Offsets name small helpers inside larger procedures. The map identifies
    # ownership only. It never determines which bytes we compare.
    entries = symbols.get(name, [])
    located = [(va, obj) for va, obj in entries if va + int(delta or "0", 0) == address]
    owners = located or entries
    require(len(owners) == 1, f"Missing or ambiguous MAP symbol {symbol} at {key}")
    unit = unit_name(row, owners[0][1], sources)
    exact = (bool(located) and rebuilt[:2] == original[:2]
             and reference[start:end] == rebuilt[2][start:end])
    return unit, symbol, address, exact


def measures(group, units, complete_code):
    # objdiff represents uint64 sizes as strings. Partial functions earn no credit.
    functions = len(group)
    code = sum(f.instructions for f in group)
    data = sum(f.body_bytes for f in group)
    matched = [f for f in group if f.exact]
    matched_code = sum(f.instructions for f in matched)
    matched_data = sum(f.body_bytes for f in matched)
    return {
        "fuzzy_match_percent": 100 * matched_code / code,
        "total_code": str(code), "matched_code": str(matched_code),
        "matched_code_percent": 100 * matched_code / code,
        "complete_code": str(complete_code), "complete_code_percent": 100 * complete_code / code,
        "total_data": str(data), "matched_data": str(matched_data),
        "matched_data_percent": 100 * matched_data / data,
        "total_functions": functions, "matched_functions": len(matched),
        "matched_functions_percent": 100 * len(matched) / functions, "total_units": units,
    }


def build(media, win32, manifest, inventories, source_root, with_addresses=True):
    entries, counts = load([manifest]), inventory(inventories)
    require(entries.keys() == counts.keys(), "Incomplete or stale function manifest")
    ranges = "".join(f"{program} {rva:08x} {int(row['size'], 0)}\n"
                     for (program, rva), row in sorted(entries.items()))
    require(sha256(ranges.encode("ascii")).hexdigest() == RANGES_HASH,
            "Changed function ranges")
    sources = source_units(source_root)
    groups = defaultdict(list)
    images = {}
    for program, (label, map_name, total, _, _) in IMAGES.items():
        path, digest = CD_IMAGES[label]
        reference, data = read_pair(media / Path(path).name, digest, win32 / program.upper())
        image = compare_bytes(reference, data)
        original, rebuilt = text_section(reference, program), text_section(data, program)
        symbols = read_map(win32 / map_name, data)
        matched = 0
        for key, row in sorted(entries.items()):
            if key[0] != program:
                continue
            unit, symbol, address, exact = measure_range(key, row, original, rebuilt, symbols, sources)
            code, body = counts[key]
            function = {
                "name": symbol,
                "size": str(code),
                "fuzzy_match_percent": 100.0 if exact else 0.0,
                "metadata": {"demangled_name": display_name(symbol)},
            }
            if with_addresses:
                function["address"] = str(address)
            groups[unit].append(Function(function, code, body, exact))
            matched += exact
        images[program] = dict(image, total_functions=total, matched_functions=matched,
                               timestamps=compare_timestamps(reference, data))

    units = []
    complete_code = 0
    for name, group in sorted(groups.items()):
        functions = [f.record for f in group]
        require(len({f["name"] for f in functions}) == len(group), f"Duplicate symbol in {name}")
        complete = all(f.exact for f in group)
        code = sum(f.instructions for f in group) if complete else 0
        complete_code += code
        units.append({
            "name": name, "measures": measures(group, 1, code),
            "sections": [{"name": ".text", "metadata": {}}],
            "functions": functions, "metadata": {"complete": complete},
        })
    all_functions = [row for group in groups.values() for row in group]
    return {"measures": measures(all_functions, len(units), complete_code),
            "units": units, "version": 2, "images": images}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-o", "--output", type=Path, default=Path("build/report.json"))
    inputs = parser.add_mutually_exclusive_group()
    inputs.add_argument("--cd", type=Path, default=ROOT / "Sample/Oregon Trail CD",
                        help="CD root containing OTWIN32")
    inputs.add_argument("--media", type=Path, help="Directory containing both Win95 originals")
    parser.add_argument("--win32", type=Path, default=ROOT / "a/period/win32")
    parser.add_argument("--manifest", type=Path, default=TOOLS / "functions.vc40-real-cpp.csv")
    parser.add_argument("--inventory", type=Path, action="append", help="Repeat for both Ghidra CSVs")
    parser.add_argument("--source-root", type=Path, default=ROOT / "src/otwin32")
    parser.add_argument("--pretty", action="store_true")
    parser.add_argument("--no-addresses", action="store_true")
    args = parser.parse_args()
    media = args.media or args.cd / "OTWIN32"
    inventories = args.inventory or [METRICS]
    try:
        report = build(media, args.win32, args.manifest, inventories,
                       args.source_root, with_addresses=not args.no_addresses)
        # Check file identity as well as names, including symlinks and hardlinks.
        if args.output.exists():
            inputs = [args.manifest, *inventories]
            for program, (label, map_name, *_) in IMAGES.items():
                inputs.extend((media / Path(CD_IMAGES[label][0]).name, args.win32 / program.upper(),
                               args.win32 / map_name))
            require(not any(args.output.samefile(path) for path in inputs),
                    "The report cannot overwrite a measurement input")
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with args.output.open("w", encoding="utf-8", newline="\n") as f:
            json.dump(report, f, indent=2 if args.pretty else None)
            f.write("\n")
    except (OSError, ValueError, KeyError, csv.Error, struct.error) as exc:
        parser.error(str(exc))
    m = report["measures"]
    for program, image in report["images"].items():
        print(f"{program}: {image['matched_functions']}/{image['total_functions']} exact ranges, "
              f"whole file {image['status']}, {image['different_bytes']} different bytes")
        print("  Matching dates at CD offsets " + ", ".join(
            f"{kind} {row['matched']}/{row['total']}" for kind, row in image["timestamps"].items()))
    print(f"{m['matched_code']}/{m['total_code']} instructions in exact ranges")


if __name__ == "__main__":
    main()
