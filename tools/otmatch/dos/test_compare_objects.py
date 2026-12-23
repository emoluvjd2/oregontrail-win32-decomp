"""Compare small synthetic Borland overlays and OMF objects in memory."""
from contextlib import redirect_stdout
from hashlib import sha256
from io import StringIO
from pathlib import Path
from struct import pack, pack_into
import sys
import unittest
from unittest.mock import patch

import compare_objects as compare


def image():
    """Two directory rows, one overlay with two entries and one fixup."""
    # The load image starts at 32. The segment table is at absolute
    # offset 48. Its second row locates the stub two paragraphs in.
    data = bytearray(232)
    pack_into('<2s4H', data, 0, b'MZ', 192, 1, 0, 2)
    pack_into('<4H', data, 56, 2, 42, 3, 0)
    pack_into('<HHIHHH', data, 64, 0x3fcd, 0, 16, 6, 2, 2)
    pack_into('<HHB', data, 96, 0x3fcd, 3, 0)
    pack_into('<HHB', data, 101, 0x3fcd, 0, 0)
    # The overlay displacement is relative to the end of the FBOV header.
    pack_into('<4sIII', data, 192, b'FBOV', 24, 48, 2)
    pack_into('<6sH', data, 224, b'ABCDEF', 1)
    return data


def resident_image(code=b'ABCDEF', relocation=3):
    """Row zero starts three bytes into the first load paragraph."""
    data = image()
    pack_into('<H', data, 6, 1)
    pack_into('<HHHH', data, 24, 28, 0, 3 + relocation, 0)
    pack_into('<4H', data, 48, 0, 3 + len(code), 1, 3)
    data[35:35 + len(code)] = code
    return data


def record(kind, payload):
    header = pack('<BH', kind, len(payload) + 1)
    return header + payload + bytes([-sum(header + payload) % 256])


def module(name='sample', code=b'ABCDEF', *, second=3, split=3, segment=2,
           fixups=b'', data_fixups=b''):
    """Emit a 16-bit OMF module with a code segment and separate data."""
    def counted(text):
        return bytes([len(text)]) + text.encode('ascii')

    return b''.join([
        record(0x80, counted(name.upper() + '.C')),
        record(0x96, b'\0' + counted(name.upper() + '_TEXT') + counted('CODE')
               + counted('_DATA') + counted('DATA') + counted('DGROUP')),
        record(0x98, pack('<BHBBB', 0x68, len(code), segment, 3, 1)),
        record(0x98, pack('<BHBBB', 0x68, 4, 4, 5, 1)),
        record(0x9a, b'\x06\xff\x02'),
        record(0x8c, counted('_outside') + b'\0'),
        record(0x90, b'\0\1' + counted('_next') + pack('<HB', second, 0)),
        record(0x90, b'\0\1' + counted('_first') + pack('<HB', 0, 0)),
        record(0xa0, pack('<BH', 1, 0) + code[:3]),
        record(0xa0, pack('<BH', 1, split) + code[3:]),
        fixups,
        record(0xa0, pack('<BH', 2, 0) + b'data'),
        data_fixups,
        record(0x8a, b'\0'),
    ])


class OverlayTests(unittest.TestCase):
    def test_storage_includes_empty_overlay_and_unused_bytes(self):
        data = image()
        # Row zero represents a 16-byte empty overlay before the existing one.
        pack_into('<4H', data, 48, 5, 32, 3, 0)
        pack_into('<HHIHHH', data, 112, 0x3fcd, 0, 0, 0, 0, 0)
        data.extend(bytes(8))
        pack_into('<I', data, 196, 32)
        data[209] = 1
        data[-1] = 2
        spans, unused, nonzero = compare.overlay_storage(data)
        self.assertEqual(spans, {0: (0, 16), 1: (16, 16)})
        self.assertEqual((unused, nonzero), (24, 2))

        pack_into('<H', data, 120, 17)
        with self.assertRaisesRegex(ValueError, 'Overlapping'):
            compare.overlay_storage(data)

    def test_storage_counts_leading_space_and_rejects_stale_length(self):
        data = image()
        self.assertEqual(compare.overlay_storage(data), ({1: (16, 8)}, 16, 0))
        data.append(0)
        with self.assertRaisesRegex(ValueError, 'FBOV size'):
            compare.overlay_storage(data)

    def test_relocated_word_must_fit_in_code(self):
        data = image()
        pack_into('<H', data, 230, 5)
        with self.assertRaisesRegex(ValueError, 'Relocation outside'):
            compare.overlay(data, 1)
        with self.assertRaisesRegex(ValueError, 'Relocation outside'):
            compare.overlay(data, 1, relocations=[])

    def test_allocation_precedes_local_call_shortening(self):
        # The six-byte minimum takes an eleven-byte body into a second
        # paragraph. The fourth segment reference takes eight bytes.
        refs = [compare.Fixup(2, 4, '_external', False),
                compare.Fixup(7, 4, 1, False),
                compare.Fixup(12, 4, 1, False),
                compare.Fixup(17, 2, 1, False, 'code segment'),
                compare.Fixup(20, 2, 1, False, 'code offset')]
        self.assertEqual(compare.overlay_allocation(0, []), 16)
        self.assertEqual(compare.overlay_allocation(10, []), 16)
        self.assertEqual(compare.overlay_allocation(11, []), 32)
        self.assertEqual(compare.overlay_allocation(25, refs[:3]), 32)
        self.assertEqual(compare.overlay_allocation(25, refs), 48)
        self.assertEqual(compare.overlay_allocation(24, refs), 32)

    def test_slot_order_is_independent_of_code_length(self):
        # Moving both functions preserves order. Swapping them does not,
        # even when the two sets of entry positions are identical.
        self.assertEqual(compare.entry_order([3, 0]), compare.entry_order([4, 0]))
        self.assertNotEqual(compare.entry_order([3, 0]), compare.entry_order([0, 3]))
        with self.assertRaises(ValueError):
            compare.entry_order([3, 3])

    def test_linked_overlay_counts_all_differences_and_checks_layout(self):
        trial = image()
        trial[229] ^= 1  # outside that field
        obj = module(fixups=record(0x9c, bytes([0xc4, 0, 0x54, 1])))
        # The fixup follows the second LEDATA block, which starts at offset 3.
        trial[227] ^= 1
        with patch.object(compare, 'SEGMENTS', {'sample': (1,)}), \
                patch.object(Path, 'read_bytes', return_value=obj):
            with redirect_stdout(StringIO()) as output:
                compare.linked_overlays(image(), trial, 0, Path())
            self.assertIn('raw differences 2 outside FIXUPP operands 1', output.getvalue())
            self.assertIn('Cannot classify linked operands', output.getvalue())
            self.assertIn('First unexplained operand sample +0003', output.getvalue())
            self.assertIn('Unexplained operands (fields=1, differing bytes=1)', output.getvalue())
            pack_into('<H', trial, 230, 2)
            with redirect_stdout(StringIO()) as output:
                compare.linked_overlays(image(), trial, 0, Path())
            self.assertIn('relocations agree False', output.getvalue())
            self.assertIn('matching layouts 0', output.getvalue())

    def test_segment_words_in_overlay(self):
        offsets = []
        compare.overlay(image(), 1, relocations=offsets)
        self.assertEqual(offsets, [1])
        refs = [compare.Fixup(1, 4, '_external', False),
                compare.Fixup(8, 4, 1, False),  # becomes a near call
                compare.Fixup(15, 2, 1, False, 'code segment'),
                compare.Fixup(19, 2, 1, False, 'code offset'),
                compare.Fixup(23, 2, 2, True)]
        self.assertEqual(compare.segment_words(refs), [3, 15])
        # Within each data block the original emits higher addresses first.
        # Keep those positions in file order even across a block boundary.
        self.assertEqual(compare.segment_words(reversed(refs)), [15, 3])
        data = image()
        pack_into('<H', data, 74, 1)
        with self.assertRaises(ValueError):
            compare.overlay(data, 1)

    def test_code_excludes_fixups_and_entries_are_sorted(self):
        self.assertEqual(compare.overlay(image(), 1), (b'ABCDEF', [0, 3]))
        self.assertEqual(compare.overlay(image(), 1, slot_order=True), (b'ABCDEF', [3, 0]))

    def test_index_must_refer_to_a_directory_row(self):
        data = image()
        # Make the bytes before the directory look like a valid row.
        data[40:48] = data[56:64]
        for index in (-1, 2):
            with self.subTest(index=index), self.assertRaises(ValueError):
                compare.overlay(data, index)

    def test_directory_cannot_be_in_mz_header(self):
        data = image()
        data[24:32] = data[56:64]
        pack_into('<I', data, 200, 16)
        with self.assertRaises(ValueError):
            compare.overlay(data, 1)

    def test_invalid_directory_stub_and_entry_bounds(self):
        for label, offset, value in (
                ('directory beyond load image', 204, 20),
                ('stub outside load image', 56, 10),
                ('wrong stub length', 58, 41),
                ('resident segment', 60, 1),
                ('wrong stub interrupt', 64, 0),
                ('code beyond file', 68, 30),
                ('truncated fixups', 74, 3),
                ('wrong entry interrupt', 96, 0),
                ('entry past code', 98, 6),
                ('bad entry suffix', 100, 1)):
            with self.subTest(label=label), self.assertRaises(ValueError):
                data = image()
                data[offset] = value
                compare.overlay(data, 1)


