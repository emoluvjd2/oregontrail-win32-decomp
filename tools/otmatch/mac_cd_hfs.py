"""Read verified Oregon Trail Macintosh resource forks from the hybrid OTCD CHD.

The HFS partition includes the graphics files missing from the Windows
directory tree. This reader supports the one known CHD encoding, opens
the image read-only and decodes only catalog and requested file extents.
"""
from hashlib import sha256
from pathlib import Path
import struct
import zlib

from check_mac_scopes import CD_SHA256, require


# The header identifies the disc, geometry, compression and map position.
# Pinning the encoded map also pins the compression type of every hunk.
HEADER = '49329f9ca9f99474353f3b5780137c18018e817fb8467c7a48c563171791c48a'
HUNK_MAP = 'fb297e68c4438a1fec671273604a46940b07aae1bb4c664fb7d8be7fc05c17ae'
CATALOG = 'c9133deb7bc921c1efd81bbf4bab1710bbd95f951ab2dc039e3b55dc3dca7f62'
INSTALLED = 'c04f7480eb2c4af59664d241495839e6fa90628038be193c84f48ddcfbc6bde2'
GRAPHICS = {
    1: 'ac3d0b5e5647f200d6e84b78e2f35f99971f43155a9f3d4d215a0c0dc584a705',
    2: 'b0ed31a070c53ba06d5b88480f04ee3be167a11bbf23b5999cdc568df6a81d62',
    3: '00ea352109b788e810cf9870c1316aabfe57c4286a19cfb61723970dcf4c5dbb',
    4: '0fddd0c91d4202a7585bcf662c2a8812d1783faec90c27c6e885ce941cc15582',
}
HUNK_BYTES = 8 * 2048  # eight Mode 1 payloads, without headers, ECC or subchannels


def number(data, start, size):
    return int.from_bytes(data[start:start+size], 'big')


def read_at(stream, offset, size):
    stream.seek(offset)
    data = stream.read(size)
    require(len(data) == size, 'Truncated OTCD image')
    return data


def hunk_offsets(stream):
    header = read_at(stream, 0, 124)
    require(sha256(header).hexdigest() == HEADER, 'Expected the OTCD v5 CD Deflate image')
    map_start = number(header, 40, 8)
    encoded = read_at(stream, map_start, 16 + 145362)
    require(not stream.read(1) and sha256(encoded).hexdigest() == HUNK_MAP,
            'Wrong OTCD length or compressed hunk map')

    # In this exact map the 608-bit Huffman/RLE prefix selects codec 0
    # (cdzl) for all hunks, with no parent or duplicate hunk references.
    # Each remaining entry holds a 15-bit compressed length and a 16-bit
    # CRC. Hashing each recovered fork separately checks the actual data.
    offsets = [number(encoded, 4, 6)]
    hunk_size = number(header, 56, 4)
    count = (number(header, 32, 8) + hunk_size - 1) // hunk_size
    bit = 16 * 8 + 608
    for _ in range(count):
        start, shift = divmod(bit, 8)
        length = (number(encoded, start, 3) >> (9 - shift)) & 0x7fff
        offsets.append(offsets[-1] + length)
        bit += 31
    require(offsets[-1] == map_start and bit + 5 == 8 * len(encoded), 'Wrong CHD map extent')
    return offsets


def payload(compressed):
    # Each hunk has a one-byte ECC mask and a two-byte Deflate size.
    # The second Deflate stream stores only optical subchannel data.
    length = number(compressed, 1, 2)
    require(0 < length < len(compressed) - 3, 'Invalid compressed CD hunk length')
    inflater = zlib.decompressobj(-15)
    try:
        frames = inflater.decompress(compressed[3:3+length], 8 * 2352 + 1)
    except zlib.error as error:
        raise ValueError('Invalid compressed CD frames') from error
    require(inflater.eof and not inflater.unused_data and len(frames) == 8 * 2352
            and frames[15::2352] == bytes([1]) * 8, 'Expected eight Mode 1 frames')
    return b''.join(frames[pos+16:pos+2064] for pos in range(0, len(frames), 2352))


