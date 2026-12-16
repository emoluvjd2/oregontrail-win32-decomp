"""Compare MPW C alternatives to the twelve assembled Mac game procedures.

Use the verified application only for comparison, outside the compiler.
No trial object is linked or counted as part of a release.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import tempfile

import check_mac_animator_c as animator
import check_mac_callbacks as callbacks
import check_mac_main_c as main_c
from check_mac_mpw import read_object
from check_mac_scopes import CD_SHA256, ROOT, mac_resources, require
import mac_callback_entries
from mac_mpw_guest import COMPARISON_OPTIONS, compile_unit
import mac_routines


SCOPES = mac_callback_entries.SCOPES + mac_routines.SCOPES
UNITS = {
    'callbacks': (callbacks.MODEL_SOURCE, callbacks.MODEL_OBJECT),
    'main_helpers': (main_c.SOURCE, main_c.OBJECT),
    'animator_transfers': (animator.SOURCE, animator.OBJECT),
}

# Expected whole object lengths in UNITS order, including local helpers,
# relocation records and the symbol dictionary.
SIZES = {
    'default': (390, 1206, 2410), 'off': (390, 1256, 2432),
    'full': (390, 1118, 2372), 'nopeep': (390, 1254, 2432),
    'nocse': (390, 1204, 2410), 'near': (390, 1206, 2410),
    'bigseg': (414, 1188, 2398), 'b': (390, 1206, 2410),
}


def procedures(build):
    """Take each complete range from a finished build checked against the CD."""
    fork = (build/'Oregon Trail CD.rsrc').read_bytes()
    require(sha256(fork).hexdigest() == CD_SHA256, 'Expected the exact CD application')
    resources = mac_resources(fork)
    report = json.loads((build/'code/link.json').read_text(encoding='utf-8'))
    require(report['verified'] and not report['missing_bodies'], 'Incomplete Mac link')
    entries = {(s['number'], f['start']): f for s in report['segments'] for f in s['functions']}
    result = {}
    for name, number, start in SCOPES:
        entry = entries[number, start]
        body = resources['CODE', number][1][start:entry['end']]
        require(entry['name'] == name and entry['verified'] and len(body) == entry['size']
                and sha256(body).hexdigest() == entry['sha256'], f'Wrong range for {name}')
        result[name] = body
    require(len(result) == 12 and sum(map(len, result.values())) == 7418,
            'Incomplete assembly comparison')
    return result


def compare(module, reference):
    code = bytes(module['content'])
    # A reference points to the operand. Exclude the preceding opcode
    # too, since a linker can change the addressing mode.
    limit = min([len(code)] + [offset - 2 for offset, *_ in module['refs']])
    first = next((n for n, (a, b) in enumerate(zip(code, reference)) if a != b), None)
    return dict(length=len(code), target=len(reference), first_difference=first,
                first_relocatable_instruction=limit,
                different_prefix=first is not None and first < limit,
                sha256=sha256(code).hexdigest())


def trial(directory, kit, profile, targets):
    entries = {}
    hashes = {}
    for name, size in zip(UNITS, SIZES[profile], strict=True):
        source_pin, object_pin = UNITS[name]
        source = (ROOT/'src/otmac/experimental'/f'{name}.c').read_bytes().replace(b'\r\n', b'\n')
        raw = compile_unit(directory, kit, name, source, source_pin, size, profile=profile)
        hashes[name] = sha256(raw).hexdigest()
        if profile in ('default', 'near'):
            require(hashes[name] == object_pin, f'Changed control object for {name}')
        for module in read_object(raw):
            symbol = module['name']
            if not module['data'] and symbol in targets:
                require(symbol not in entries, f'Duplicate definition of {symbol}')
                entries[symbol] = compare(module, targets[symbol])
    require(entries.keys() == targets.keys(), f'Incomplete comparison for {profile}')
    return dict(options=COMPARISON_OPTIONS[profile], objects=hashes, entries=entries)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True, help='Completed Mac build directory')
    parser.add_argument('--kit', type=Path, required=True, help='MPW C 3.2.4 kit')
    parser.add_argument('--output-dir', type=Path, required=True)
    args = parser.parse_args()
    targets = procedures(args.build)
    require(SIZES.keys() == COMPARISON_OPTIONS.keys(), 'Unexpected compiler profiles')
    args.output_dir.mkdir(parents=True, exist_ok=True)
    directory = Path(tempfile.mkdtemp(prefix='review-', dir=args.output_dir))
    results = {}
    for profile in SIZES:
        results[profile] = trial(directory, args.kit, profile, targets)
        print(f'Checked {profile}', flush=True)
    report = directory/'results.json'
    report.write_text(json.dumps(results, indent=2) + '\n', encoding='utf-8')
    print(report)
    print('Procedure CD', *results)
    for symbol, body in targets.items():
        print(symbol, len(body), *[r['entries'][symbol]['length'] for r in results.values()])
    entries = [entry for r in results.values() for entry in r['entries'].values()]
    print(sum(e['length'] != e['target'] for e in entries), 'of', len(entries), 'differ in length.')
    print(sum(e['different_prefix'] for e in entries), 'of', len(entries),
          'differ before the first relocatable instruction.')
    for profile, result in results.items():
        for name, entry in result['entries'].items():
            if entry['length'] == entry['target'] and not entry['different_prefix']:
                print(f'{name} ({profile}) needs full relocation and comparison.')


if __name__ == '__main__':
    main()