class LinkedOperandTests(unittest.TestCase):
    @staticmethod
    def program(size=128):
        # Keep the stub at 64 and move the table to 112. The first
        # instruction loads DGROUP at 160. Rows 3 and 4 share a paragraph.
        data = image()
        pack_into('<H', data, 6, 1)
        pack_into('<4H', data, 24, 28, 0, 1, 0)
        data[32:35] = b'\xba\x08\0'
        pack_into('<II', data, 200, 112, 5)
        pack_into('<4H', data, 112, 0, 3, 1, 0)
        data[120:128] = data[56:64]
        pack_into('<4H', data, 128, 8, size, 0, 0)
        pack_into('<8H', data, 136, 1, 8, 1, 1, 1, 16, 1, 8)
        return data

    def test_report_measures_the_size_change_and_counts_each_field_once(self):
        old, new = self.program(), self.program(132)
        # Only 32 bytes of DGROUP are in the load image. A variable can
        # still be in the uninitialized part. Only its low byte changes.
        pack_into('<H', old, 227, 100)
        pack_into('<H', new, 227, 104)
        pack_into('<H', old, 74, 0)
        pack_into('<H', new, 74, 0)
        obj = module(fixups=record(0x9c, b'\xc4\0\x14\1\2'))
        with patch.object(compare, 'SEGMENTS', {'sample': (1,)}), \
                patch.object(Path, 'read_bytes', return_value=obj):
            with redirect_stdout(StringIO()) as output:
                compare.linked_overlays(old, new, 0, Path())
            self.assertIn('DGROUP size change in bytes +4', output.getvalue())
            self.assertIn('DGROUP size change (fields=1, differing bytes=1)', output.getvalue())
            self.assertIn('Unexplained operands (fields=0, differing bytes=0)', output.getvalue())
            with redirect_stdout(StringIO()) as output:
                compare.linked_overlays(old, old, 0, Path())
            self.assertIn('DGROUP size change (fields=0, differing bytes=0)', output.getvalue())
            self.assertIn('Unexplained operands (fields=0, differing bytes=0)', output.getvalue())

    def test_data_offsets_must_stay_in_range_and_follow_the_signed_shift(self):
        old = compare.OverlayTargets(self.program(512))
        new = compare.OverlayTargets(self.program(256))
        fix = compare.Fixup(0, 2, '_field', True)
        for a, b, kind in [(511, 255, 'DGROUP'), (512, 256, 'unknown'),
                           (511, 254, 'unknown'), (0, 0xff00, 'unknown')]:
            with self.subTest(a=a, b=b):
                changes = compare.changed_operands(pack('<H', a), pack('<H', b),
                                                   bytes(2), [fix], [], old, new)
                self.assertEqual(next(changes)[:2], (fix, kind))

    def test_far_call_needs_both_addresses_in_the_expected_library(self):
        targets = compare.OverlayTargets(self.program())
        code = b'\x9a' + bytes(4)
        old = b'\x9a' + pack('<HH', 1, 24)
        fix = compare.Fixup(1, 4, 'GXOPENLIB', False)
        for offset, selector, kind, count in (
                (7, 24, 'Genus', 1), (8, 32, 'Genus', 2),
                (0, 24, 'unknown', 1), (8, 24, 'unknown', 1),
                (1, 25, 'unknown', 1), (1, 40, 'unknown', 1)):
            new = b'\x9a' + pack('<HH', offset, selector)
            with self.subTest(offset=offset, selector=selector):
                changes = compare.changed_operands(old, new, code, [fix], [3], targets, targets)
                self.assertEqual(list(changes), [(fix, kind, count)])

    def test_call_must_reach_the_named_entry_when_a_map_is_present(self):
        old = b'\x9a' + pack('<HH', 1, 24)
        new = b'\x9a' + pack('<HH', 9, 32)
        code = b'\x9a' + bytes(4)
        fix = compare.Fixup(1, 4, 'GXOPENLIB', False)
        left = compare.OverlayTargets(self.program())
        entry = ' 0001:0009       GXOPENLIB\n'
        for text, result in (
                (entry * 2, 'Genus'),
                (' 0001:0008 GXOPENLIB', 'unknown'),  # Same row, wrong entry.
                (' 0020:0009 GXOPENLIB', 'unknown'),  # Selector, not paragraph.
                (' 0001:0009 GXCLOSELIB', 'unknown'),
                (entry + ' 0001:000A GXOPENLIB', 'unknown'),
                ('', 'unknown')):
            with self.subTest(text=text):
                right = compare.OverlayTargets(self.program(), compare.LinkMap(text))
                changes = compare.changed_operands(old, new, code, [fix], [3], left, right)
                self.assertEqual(list(changes), [(fix, result, 2)])

    def test_data_change_needs_the_named_variable_or_module_and_field_offset(self):
        left = compare.OverlayTargets(self.program())
        shared = ' 0008:0064      _settings\n'
        local = ' 0008:0064 0006 C=BSS  S=_BSS  G=DGROUP  M=picker.c  ACBP=48\n'
        # Both addresses shifted by four. The compiler asks for byte 5
        # of a variable at offset 100 in the rebuilt data group.
        for text, target, addend, result in (
                (shared * 2, '_settings', 5, 'DGROUP'),
                (shared, '_settings', 4, 'unknown'),
                (shared, '_fonts', 5, 'unknown'),
                (shared + '0008:0063 _settings', '_settings', 5, 'unknown'),
                (shared.replace('0008', '0009'), '_settings', 5, 'unknown'),
                (local, 3, 5, 'DGROUP'),
                (local, 2, 5, 'unknown'),
                (local.replace('0006', '0005'), 3, 5, 'unknown'),
                (local.replace('picker', 'play'), 3, 5, 'unknown'),
                (local + local.replace('0064', '0065'), 3, 5, 'unknown')):
            with self.subTest(text=text, target=target, addend=addend):
                right = compare.OverlayTargets(self.program(132), compare.LinkMap(text))
                fix = compare.Fixup(0, 2, target, True)
                changes = compare.changed_operands(pack('<H', 101), pack('<H', 105),
                                                   pack('<H', addend), [fix], [], left, right, 'picker')
                self.assertEqual(list(changes), [(fix, result, 1)])

    def test_missing_reference_evidence_leaves_the_operand_unexplained(self):
        targets = compare.OverlayTargets(self.program())
        code = b'\x9a' + bytes(4)
        old = b'\x9a' + pack('<HH', 1, 24)
        new = b'\x9a' + pack('<HH', 2, 24)
        for name, words, obj, before in (
                ('FXOPENLIB', [3], code, old), ('GXOPENLIB', [], code, old),
                ('GXOPENLIB', [3], code, bytes(5)), ('GXOPENLIB', [3], old, old),
                ('GXOPENLIB', [3], code, code)):
            with self.subTest(name=name, words=words, obj=obj, before=before):
                fixes = [compare.Fixup(1, 4, name, False)]
                changes = compare.changed_operands(before, new, obj, fixes, words, targets, targets)
                self.assertEqual(next(changes)[1], 'unknown')

    def test_invalid_field_layout_cannot_double_count_changes(self):
        fix = compare.Fixup(0, 2, '_field', True)
        overrun = compare.Fixup(1, 2, '_field', True)
        for length, fixes in ((1, [fix]), (2, [fix, fix]), (2, [overrun])):
            with self.subTest(length=length), self.assertRaises(ValueError):
                list(compare.changed_operands(bytes(length), bytes(length), bytes(2),
                                              fixes, [], None, None))

    def test_invalid_resident_row_cannot_confirm_a_call(self):
        for high, flags, low in ((65, 1, 0), (8, 3, 0), (20, 1, 16)):
            data = self.program()
            pack_into('<3H', data, 138, high, flags, low)
            with self.subTest(high=high, flags=flags, low=low):
                targets = compare.OverlayTargets(data)
                self.assertFalse(targets.genus_address('GXOPENLIB', pack('<HH', low, 24)))


