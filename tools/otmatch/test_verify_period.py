"""Check the Mac comparison and its breakdown with synthetic resource forks."""
from contextlib import redirect_stdout
from hashlib import sha256
from io import StringIO
from struct import pack_into
import unittest
from unittest.mock import Mock

from check_mac_comparison import compare_forks, report_handle_steps, report_handles
from verify_period import check, mac_differences


def resource_fork():
    # Three empty resources, two types, and a gap before the type list.
    directory = 256 + 3 * 4
    types = directory + 30
    refs = types + 2 + 2 * 8
    end = refs + 3 * 12
    fork = bytearray(end)
    pack_into('>4I', fork, 0, 256, directory, 12, end - directory)
    fork[directory:directory + 16] = fork[:16]
    pack_into('>HH', fork, directory + 24, types - directory, end - directory)
    pack_into('>H', fork, types, 1)
    pack_into('>4sHH', fork, types + 2, b'TEXT', 1, refs - types)
    pack_into('>4sHH', fork, types + 10, b'PICT', 0, refs + 24 - types)
    for i in range(3):
        pack_into('>HhII', fork, refs + 12 * i, i + 1, -1, i * 4, 0)
    return bytes(fork)


class MacComparison(unittest.TestCase):
    def setUp(self):
        self.original = resource_fork()

    def compare(self, data):
        source, candidate = Mock(), Mock()
        source.samefile.return_value = False
        source.read_bytes.return_value = self.original
        candidate.read_bytes.return_value = data
        output = StringIO()
        with redirect_stdout(output):
            ok = check('test', candidate, source, (sha256(self.original).hexdigest(),),
                       resource_fork=True)
        return ok, output.getvalue()

    def test_every_position_counted_once_even_with_damaged_candidate_offsets(self):
        damaged = bytes(b ^ 255 for b in self.original)
        counts = mac_differences(self.original, damaged)
        self.assertEqual(counts, {
            'fork header': 16, 'HFS file record': 78, 'other reserved bytes': 162,
            'resource data': 12, 'next map pointer': 4, 'file reference': 2,
            'saved handles': 12, 'rest of map': 66,
        })
        self.assertEqual(sum(counts.values()), len(damaged))

    def test_metadata_alone_fails(self):
        changed = bytearray(self.original)
        for pos in (47, 48, 125, 126, 268 + 19, 268 + 20, -5, -4):
            changed[pos] ^= 1
        ok, report = self.compare(changed)
        self.assertFalse(ok)
        self.assertIn('8 differing bytes, first at 0x2f', report)
        self.assertIn('HFS file record 2', report)
        self.assertIn('other reserved bytes 2', report)
        for field in ('next map pointer', 'file reference', 'saved handles', 'rest of map'):
            self.assertIn(field + ' 1', report)

    def test_truncated_handle_and_extra_tail(self):
        for data, total, delta in ((self.original[:-2], 2, -2),
                                   (self.original + b'!', 1, 1)):
            ok, report = self.compare(data)
            self.assertFalse(ok)
            self.assertIn(f'{total} differing bytes', report)
            self.assertIn(f'length change {delta}', report)
            self.assertNotIn('saved handles', report)
        changed = self.original[:-4] + b'!!'
        ok, report = self.compare(changed)
        self.assertFalse(ok)
        self.assertIn('4 differing bytes', report)
        self.assertIn('saved handles 2', report)

    def test_exact_fork_passes(self):
        ok, report = self.compare(self.original)
        self.assertTrue(ok)
        self.assertIn('exact,', report)
        self.assertNotIn('Differences', report)

    def test_handle_shifts_follow_resource_ids(self):
        original = bytearray(self.original)
        for offset, address in [(-28, 0x2000), (-16, 0x2004), (-4, 0x2008)]:
            pack_into('>I', original, len(original) + offset, address)
        rebuilt = bytearray(original)
        # Swap the two TEXT entries. Their handles have both moved down
        # four bytes. PICT 3 has moved up by eight.
        rebuilt[-36:-12] = original[-24:-12] + original[-36:-24]
        for offset, address in [(-28, 0x2000), (-16, 0x1ffc), (-4, 0x2010)]:
            pack_into('>I', rebuilt, len(rebuilt) + offset, address)
        source, candidate = Mock(), Mock()
        source.samefile.return_value = False
        source.read_bytes.return_value = bytes(original)
        candidate.read_bytes.return_value = bytes(rebuilt)
        output = StringIO()
        with redirect_stdout(output):
            self.assertFalse(compare_forks(source, candidate))
        report = output.getvalue()
        self.assertIn('-4  2 handles', report)
        self.assertIn('+8  1 handle  PICT 3', report)
        differences = sum(a != b for a, b in zip(original, rebuilt))
        self.assertIn(f'including any length change: {differences}.', report)

    def test_common_steps_may_start_at_different_resources(self):
        keys = [('STR#', i) for i in range(5)]
        layout = {key: (4, i * 12) for i, key in enumerate(keys)}
        # The two dictionaries list references in opposite orders. Both
        # files store the resources in the same physical order.
        original = dict(zip(keys, [100, 96, 88, 92, 116]))
        rebuilt = dict(reversed(list(zip(keys, [184, 208, 204, 196, 200]))))
        output = StringIO()
        with redirect_stdout(output):
            report_handle_steps(original, rebuilt, layout, layout)
        report = output.getvalue()
        self.assertIn('0/4 agree', report)
        self.assertIn('3 handle steps', report)
        self.assertIn('original  STR# 0 through STR# 3', report)
        self.assertIn('rebuilt  STR# 1 through STR# 4', report)

    def test_step_count_compares_adjacent_handles_in_physical_order(self):
        keys = [('MENU', i) for i in range(4)]
        layout = {key: (4, i * 12) for i, key in enumerate(keys)}
        reversed_layout = {key: (4, i * 12) for i, key in enumerate(reversed(keys))}
        before = dict(zip(keys, [104, 112, 100, 116]))
        after = dict(zip(keys, [216, 200, 212, 204]))
        output = StringIO()
        with redirect_stdout(output):
            report_handle_steps(before, after, layout, reversed_layout)
        self.assertIn('3 handle steps', output.getvalue())
        self.assertIn('rebuilt  MENU 3 through MENU 0', output.getvalue())
        self.assertNotIn('between the same resources', output.getvalue())

    def test_missing_or_duplicate_slots_do_not_form_a_sequence(self):
        original = {('MENU', i): 0x100 + 4 * i for i in range(4)}
        rebuilt = {('MENU', i): 0x104 for i in range(4)}
        output = StringIO()
        with redirect_stdout(output):
            report_handle_steps(original, rebuilt, {}, {})
            report_handle_steps(original, {}, {}, {})
        self.assertEqual(output.getvalue(), '')

    def test_rotated_slots_still_fail_the_whole_fork_comparison(self):
        original = bytearray(self.original)
        rebuilt = bytearray(self.original)
        for i, address in enumerate((0x104, 0x108, 0x100)):
            pack_into('>I', original, len(original) - 28 + 12 * i, address)
            pack_into('>I', rebuilt, len(rebuilt) - 28 + 12 * i, 0x100 + 4 * i)
        source, candidate = Mock(), Mock()
        source.samefile.return_value = False
        source.read_bytes.return_value = bytes(original)
        candidate.read_bytes.return_value = bytes(rebuilt)
        output = StringIO()
        with redirect_stdout(output):
            self.assertFalse(compare_forks(source, candidate))
        report = output.getvalue()
        self.assertIn('3 refer to different resources', report)
        self.assertIn('0x00000100  original PICT 3, rebuilt TEXT 1', report)
        self.assertIn('including any length change: 3.', report)

    def test_changed_handle_set_is_reported_even_when_shared_addresses_agree(self):
        original = {('MENU', 1): 0x100, ('MENU', 2): 0x104}
        rebuilt = {('MENU', 1): 0x100, ('CODE', 1): 0x104}
        output = StringIO()
        with redirect_stdout(output):
            report_handles(original, rebuilt)
        self.assertIn('only in the original (1)  MENU 2', output.getvalue())
        self.assertIn('only in the rebuild (1)  CODE 1', output.getvalue())
        self.assertNotIn('refer to different resources', output.getvalue())

    def test_large_handle_sets_keep_the_full_count(self):
        rebuilt = {('CODE', i): 0x100 + i * 4 for i in range(40)}
        output = StringIO()
        with redirect_stdout(output):
            report_handles({}, rebuilt)
        self.assertIn('only in the rebuild (40)', output.getvalue())
        self.assertIn('CODE 11, and 28 more', output.getvalue())
        self.assertNotIn('CODE 12', output.getvalue())

    def test_repeated_addresses_cannot_identify_slot_owners(self):
        original = {('MENU', 1): 0x100, ('MENU', 2): 0x104, ('MENU', 3): 0x104}
        rebuilt = {('MENU', 1): 0x104, ('MENU', 2): 0x100, ('MENU', 3): 0x104}
        output = StringIO()
        with redirect_stdout(output):
            report_handles(original, rebuilt)
        self.assertNotIn('refer to different resources', output.getvalue())

    def test_only_common_nonzero_handles_contribute_to_shifts(self):
        original = {('MENU', 1): 0x1000, ('MENU', 2): 0x1004, ('MENU', 3): 0x1008}
        rebuilt = {('MENU', 2): 0x1004, ('MENU', 3): 0x100c, ('MENU', 4): 0x1010}
        output = StringIO()
        with redirect_stdout(output):
            report_handles(original, rebuilt)
        self.assertIn('2 in both, 1 at the same address', output.getvalue())
        self.assertIn('No shift accounts for a majority', output.getvalue())


if __name__ == '__main__':
    unittest.main()
