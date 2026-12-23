"""Keep the guided build's input list in sync with whole-file verification."""
from pathlib import Path
import unittest

from verify_period import DOS_EXES, FORKS, IMAGES


class GuidedBuildTests(unittest.TestCase):
    def test_edition_table(self):
        expected = {digest: target for target, digest in DOS_EXES.items()}
        for target, digests in FORKS.items():
            for digest in digests:
                expected[digest] = target
        for release, target in [('win31', 'win16'), ('win95', 'win32')]:
            expected[IMAGES[release + '_exe'][1]] = target
            expected[IMAGES[release + '_dll'][1]] = target + '-dll'

        table = Path(__file__).resolve().parents[1] / 'period' / 'editions.txt'
        actual = {}
        for row in table.read_text(encoding='ascii').splitlines():
            digest, target, title = row.split(maxsplit=2)
            self.assertNotIn(digest, actual, title)
            actual[digest] = target
        self.assertEqual(expected, actual)


if __name__ == '__main__':
    unittest.main()