class ResidentTests(unittest.TestCase):
    def test_load_paragraph_and_relocation(self):
        loaded = compare.Resident(resident_image(), 0)
        self.assertEqual(loaded.code, b'ABCDEF')
        self.assertEqual(loaded.target(3, 32, 2), (32, 8))
        for pos, offset, paragraph in [(4, 32, 2), (3, 42, 2), (3, 2, 0)]:
            with self.subTest(pos=pos, offset=offset), self.assertRaises(ValueError):
                loaded.target(pos, offset, paragraph)

    def test_bounds(self):
        for label, offset, value in (
                ('table exceeds header', 6, 2), ('relocation outside image', 28, 159),
                ('segment overlaps directory', 50, 17), ('empty segment', 50, 3),
                ('overlay row', 52, 3), ('invalid low offset', 54, 16)):
            with self.subTest(label=label), self.assertRaises(ValueError):
                data = resident_image()
                data[offset] = value
                compare.Resident(data, 0)

    def test_symbols_need_observed_addresses(self):
        loaded = compare.Resident(resident_image(), 0)
        refs = compare.References()
        refs.inspect('main', 0, loaded.code, [], loaded.code, {'_main': 0}, [], loaded=loaded)
        self.assertFalse(refs.entries)
        refs.calls.append(('_main', (3, 0)))
        self.assertEqual(refs.conflicts(), set())
        refs.calls[0] = ('_main', (0, 0))
        self.assertEqual(refs.conflicts(), {'_main'})