def catalog_files(catalog):
    """Resolve directory IDs and file names from the verified HFS catalog leaves."""
    require(sha256(catalog).hexdigest() == CATALOG, 'Unexpected OTCD HFS catalog')
    directories = {}
    files = {}
    node = number(catalog, 24, 4)
    while node:
        leaf = catalog[512*node:512*(node+1)]
        require(leaf[8] == 255, 'Expected an HFS catalog leaf')
        for index in range(number(leaf, 10, 2)):
            start = number(leaf, 510 - 2*index, 2)
            end = number(leaf, 508 - 2*index, 2)
            record = leaf[start:end]
            parent = number(record, 2, 4)
            name = record[7:7+record[6]].decode('mac_roman')
            entry = record[(record[0]+2) & ~1:]
            if entry[0] == 1:
                directories[parent, name] = number(entry, 6, 4)
            elif entry[0] == 2:
                files[parent, name] = entry
        node = number(leaf, 0, 4)
    root = directories[1, 'Oregon Trail CD']
    installed = directories[root, 'Macintosh HD Install']
    graphics = directories[root, 'Oregon Data']
    result = {'disc': files[root, 'Oregon Trail CD'],
              'installed': files[installed, 'Oregon Trail CD']}
    for index in GRAPHICS:
        result[index] = files[graphics, f'Graphics {index}']
    return result


class MacCD:
    """Use as a context manager. Return raw fork bytes without saving media."""

    def __init__(self, path):
        self.path = Path(path)
        self.stream = None

    def __enter__(self):
        require(self.stream is None, 'OTCD image is already open')
        require(self.path.is_file(), 'Expected the path of an OTCD CHD file')
        self.stream = self.path.open('rb')
        try:
            self.offsets = hunk_offsets(self.stream)
            self.files = self._catalog()
        except BaseException:
            self.stream.close()
            self.stream = None
            raise
        return self

    def __exit__(self, *exc):
        self.stream.close()
        self.stream = None

    def _read(self, position, length):
        first, skip = divmod(position, HUNK_BYTES)
        end = (position + length + HUNK_BYTES - 1) // HUNK_BYTES
        require(0 <= first < end < len(self.offsets), 'HFS read outside CD')
        data = bytearray()
        for index in range(first, end):
            start, stop = self.offsets[index:index+2]
            data.extend(payload(read_at(self.stream, start, stop - start)))
        return bytes(data[skip:skip+length])

    def _extent(self, record, offset, size):
        # The catalog and all six supported resource forks occupy one
        # contiguous extent each. No extents-overflow lookup is needed.
        block, count = struct.unpack_from('>HH', record, offset)
        require(record[offset+4:offset+12] == bytes(8)
                and (count-1)*HUNK_BYTES < size <= count*HUNK_BYTES
                and 0 < size <= 11*1024*1024, 'Invalid OTCD HFS extent')
        return self._read(self.base + block*HUNK_BYTES, size)

    def _catalog(self):
        # Apple partition map block 2 points to the HFS partition. The
        # master directory block follows its two boot blocks.
        partition = self._read(2*512, 512)
        require(partition[:2] == b'PM' and partition[48:58] == b'Apple_HFS\0'
                and number(partition, 8, 4) == 205, 'Missing OTCD HFS partition')
        volume = number(partition, 8, 4) * 512
        directory = self._read(volume + 1024, 512)
        require(directory[:2] == b'BD' and directory[36:52] == b'\x0fOregon Trail CD'
                and number(directory, 20, 4) == HUNK_BYTES, 'Unexpected OTCD volume')
        self.base = volume + 512 * number(directory, 28, 2)
        catalog = self._extent(directory, 150, number(directory, 146, 4))
        return catalog_files(catalog)

    def _fork(self, key, identity, expected):
        require(self.stream is not None, 'Open the OTCD image with a context manager')
        entry = self.files[key]
        require(entry[4:12] == identity and number(entry, 26, 4) == 0,
                f'Wrong HFS file type or data fork for {key}')
        raw = self._extent(entry, 86, number(entry, 36, 4))
        require(sha256(raw).hexdigest() == expected, f'Wrong OTCD resource fork for {key}')
        return raw

    def application(self, installed=False):
        """Select the CD application or the separate Macintosh HD Install copy."""
        require(type(installed) is bool, 'Expected a boolean installed flag')
        if installed:
            return self._fork('installed', b'APPLOTCD', INSTALLED)
        return self._fork('disc', b'APPLOTCD', CD_SHA256)

    def graphics(self, index):
        """Read exactly one of the four graphics files under Oregon Data."""
        require(type(index) is int and index in GRAPHICS, 'Expected graphics index 1 to 4')
        return self._fork(index, b'CDDFOTCD', GRAPHICS[index])
