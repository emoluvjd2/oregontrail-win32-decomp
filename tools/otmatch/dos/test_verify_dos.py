"""Exercise strict DOS file comparisons in memory, without game files."""
from contextlib import redirect_stdout
from hashlib import sha256
from io import StringIO
from struct import pack_into
import unittest
from unittest.mock import Mock, patch

from verify_dos import DOS_EXES, link_info, regions, verify_dos


class VerifyDOS(unittest.TestCase):
    def setUp(self):
        # A full 512-byte page includes a two-paragraph header.
        data = bytearray(544)
        pack_into('<2s4H', data, 0, b'MZ', 0, 1, 0, 2)
        data[512:516] = b'FBOV'
        pack_into('<II', data, 520, 128, 2)
        pack_into('<12sBBH', data, 144, b'ot.exe\0\0\0ot.', 15, 4, 1993)
        self.data = bytes(data)
        self.original = Mock()
        self.original.read_bytes.return_value = self.data
        self.original.samefile.return_value = False
        self.output = Mock()
        self.output.read_bytes.return_value = self.data
        self.target = 'example'
        digest = sha256(self.data).hexdigest()
        hashes = patch.dict(DOS_EXES, {self.target: digest})
        hashes.start()
        self.addCleanup(hashes.stop)

    def check(self, expected, message, **kwargs):
        with redirect_stdout(StringIO()) as log:
            result = verify_dos(self.target, self.original, self.output, **kwargs)
        self.assertIs(result, expected)
        self.assertIn(message, log.getvalue())

    def test_identity_is_separate_from_verification(self):
        with self.assertRaises(ValueError):
            verify_dos(self.target, self.original, self.output, identify=True)
        self.output = None
        self.check(True, 'Linked as ot.exe on 1993-04-15', identify=True)
        self.check(False, 'missing output')
        self.target = 'dos301'
        self.check(False, 'unrecognized original', identify=True)

    def test_link_record_must_fit_after_the_table(self):
        changed = bytearray(self.data)
        pack_into('<I', changed, 520, 488)
        with self.assertRaisesRegex(ValueError, 'Truncated link information'):
            link_info(changed)

    def test_map_residue_counts_in_comparison(self):
        changed = bytearray(self.data)
        changed[153:156] = b'xyz'
        self.assertEqual(link_info(changed), link_info(self.data))
        self.output.read_bytes.return_value = bytes(changed)
        self.check(False, '3 differing bytes')

    def test_missing_or_aliased_output(self):
        self.check(True, 'exact, 544 bytes')
        self.original.samefile.return_value = True
        self.check(False, 'same file')
        self.output.is_file.return_value = False
        self.check(False, 'missing output')

    def test_page_boundaries(self):
        self.assertEqual(regions(self.data)[1], ('load image', 32, 512))
        partial = bytearray(self.data[:500] + self.data[512:])
        pack_into('<H', partial, 2, 500)
        self.assertEqual(regions(partial)[2], ('FBOV overlays', 500, 532))

    def test_each_region_including_last_byte(self):
        for name, start, end in regions(self.data):
            for offset in [start, end - 1]:
                with self.subTest(offset=offset):
                    changed = bytearray(self.data)
                    changed[offset] ^= 1
                    self.output.read_bytes.return_value = changed
                    self.check(False, f'{name} {end - start} bytes, 1 differing')

    def test_length_changes(self):
        self.output.read_bytes.return_value = self.data + bytes(3)
        self.check(False, '3 differing bytes, first at 0x220 length change 3')
        self.output.read_bytes.return_value = self.data[:500]
        self.check(False, '44 differing bytes, first at 0x1f4 length change -44')


if __name__ == '__main__':
    unittest.main()