class GenusModuleTests(unittest.TestCase):
    def records(self, name=b'gxVC.ASM'):
        # One local jump, one ordinary byte and one load segment. An
        # unrelated data block must never supply any of the code bytes.
        return [
            (0x80, bytes([len(name)]) + name),
            (0x96, b'\x04TEXT\x04CODE'),
            (0x98, pack('<BHBBB', 0x48, 8, 1, 2, 1)),
            (0xa0, pack('<BH', 1, 0) + b'\xea\0\0\0\0'),
            (0x9c, pack('<5BH', 0xcc, 1, 0, 1, 1, 5)),
            (0xa0, pack('<BH', 1, 5) + b'A\0\0'),
            (0x9c, bytes([0xc8, 1, 0x15, 1, 1])),
            (0xa0, pack('<BH', 2, 0) + b'DATA'),
            (0x8a, b'\0'),
        ]

    def original(self, delta=0, letter=b'A', relocation=6):
        code = pack('<HBhcH', 0x9090, 0xe9, delta, letter, 0x1234)
        return resident_image(code, relocation)

    def test_local_jump_and_segment_positions(self):
        def result(**changes):
            ref = compare.Resident(self.original(**changes), 0)
            return compare.genus_difference(ref, self.records())

        self.assertIsNone(result())
        self.assertEqual(result(delta=1), 'different local jump')
        self.assertEqual(result(relocation=5), 'different segment relocations')
        self.assertIn('1 byte ', result(letter=b'B'))

    def test_unknown_code_layout_cannot_pass(self):
        for index, payload in [
            (1, b'\x04TEXT\x04DATA'), (2, b''), (3, b'\1\0'),
            (4, b'\xcc\1\0\1\1'),  # Missing explicit jump destination.
            (5, b'\1\4\0XX'),  # Overlap.
            (6, b'\xc8\2\x15\1\1'),  # Last byte of a two-byte field missing.
            (6, b'\xc8\1\x15\1\1' * 2),
        ]:
            with self.subTest(index=index, payload=payload):
                records = self.records()
                records[index] = (records[index][0], payload)
                with self.assertRaises(ValueError):
                    compare.genus_code(records)

    def transfers(self, *, entry=4, offset=4, target=2, opcode=0x9a,
                  operand=0, relocation=3, extra=b'', duplicate=False):
        # Far call from the first byte of a row starting at offset 3. The
        # second EXTDEF record supplies the symbol. Ignore the data public.
        code = pack('<BHH', opcode, offset + 3, 0)
        ref = compare.Resident(resident_image(code, relocation), 0)
        public = (0x90, b'\0\1\x04DRAW' + pack('<HB', entry, 0))
        module = [
            (0x96, b'\x04CODE'),
            (0x98, pack('<BHBBB', 0x48, 5 + len(extra), 1, 1, 1)),
            (0x8c, b'\x03SET\0'),
            (0x8c, b'\x04DRAW\0'),
            (0x90, b'\x01\x02\x04DRAW\0\0\0'),
            public,
            (0xa0, pack('<BHBI', 1, 0, 0x9a, operand) + extra),
            (0x9c, bytes([0xcc, 1, 0x26, target, target])),
        ]
        if duplicate:
            module.append(public)
        branches = {}
        compare.genus_difference(ref, module, branches=branches)
        transfers = compare.GenusTransfers()
        transfers.observe(0, ref, module, branches)
        return transfers

    def test_far_call_uses_external_index_and_row_relative_entry(self):
        transfers = self.transfers()
        self.assertEqual(transfers.sites, {b'DRAW': [(0, 4)]})
        self.assertEqual(transfers.definitions, transfers.sites)
        moved = self.transfers(entry=2)
        with redirect_stdout(StringIO()) as out:
            moved.report()
        self.assertIn('0/1 agree', out.getvalue())
        self.assertIn('kit 0+0002, game 0+0004', out.getvalue())

    def test_ambiguous_or_unresolved_symbols_cannot_count_as_matches(self):
        for args in (dict(duplicate=True), dict(target=3), dict(offset=5)):
            with self.subTest(**args), redirect_stdout(StringIO()) as out:
                self.transfers(**args).report()
                self.assertIn('1 unresolved', out.getvalue())

    def test_far_call_needs_a_comparable_caller_and_no_addend(self):
        for args in (dict(extra=b'X'), dict(relocation=2), dict(opcode=0xea),
                     dict(operand=1)):
            with self.subTest(**args):
                transfers = self.transfers(**args)
                self.assertFalse(transfers.sites)
                self.assertTrue(transfers.definitions)

    def test_far_operand_cannot_get_its_opcode_from_an_address(self):
        module = [
            (0x96, b'\x04CODE'),
            (0x98, pack('<BHBBB', 0x48, 6, 1, 1, 1)),
            (0xa0, pack('<BHHI', 1, 0, 0x9a00, 0)),
            (0x9c, bytes([0xcc, 2, 0x26, 1, 1, 0xc4, 0, 0x16, 1, 1])),
        ]
        with self.assertRaises(ValueError):
            compare.genus_code(module, branches={})

    def test_invalid_external_record_is_rejected(self):
        for record in (b'\0\0', b'\3ABC', b'\3ABC\1'):
            with self.subTest(record=record), self.assertRaises(ValueError):
                list(compare.genus_externals([(0x8c, record)]))

    def palette(self, name, symbol=b'GXSETCONVERTPALETTE', offset=5, segment=1):
        module = self.records(name)
        public = bytes([0, segment, len(symbol)]) + symbol + pack('<HB', offset, 0)
        module.insert(3, (0x90, public))
        return module

    def screen_palette(self, *modules, second=5):
        def splash(image, index, *, relocations):
            # Two far calls into row zero. Its first byte is at offset 3.
            relocations.extend([3, 8])
            return pack('<BHHBHH', 0x9a, 3 + 5, 0, 0x9a, 3 + second, 0), [0]

        with patch.object(compare, 'GENUS_MODULES', {'GX': (0, 'CP')}), \
                patch.object(compare, 'overlay', side_effect=splash), \
                patch.object(compare, 'library_modules', return_value=modules):
            result, = compare.genus_modules(self.original(), 'GX', b'')
            return result

    def test_palette_selection_uses_the_function_called_by_the_game(self):
        older = self.palette(b'gxVC.ASM')
        newer = self.palette(b'gxCP.ASM')
        virtual = self.palette(b'gxVC.ASM', b'GXVIRTUALCONVERT')
        self.assertEqual(self.screen_palette(older), ('GXVC', None))
        self.assertEqual(self.screen_palette(newer), ('GXCP', None))
        self.assertEqual(self.screen_palette(virtual, newer), ('GXCP', None))
        self.assertEqual(self.screen_palette(newer, virtual), ('GXCP', None))
        self.assertEqual(self.screen_palette(older, newer)[1], 'ambiguous')
        self.assertEqual(self.screen_palette(virtual)[1], 'missing')
        self.assertEqual(self.screen_palette()[1], 'missing')

    def test_palette_code_alone_cannot_establish_the_entry_point(self):
        self.assertEqual(self.screen_palette(self.palette(b'gxCP.ASM'), second=4)[1], 'unknown')
        moved = self.palette(b'gxCP.ASM', offset=6)
        self.assertEqual(self.screen_palette(moved)[1], 'different gxSetConvertPalette entry')
        data = self.palette(b'gxVC.ASM', segment=2)
        self.assertEqual(self.screen_palette(data)[1], 'unknown')
        malformed = self.records()
        malformed.insert(3, (0x90, b'\0\1\x20GX'))
        self.assertEqual(self.screen_palette(self.palette(b'gxCP.ASM'), malformed)[1], 'unknown')


