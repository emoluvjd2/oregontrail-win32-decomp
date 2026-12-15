#!/usr/bin/env python3
"""Generate the Win32 decomp.dev report after a successful CD-order build.

From the repository root, run
    python tools/otmatch/gen_decomp_dev_report.py --results a/release/win32/cd-pair.csv

The EXE and DLL must match the CD hashes before any function receives
credit. The matcher verifies address and symbol ownership. The public
inventory retains the historical Ghidra instruction and body-byte counts
without Ghidra names, paths, notes or binaries. These counts avoid counting
shared code twice when the matcher's function envelopes overlap.

The existing objdiff v2 convention puts instructions in the code measure
and body bytes in the data measure. Addresses are image VAs in decimal.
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


ROOT = Path(__file__).resolve().parents[2]
TOOLS = Path(__file__).resolve().parent
METRICS = TOOLS / "win32-progress.csv"
FIELDS = ("program", "original_rva", "instruction_count", "body_bytes")
METRICS_HASH = "c79fa5f8687d7a774eae95fffe898aa55424e63950861599c86921a12c29fe17"
# CD file hashes, product paths, function counts, instructions and body bytes.
IMAGES = {
    "Oregon32.exe": (
        "c81585430a7918f64e4f1af13177c4b533a42179b508c43bb2ab5bcced24c35f",
        "cd-order/OREGON.cd.exe", 788, 61746, 199963,
    ),
    "OREGON32.DLL": (
        "44982bcff6a5339e99e43ac07d4f41c144f1ab634deb8eba55f59afc0f06000d",
        "OREGON32-DLL-repro.dll", 69, 2753, 7765,
    ),
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def load(paths):
    """Join on image and RVA. The same RVA can occur in both images."""
    rows = {}
    for path in paths:
        with path.open(encoding="utf-8-sig", newline="") as f:
            for row in csv.DictReader(f):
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


def read_image(directory, program):
    digest, path, *_ = IMAGES[program]
    image = (directory / "products" / path).read_bytes()
    require(sha256(image).hexdigest() == digest, f"{program} differs from the CD")
    # Both pinned PE32 images put .text first. Use its file mapping to
    # recheck the raw bytes of each envelope independently of the masks.
    pe, = struct.unpack_from("<I", image, 0x3c)
    base, = struct.unpack_from("<I", image, pe + 52)
    optional_size, = struct.unpack_from("<H", image, pe + 20)
    section = pe + 24 + optional_size
    require(image[section:section+8] == b".text\0\0\0", f"Unexpected {program} layout")
    rva, length, start = struct.unpack_from("<III", image, section + 12)
    return base, rva, image[start:start+length]


def unit_name(row, source_root):
    obj = row["candidate_object"]
    if row["implementation_kind"] == "toolchain-lib":
        require(re.fullmatch(r"[A-Z0-9]+:[\w.-]+\.(?:obj|dll)", obj),
                "Invalid runtime object")
        return obj.removesuffix(".obj")
    # The VC4 build retains the old src_otwin_ prefix for link ordering.
    match = re.fullmatch(r"src_otwin_([a-z]+)_([a-z0-9_]+)\.obj", obj)
    require(match, "Unexpected game object")
    path = f"{match[1]}/{match[2]}"
    require((source_root / (path + ".cpp")).is_file(), f"Missing source unit {path}")
    return "src/otwin32/" + path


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


def verify(key, row, entry, image):
    program, rva = key
    base, text_rva, text = image
    start = rva - text_rva
    length = int(row["size"])
    digest = IMAGES[program][0]
    require(row["original_file_sha256"] == row["candidate_file_sha256"] == digest,
            f"Wrong product identity at {key}")
    require(int(row["candidate_rva"], 0) == rva and int(entry["original_va"], 0) == base + rva
            and int(entry["size"], 0) == length and 0 <= start < start+length <= len(text),
            f"Changed function range at {key}")
    raw = sha256(text[start:start+length]).hexdigest()
    require(row["original_raw_sha256"] == row["candidate_raw_sha256"] == raw
            and row["raw_match"].lower() == "true", f"Raw byte mismatch at {key}")
    require(row["status"] == row["actual_status"] == row["expected_status"]
            == entry["expected_status"] == "match" and row["verification_status"] == "pass"
            and row["mask_shape_valid"].lower() == "true" and int(row["compared_bytes"]) > 0
            and not any(row[k] for k in ("raw_first_diff", "first_diff", "error_message",
                                         "masked_operand_shape_error", "masked_import_identity_error")),
            f"Unverified result at {key}")
    require(all(row[k] == entry[k] for k in ("name", "candidate_symbol", "implementation_kind", "mask"))
            and row["implementation_kind"] in ("cpp", "asm", "toolchain-lib")
            and (not entry["candidate_object"] or entry["candidate_object"] == row["candidate_object"]),
            f"Result disagrees with manifest at {key}")
    symbol = row["candidate_symbol"].replace(" ", "")
    require(re.fullmatch(r"[_?][\w?@$]+(?:\+0x[0-9a-fA-F]+)?", symbol),
            f"Unexpected MAP symbol at {key}")
    return symbol, base + rva


def measures(code, data, functions, units):
    # objdiff represents uint64 sizes as strings. Failures abort generation.
    return {
        "fuzzy_match_percent": 100.0,
        "total_code": str(code), "matched_code": str(code), "matched_code_percent": 100.0,
        "complete_code": str(code), "complete_code_percent": 100.0,
        "total_data": str(data), "matched_data": str(data), "matched_data_percent": 100.0,
        "total_functions": functions, "matched_functions": functions,
        "matched_functions_percent": 100.0, "total_units": units,
    }


def build(results, manifest, inventories, source_root, with_addresses=True):
    images = {program: read_image(results.parent, program) for program in IMAGES}
    rows, entries, counts = load([results]), load([manifest]), inventory(inventories)
    require(rows.keys() == entries.keys() == counts.keys(), "Incomplete or stale function results")
    groups = defaultdict(list)
    for key, row in sorted(rows.items()):
        symbol, address = verify(key, row, entries[key], images[key[0]])
        unit = unit_name(row, source_root)
        code, data = counts[key]
        function = {
            "name": symbol,
            "size": str(code),
            "fuzzy_match_percent": 100.0,
            "metadata": {"demangled_name": display_name(symbol)},
        }
        if with_addresses:
            function["address"] = str(address)
        groups[unit].append((function, code, data))

    units = []
    for name, group in sorted(groups.items()):
        functions, code, data = zip(*group)
        require(len({f["name"] for f in functions}) == len(group), f"Duplicate symbol in {name}")
        units.append({
            "name": name,
            "measures": measures(sum(code), sum(data), len(group), 1),
            "sections": [{"name": ".text", "metadata": {}}],
            "functions": functions,
            "metadata": {"complete": True},
        })
    code, data = map(sum, zip(*counts.values()))
    return {"measures": measures(code, data, len(rows), len(units)), "units": units, "version": 2}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-o", "--output", type=Path, default=Path("build/report.json"))
    parser.add_argument("--results", type=Path, default=ROOT / "a/release/win32/cd-pair.csv")
    parser.add_argument("--manifest", type=Path, default=TOOLS / "functions.vc40-real-cpp.csv")
    parser.add_argument("--inventory", type=Path, action="append", help="Repeat for both Ghidra CSVs")
    parser.add_argument("--source-root", type=Path, default=ROOT / "src/otwin32")
    parser.add_argument("--pretty", action="store_true")
    parser.add_argument("--no-addresses", action="store_true")
    args = parser.parse_args()
    try:
        report = build(args.results, args.manifest, args.inventory or [METRICS],
                       args.source_root, with_addresses=not args.no_addresses)
    except (OSError, ValueError, KeyError, csv.Error) as exc:
        parser.error(str(exc))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8", newline="\n") as f:
        json.dump(report, f, indent=2 if args.pretty else None)
        f.write("\n")
    m = report["measures"]
    print(f"Both CD images match. Verified {m['matched_functions']} functions in {m['total_units']} units, "
          f"{m['matched_code']} instructions and {m['matched_data']} body bytes.")


if __name__ == "__main__":
    main()
