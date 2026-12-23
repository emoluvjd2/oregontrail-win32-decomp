"""Check complete CD files without masks, relocation changes or padding allowances.

Omitted rebuilds are reported as missing. Success requires all four images.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
IMAGES = {
    'win31_exe': ('OTWIN/OREGON.EXE', '23adb17ea40a7590593b188d789ddc54d4af9dead4546b310b92bf9edc81a724'),
    'win31_dll': ('OTWIN/OREGONSP.DLL', '54de3d5145545683510b84cc42396ec7ac675724536cbfc601458c58bfa6143b'),
    'win95_exe': ('OTWIN32/Oregon32.exe', 'c81585430a7918f64e4f1af13177c4b533a42179b508c43bb2ab5bcced24c35f'),
    'win95_dll': ('OTWIN32/OREGON32.DLL', '44982bcff6a5339e99e43ac07d4f41c144f1ab634deb8eba55f59afc0f06000d'),
}


def read_pair(original, expected_hash, candidate):
    """Read both inputs once so file and function checks use identical bytes."""
    reference = original.read_bytes()
    if sha256(reference).hexdigest() != expected_hash:
        raise ValueError(f'Unexpected CD source hash for {original}')
    if candidate is None:
        return reference, None
    if candidate.samefile(original):
        raise ValueError(f'Expected a separate rebuild for {original}')
    return reference, candidate.read_bytes()


def compare_bytes(reference, data):
    """Return path-free measurements, including headers and trailing bytes."""
    result = dict(original_bytes=len(reference),
                  original_sha256=sha256(reference).hexdigest(), exact=False)
    if data is None:
        return dict(result, status='missing')
    size = min(len(reference), len(data))
    equal = data == reference
    # Keep the count of unequal positions separate from a length mismatch.
    first = None
    changed = 0
    if not equal:
        for start in range(0, size, 65536):
            end = min(size, start + 65536)
            a, b = reference[start:end], data[start:end]
            if a != b:
                if first is None:
                    first = start + next(i for i, (x, y) in enumerate(zip(a, b)) if x != y)
                changed += sum(x != y for x, y in zip(a, b))
        if first is None:
            first = size
    result.update(status='exact' if equal else 'different', exact=equal,
                  candidate_bytes=len(data),
                  candidate_sha256=sha256(data).hexdigest(), first_difference=first,
                  different_in_common_extent=changed, length_delta=len(data)-len(reference),
                  different_bytes=changed + abs(len(data)-len(reference)))
    return result


def compare(original, expected_hash, candidate):
    result = compare_bytes(*read_pair(original, expected_hash, candidate))
    result['original'] = original.name
    if candidate is not None:
        result['candidate'] = candidate.name
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cd', type=Path, default=ROOT/'Sample/Oregon Trail CD')
    for label, (name, _) in IMAGES.items():
        parser.add_argument('--' + label.replace('_', '-'), type=Path, help=f'Rebuilt {name}')
    args = parser.parse_args()
    results = {key: compare(args.cd/name, digest, getattr(args, key))
               for key, (name, digest) in IMAGES.items()}
    passed = all(row['exact'] for row in results.values())
    print(json.dumps(dict(exact=passed, images=results), indent=2))
    return 0 if passed else 1


if __name__ == '__main__':
    raise SystemExit(main())