class VersionTests(unittest.TestCase):
    @staticmethod
    def program(major, minor, offset=3, relocation=11):
        # One synthetic resident segment containing a 49-byte test record.
        data = image()
        pack_into('<H', data, 6, 1)
        pack_into('<4H', data, 24, 28, 0, offset + relocation, 0)
        pack_into('<II', data, 200, 128, 1)
        pack_into('<4H', data, 128, 0, offset + 49, 1, offset)
        start = 32 + offset
        data[start:start + 49] = bytes(range(49))
        pack_into('<H6xH', data, start + 21, major, minor)
        return data

    def versions(self, trial, symbols):
        with patch.object(compare, 'GENUS_VERSIONS', {'GX': (0, 0)}):
            original = self.program(2, 2)
            return list(compare.genus_versions(original, trial, compare.LinkMap(symbols)))

    def test_read_both_versions_with_different_segment_positions(self):
        trial = self.program(3, 12, offset=7)
        pack_into('<H', trial, 32 + 7 + 11, 1234)
        names = ' 0000:0007 idle  GXGETVERSION\n 0000:0007   GXGETVERSION\n'
        self.assertEqual(self.versions(trial, names), [('GX', (2, 2), (3, 12))])

    def test_unknown_when_symbol_is_missing_ambiguous_or_out_of_bounds(self):
        for names in ('', ' 0000:0003 GXGETVERSION\n 0000:0033 GXGETVERSION',
                      ' 0000:0004 GXGETVERSION', ' 0010:0003 GXGETVERSION'):
            with self.subTest(symbols=names):
                self.assertEqual(self.versions(self.program(2, 1), names), [('GX', (2, 2), None)])

    def test_unknown_when_instruction_or_relocation_changes(self):
        changed = self.program(2, 2)
        changed[32 + 3 + 20] ^= 1
        for trial in (changed, self.program(2, 2, relocation=12)):
            self.assertEqual(self.versions(trial, ' 0000:0003 GXGETVERSION'),
                             [('GX', (2, 2), None)])

    def library(self, minor=1, symbol=b'GXGETVERSION', offset=524, fixup=11,
                overlap=False, duplicate=False):
        # The public starts partway into a block, after a different symbol.
        # Use synthetic data for the procedure and an otherwise empty dictionary.
        body = self.program(2, minor)[35:84]
        pack_into('<H', body, 11, 0)
        block = record(0xa0, pack('<BH', 1, 0) + bytes(offset) + body)
        fix = record(0x9c, pack('>HBBB', 0xc800 + offset + fixup, 0x15, 1, 1))
        public = b'\0\1\3ABC\0\0\0' + bytes([len(symbol)]) + symbol + pack('<HB', offset, 0)
        obj = record(0x80, b'\3ABC') + record(0x90, public) + block + fix
        if overlap:
            obj += record(0xa0, pack('<BHB', 1, offset + 21, 0))
        obj += record(0x8a, b'\0')
        obj += bytes(-len(obj) % 16)
        if duplicate:
            obj += obj
        padding = -(16 + len(obj) + 3) % 512
        tail = pack('<BH', 0xf1, padding) + bytes(padding)
        header = pack('<BHIH', 0xf0, 13, 16 + len(obj) + len(tail), 1)
        return header.ljust(16, b'\0') + obj + tail + bytes(512)

    def test_unlinked_versions_at_different_offsets(self):
        original = self.program(2, 2)[35:84]
        for offset in (0, 86, 524):
            with self.subTest(offset=offset):
                data = self.library(minor=3, offset=offset)
                self.assertEqual(compare.library_version(data, 'GX', original), (2, 3))

    def test_invalid_or_ambiguous_library_versions(self):
        original = self.program(2, 2)[35:84]
        damaged = bytearray(self.library())
        damaged[21] ^= 1
        for case, data in [('no header', b'GX Kernel  2.02'), ('bad record', damaged),
                           ('truncated', self.library()[:-1]), ('wrong name', self.library(symbol=b'OTHER')),
                           ('overlap', self.library(overlap=True)), ('duplicate', self.library(duplicate=True)),
                           ('major fixup', self.library(fixup=21)), ('minor fixup', self.library(fixup=29))]:
            with self.subTest(case=case):
                self.assertIsNone(compare.library_version(data, 'GX', original))

    def test_partial_kit_needs_no_build_or_map(self):
        with patch.object(compare, 'GENUS_VERSIONS', {'GX': (0, 0), 'FX': (0, 0)}), \
                patch.object(Path, 'iterdir', return_value=[Path('gx_cl.lib')]), \
                patch.object(Path, 'is_file', return_value=True), \
                patch.object(Path, 'read_bytes', return_value=self.library()), \
                redirect_stdout(StringIO()) as output:
            compare.report_kit(self.program(2, 2), Path())
        self.assertIn('GX_CL.LIB original 2.02 kit 2.01', output.getvalue())
        self.assertIn('FX_CL.LIB original 2.02 kit missing', output.getvalue())

    def test_missing_map_preserves_the_original_version(self):
        with patch.object(compare, 'GENUS_VERSIONS', {'GX': (0, 0)}), \
                patch.object(Path, 'is_file', return_value=False), redirect_stdout(StringIO()) as output:
            link_map = compare.read_link_map(Path(), 'dos30')
            self.assertIsNone(link_map)
            compare.report_genus(self.program(2, 2), self.program(2, 1), link_map)
        self.assertIn('GX_CL.LIB original 2.02 linked unknown', output.getvalue())


class DataTests(unittest.TestCase):
    def test_duplicate_and_unexpected_relocations(self):
        data = self.group()
        pack_into('<HH', data, 32, 1, 0)
        with self.assertRaises(ValueError):
            compare.DataGroup(data)
        with self.assertRaises(ValueError):
            compare.DataGroup(self.group()).compare(4, bytes(8), [])

    def test_only_infer_data_when_both_neighbors_confirm_the_size(self):
        refs = compare.References()
        refs.rows = {'first': 0, 'middle': 1, 'last': 2}
        refs.initialized = {name: (b'abc', []) for name in reversed(refs.rows)}
        refs.bases['first segment 2'].add(8)
        for address, count in [(16, 9), (18, 6)]:
            refs.bases['last segment 2'] = {address}
            with redirect_stdout(StringIO()) as log:
                refs.report_data(self.group())
            self.assertIn(f'Initialized data {count} bytes checked', log.getvalue())
        refs.bases['last segment 2'] = {10}
        with self.assertRaises(ValueError):
            refs.report_data(self.group())

    def group(self):
        # A 48-byte MZ header precedes a runtime loading paragraph 4.
        data = image()
        pack_into('<HH', data, 6, 2, 3)
        pack_into('<H', data, 24, 28)
        pack_into('<4H', data, 28, 1, 0, 6, 4)
        data[48:51] = b'\xba\x04\0'
        pack_into('<8H', data, 64, 0, 3, 1, 0, 4, 128, 0, 0)
        pack_into('<I', data, 200, 64)
        pack_into('<HH4s', data, 116, 8, 4, b'abc\0')
        return data

    def test_load_address_requires_a_relocation_and_a_directory_row(self):
        for pos in (28, 48, 72, 76):
            data = self.group()
            data[pos] ^= 1
            with self.subTest(pos=pos), self.assertRaises(ValueError):
                compare.DataGroup(data)

    def test_data_differences_and_destination_errors_count_separately(self):
        group = compare.DataGroup(self.group())
        pointer = compare.Fixup(0, 4, 2, True)
        block = pack('<HH4s', 4, 0, b'abc\0')
        self.assertEqual(group.compare(4, block, [pointer]), (2, 0, 0))
        self.assertEqual(group.compare(4, block[:-1] + b'x', [pointer]), (3, 1, 0))
        self.assertEqual(group.compare(4, b'\5' + block[1:], [pointer]), (2, 0, 1))
        group.relocations.clear()
        self.assertEqual(group.compare(4, block, [pointer]), (2, 0, 1))
        with self.assertRaises(ValueError):
            group.compare(4, block, [pointer, pointer])
        with self.assertRaises(ValueError):
            group.compare(78, block, [pointer])

    def test_data_fixups_are_kept_separately_from_code(self):
        obj = module(data_fixups=record(0x9c, b'\xcc\0\x14\1\2'))
        blocks = {}
        _, _, code = compare.read_object(obj, 'sample', initialized=blocks)
        self.assertFalse(code)
        self.assertEqual(blocks, {'sample': (b'data', [compare.Fixup(0, 4, 2, True)])})


class ObjectTests(unittest.TestCase):
    def test_join_code_records_and_ignore_data(self):
        self.assertEqual(compare.object_code(module(), 'sample'), (b'ABCDEF', [0, 3]))

    def test_corrupt_or_incomplete_module(self):
        obj = module()
        corrupt = bytearray(obj)
        corrupt[4] ^= 1
        for label, data in (
                ('empty', b''), ('checksum', corrupt), ('truncated', obj[:-1]),
                ('no module end', obj[:-5]), ('trailing byte', obj + b'\0'),
                ('wrong module', module('other')), ('wrong segment', module(segment=4)),
                ('overlap', module(split=2)), ('gap', module(split=4)),
                ('public past code', module(second=6))):
            with self.subTest(label=label), self.assertRaises(ValueError):
                compare.object_code(data, 'sample')


class SpriteObjectTests(unittest.TestCase):
    def setUp(self):
        self.empty = record(0x96, b'\0')
        self.names = record(0x96, b'\x0bSPRITE_TEXT\x04CODE')
        self.segment = record(0x98, pack('<BHBBB', 0x48, 6, 2, 3, 1))
        self.end = record(0x8a, b'\0')
        self.obj = b''.join([
            record(0x80, b'\x0aSPRITE.ASM'),
            self.empty, record(0x88, b'\0\0'), self.names, self.segment,
            record(0x90, b'\0\1\x0b_CopyHunt16\3\0\0'),
            record(0x90, b'\0\1\x0c_CopyHunt256\0\0\0'),
            record(0xa0, b'\1\0\0ABCDEF'), self.end,
        ])

    def test_large_model_sprite_uses_named_code_segment(self):
        def sprite(*, default_length=0, group=2, entry=3, data=3):
            return b''.join([
                record(0x80, b'\x0asprite.asm'), self.empty,
                record(0x96, b'\x0bsprite_TEXT\x04CODE'),
                record(0x98, pack('<BHBBB', 0x48, default_length, 2, 3, 1)),
                record(0x96, b'\x05_DATA\x04DATA'),
                record(0x98, pack('<BHBBB', 0x48, 0, 4, 5, 1)),
                record(0x96, b'\x0bHuntSprites\x04CODE'),
                record(0x98, pack('<BHBBB', 0x48, 6, 6, 7, 1)),
                record(0x96, b'\x06DGROUP'),
                record(0x9a, bytes([8, 0xff, group])),
                record(0x90, bytes([0, entry]) + b'\x0b_CopyHunt16\3\0\0'),
                record(0x90, b'\0\3\x0c_CopyHunt256\0\0\0'),
                record(0xa0, pack('<BH', data, 0) + b'ABCDEF'), self.end,
            ])

        self.assertEqual(compare.read_object(sprite(), 'sprite'),
                         compare.read_object(self.obj, 'sprite'))
        for change in (dict(default_length=1), dict(group=1), dict(entry=1), dict(data=2)):
            with self.subTest(change=change), self.assertRaises(ValueError):
                compare.read_object(sprite(**change), 'sprite')

    def test_public_order_survives_both_sprite_layouts(self):
        code, names, fixes = compare.read_object(self.obj, 'sprite')
        self.assertEqual(code, b'ABCDEF')
        self.assertEqual(list(names.items()), [('_CopyHunt16', 3), ('_CopyHunt256', 0)])
        self.assertEqual(fixes, [])
        code, names, fixes = compare.read_object(module('sprite'), 'sprite')
        self.assertEqual(code, b'ABCDEF')
        self.assertEqual(list(names.items()), [('_next', 3), ('_first', 0)])
        self.assertEqual(fixes, [])

    def test_fixups_are_still_checked_in_assembler_code(self):
        for offset in (4, 5):
            fix = record(0x9c, bytes([0xc4, offset, 0x54, 1]))
            obj = self.obj.replace(self.end, fix + self.end)
            if offset == 4:
                _, _, fixes = compare.read_object(obj, 'sprite')
                self.assertEqual(fixes, [compare.Fixup(4, 2, 1, False)])
            else:
                with self.assertRaises(ValueError):
                    compare.read_object(obj, 'sprite')

    def test_reject_mixed_or_incomplete_segment_layouts(self):
        for label, before, after in (
                ('no empty name', self.empty, b''),
                ('duplicate empty name', self.empty, self.empty * 2),
                ('missing names', self.names, b''),
                ('duplicate names', self.names, self.names * 2),
                ('shared code', self.names, record(0x96, b'\x05_TEXT\x04CODE')),
                ('byte alignment', self.segment, record(0x98, pack('<BHBBB', 0x28, 6, 2, 3, 1))),
                ('extra segment', self.segment, self.segment * 2),
                ('group', self.segment, self.segment + record(0x9a, b'\1\xff\1'))):
            with self.subTest(label=label), self.assertRaises(ValueError):
                compare.read_object(self.obj.replace(before, after), 'sprite')
        with self.assertRaises(ValueError):
            compare.read_object(self.obj, 'doscalls')
        with self.assertRaises(ValueError):
            compare.read_object(module('doscalls'), 'doscalls')


class FixupTests(unittest.TestCase):
    def test_offsets_relative_to_own_data_block(self):
        # A two-byte external offset and a far pointer beginning 256 bytes
        # into the second code block. The last fixup belongs to data.
        obj = module(code=bytes(263), fixups=record(0x9c, b'\xc4\0\x16\1\1\xcd\0\x56\1'),
                     data_fixups=record(0x9c, b'\xcc\0\x14\1\2'))
        code, names, fixes = compare.read_object(obj, 'sample')
        self.assertEqual(names, {'_first': 0, '_next': 3})
        entries = sorted(names.values())
        self.assertEqual(fixes, [compare.Fixup(3, 2, '_outside', True),
                                 compare.Fixup(259, 4, '_outside', False)])
        original = bytearray(code)
        for offset in (0, 3, 4, 259, 262):
            original[offset] = 1
        self.assertEqual(compare.classify(original, entries, code, entries, fixes), (5, 4, 0, 1))

    def test_invalid_fixup_forms(self):
        for label, payload in (
                ('truncated', b'\xc4\0\x54'), ('thread', b'\x44\0\x54\1'),
                ('relative', b'\x84\0\x54\1'), ('displacement', b'\xc4\0\x50\1\0\0'),
                ('frame index', b'\xc4\0\x14\2\2'), ('segment index', b'\xc4\0\x54\3'),
                ('external index', b'\xc4\0\x56\2'), ('crosses block', b'\xcc\0\x54\1')):
            with self.subTest(label=label), self.assertRaises(ValueError):
                compare.read_object(module(fixups=record(0x9c, payload)), 'sample')
        fix = b'\xc4\0\x54\1'
        with self.assertRaises(ValueError):
            compare.read_object(record(0x9c, fix) + module(), 'sample')
        with self.assertRaises(ValueError):
            compare.read_object(module(fixups=record(0x9d, fix)), 'sample')

    def test_local_call_requires_the_same_entry(self):
        # The near call returns to byte 8. Its signed displacement of -8
        # selects the first public, just like the object's local far call.
        obj = module(code=b'abc\x9a\0\0\0\0', fixups=record(0x9c, b'\xcc\1\x54\1'))
        code, names, fixes = compare.read_object(obj, 'sample')
        entries = sorted(names.values())
        near = b'abc\x90\x0e\xe8\xf8\xff'
        self.assertEqual(compare.classify(near, entries, code, entries, fixes), (5, 4, 1, 0))
        wrong = near[:-2] + pack('<h', -5)  # valid entry 3 but different destination
        for original, offsets, fields in (
                (wrong, entries, fixes), (near, [3], fixes),
                (near, entries, [compare.Fixup(4, 4, '_outside', False)])):
            with self.subTest(original=original, offsets=offsets, fields=fields):
                self.assertEqual(compare.classify(original, offsets, code, entries, fields),
                                 (5, 4, 0, 1))


class AddressTests(unittest.TestCase):
    def test_external_data_must_agree_with_the_owning_object(self):
        for value, expected in ((514, set()), (513, {'_outside'})):
            # Segment two starts at 512. The public name is two bytes in.
            public = record(0x90, b'\1\2\10_outside' + pack('<HB', 2, 0))
            variables = {}
            compare.read_object(module(data_fixups=public), 'sample', variables=variables)
            self.assertEqual(variables, {'_outside': (2, 2)})
            refs = compare.References()
            refs.inspect('caller', 1, pack('<H', value), [], bytes(2), {},
                         [compare.Fixup(0, 2, '_outside', True)])
            refs.inspect('sample', 2, pack('<H', 512), [], bytes(2), {},
                         [compare.Fixup(0, 2, 2, True)], variables=variables)
            self.assertEqual(refs.conflicts(), expected)

    def test_split_callback_needs_both_loads_and_the_correct_destination(self):
        data = b'abc' + b'\xb8\0\0\x50' * 2
        fixups = b'\xc8\1\x56\1\xd4\5\x56\1'
        original = bytearray(data)
        pack_into('<H', original, 4, 40)
        pack_into('<H', original, 8, 37)
        obj = module(code=data, fixups=record(0x9c, fixups))
        refs = compare.References()
        refs.inspect('callee', 5, b'xyz', [2, 0], b'xyz', {'_outside': 0}, [])
        refs.inspect('sample', 2, original, [0, 3], *compare.read_object(obj, 'sample'))
        self.assertEqual(refs.callbacks, [('_outside', 37, 40)])
        self.assertEqual(refs.conflicts(), set())
        for part in (fixups[:4], fixups[4:]):
            obj = module(code=data, fixups=record(0x9c, part))
            with self.subTest(part=part), self.assertRaises(ValueError):
                refs.inspect('sample', 2, original, [0, 3], *compare.read_object(obj, 'sample'))

    def test_local_callback_accounts_for_resident_low_offset(self):
        code = b'abc\xb8\0\0\x50\xb8\3\0\x50'
        obj = module(code=code, fixups=record(0x9c, b'\xc8\1\x54\1\xc4\5\x54\1'))
        original = bytearray(code)
        original[8] = 6  # object offset 3 plus segment low offset 3
        loaded = compare.Resident(resident_image(original, relocation=4), 0)
        refs = compare.References()
        refs.inspect('sample', 0, original, [], *compare.read_object(obj, 'sample'), loaded=loaded)
        self.assertEqual(refs.callbacks, [('_next', 6, 0)])
        self.assertEqual(refs.conflicts(), set())

    def test_overlay_callback_uses_slot_of_local_entry(self):
        code = b'abc\xb8\0\0\x50\xb8\3\0\x50'
        parts = b'\xc8\1\x54\1\xd4\5\x54\1'
        original = bytearray(code)
        original[4] = 40
        for offset, expected in ((32, set()), (37, {'_next'})):
            original[8] = offset
            obj = module(code=code, fixups=record(0x9c, parts))
            refs = compare.References()
            refs.inspect('sample', 5, original, [3, 0], *compare.read_object(obj, 'sample'))
            self.assertEqual(refs.conflicts(), expected)
        for missing in (parts[:4], parts[4:]):
            obj = module(code=code, fixups=record(0x9c, missing))
            with self.assertRaises(ValueError):
                refs.inspect('sample', 5, original, [3, 0], *compare.read_object(obj, 'sample'))

    def test_external_call_requires_correct_stub_even_when_lengths_agree(self):
        obj = module(code=b'abc\x9a\0\0\0\0', fixups=record(0x9c, b'\xcc\1\x56\1'))
        code, names, fixes = compare.read_object(obj, 'sample')
        for slot, expected in ((37, set()), (32, {'_outside'})):
            refs = compare.References()
            # Entry zero is second in the callee's directory.
            refs.inspect('callee', 5, b'xyz', [2, 0], b'xyz', {'_outside': 0}, [])
            original = code[:4] + pack('<HH', slot, 5 * 8)
            refs.inspect('sample', 2, original, [0, 3], code, names, fixes)
            self.assertEqual(refs.conflicts(), expected)

    def test_data_bases_are_shared_only_for_external_names(self):
        refs = compare.References()
        fields = [compare.Fixup(0, 2, '_shared', True), compare.Fixup(2, 2, 3, True)]
        refs.inspect('one', 1, pack('<HH', 512, 20), [], bytes(4), {}, fields)
        refs.inspect('two', 2, pack('<HH', 514, 40), [], pack('<HH', 2, 0), {}, fields)
        self.assertEqual(refs.conflicts(), set())
        refs.inspect('one', 1, pack('<HH', 513, 21), [], bytes(4), {}, fields)
        self.assertEqual(refs.conflicts(), {'_shared', 'one segment 3'})


class FileLibraryTests(unittest.TestCase):
    def setUp(self):
        # A shared _TEXT segment, two external calls and no data segment.
        code = b'\x9a\0\0\0\0' * 2
        self.obj = b''.join([
            record(0x80, b'\x0cDOSCALLS.ASM'),
            record(0x96, b'\0'),
            record(0x96, b'\x05_TEXT\x04CODE'),
            record(0x98, pack('<BHBBB', 0x28, len(code), 2, 3, 1)),
            record(0x8c, b'\x09_memalloc\0'),
            record(0x90, b'\0\1\x06_fload\0\0\0'),
            record(0x90, b'\0\1\x0a_floadpara\5\0\0'),
            record(0xa0, b'\1\0\0' + code),
            record(0x9c, b'\xcc\1\x56\1\xcc\6\x56\1'),
            record(0x8a, b'\0'),
        ])
        self.loaded = compare.Resident(resident_image(), 0)
        base = 0x06b7 - self.loaded.low
        self.loaded.code = bytes(base) + b'\x9a\x25\0\2\0' * 2 + bytes(4000)
        self.loaded.relocations = {base + 3, base + 8}
        self.entries = {'_memalloc': {(37, 8)}}

    def test_short_sdk_counts_all_missing_bytes(self):
        with redirect_stdout(StringIO()) as log:
            compare.file_library(self.loaded, self.obj, self.entries)
        self.assertIn('size 10 of 1721 raw differences 1715 FIXUPP operands 4 other 1711',
                      log.getvalue())
        with self.assertRaises(ValueError):
            compare.read_object(self.obj, 'memory')

    def test_reject_wrong_stub_or_ambiguous_region(self):
        with self.assertRaisesRegex(ValueError, 'stub'):
            compare.file_library(self.loaded, self.obj, {'_memalloc': {(32, 8)}})
        self.loaded.relocations.update({4000, 4005})
        with self.assertRaisesRegex(ValueError, 'uniquely'):
            compare.file_library(self.loaded, self.obj, self.entries)
        self.loaded.relocations.clear()
        with self.assertRaisesRegex(ValueError, 'uniquely'):
            compare.file_library(self.loaded, self.obj, self.entries)

    def test_partial_link_counts_relocated_bytes_and_rejects_wrong_calls(self):
        def resident(paragraph, offset):
            segment = compare.Resident(resident_image(), 0)
            segment.low = 0
            segment.rows = [(0, 0, 1, 0)] + [(0, 0, 3, 0)] * 5 + [(paragraph, 42, 3, 0)]
            segment.code = bytes(0x295) + pack('<BHH', 0x9a, offset, paragraph) + bytes(4000)
            segment.relocations = {0x298}
            return segment

        def report(candidate, slots):
            original = resident(0x1234, 37)
            with (patch.object(compare, 'Resident', side_effect=[original, candidate]),
                  patch.object(compare, 'overlay', side_effect=[(b'', [3, 0]), (b'', slots)]),
                  redirect_stdout(StringIO()) as log):
                compare.linked_sdk(b'', b'', {'_memfree': {(37, 6 * 8)}})
            return log.getvalue().splitlines()[1]

        right = resident(0x5678, 37)
        self.assertIn('raw differences 2 in verified segment words 2 other 0', report(right, [3, 0]))
        self.assertIn('verified segment words 0 other 2', report(right, [0, 3]))
        self.assertIn('verified segment words 0 other 3', report(resident(0x5678, 32), [3, 0]))
        right.relocations.clear()
        self.assertIn('calls verified 0 of 1 relocation positions differing 1', report(right, [3, 0]))


class ReportTests(unittest.TestCase):
    def test_wrong_relocation_order_is_reported(self):
        # A pair of far calls has the correct segment words. The object
        # records the second one first, unlike the overlay on disk.
        code = b'\x9a\0\0\0\0' * 2
        # Keep both operands in the second data record for this fixture.
        data = b'abc' + code
        obj = module(code=data, second=8,
                     fixups=record(0x9c, b'\xcc\6\x56\1\xcc\1\x56\1'))

        def original(image, index, *, slot_order, relocations):
            relocations.extend([6, 11])
            return data, [0, 8]

        with (patch.object(compare, 'overlay', original),
              patch.object(Path, 'read_bytes', return_value=obj),
              redirect_stdout(StringIO()) as log):
            compare.measure(b'', 0, Path(), {'sample': (1,)}, compare.References())
        self.assertIn('Different segment relocation order for sample', log.getvalue())
        self.assertIn('1 tables differ', log.getvalue())

    def test_count_substitutions_missing_and_extra_bytes(self):
        # Both objects refer to the same synthetic demo overlay. Differences
        # in entry offsets are reported separately from the raw byte count.
        files = {
            'game.exe': resident_image(),
            'main.obj': module('main', b'ZYXDEF'),
            'sample.obj': module(code=b'AZCDE'),                   # one change, one missing
            'other.obj': module('other', b'ABCDXYGH', second=4),  # two changes, two extra
        }
        digest = sha256(files['game.exe']).hexdigest()
        segments = {'sample': (0, 0, 1), 'retail': (1, 1, None), 'other': (0, 0, 1)}
        with (patch.object(compare, 'SEGMENTS', segments),
              patch.object(compare, 'RESIDENT', {'main': (0, 0, 0)}),
              patch.dict(compare.DOS_EXES, {'dosdemo': digest}),
              patch.object(sys, 'argv', ['compare_objects', 'dosdemo', '--original', 'game.exe']),
              patch.object(Path, 'read_bytes', lambda path: files[path.name]),
              redirect_stdout(StringIO()) as log):
            compare.main()
        report = log.getvalue()
        self.assertNotIn('retail', report)
        self.assertIn('sample size 5 of 6 entry offsets agree raw differences 2', report)
        self.assertIn('other size 8 of 6 entry offsets differ raw differences 4', report)
        self.assertIn('2 objects, 4 public entries, 13 code bytes, 6 differing bytes', report)
        self.assertIn('FIXUPP operands 0 local call opcodes 0 other 6', report)
        self.assertIn('main size 6 of 6 no entry table raw differences 3', report)
        self.assertIn('Resident 1 objects, 2 resident object symbols, 6 code bytes, 3 differing bytes', report)


if __name__ == '__main__':
    unittest.main()
