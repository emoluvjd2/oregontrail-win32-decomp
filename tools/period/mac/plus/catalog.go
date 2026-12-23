// Give the Plus File Manager a writable HFS volume backed by mps.
// Each writable fork gets a catalog entry on open. The system handles
// file creation, name lookup, record layout and the changes to file data.
// mps supplies the storage for B-tree entries and file blocks.
package main

import (
	"encoding/binary"
	"os"
	"strconv"
)

const (
	sectorSize      = 512
	fileSystemStack = 0xbe000 // unused space between ExpandMem and mps's trap table
)

type volumeCache struct {
	ref                       uint16
	key, entry, parent, block uint32
	sector                    []byte
	updated, dirty, written   bool
}

var volume *volumeCache
var createFile, flushFile uint32 // File Manager trap addresses
var catalog = make(map[string][]byte)

// Use mps's normal host dispatch for HFS storage services. The other
// vectors point directly into the verified revision 3 firmware.
func installVolume(table *[768]uint32) {
	if clock := os.Getenv("MPS_TIME"); clock != "" {
		seconds, err := strconv.ParseUint(clock, 10, 32)
		if err != nil {
			panic("invalid Macintosh clock")
		}
		writel(0x20c, uint32(seconds))
	}
	// Reserve the last file control block for the volume catalog.
	catalogRef := readw(kFCBTable) - readw(0x3f6)
	writel(fcbFromRefnum(catalogRef), 4) // HFS catalog ID
	writew(kVCB+166, catalogRef)
	writew(kVCB+72, 1) // online
	writel(kVCB+28, sectorSize)
	writel(kVCB+38, 16) // first user file ID
	writew(0x360, 0)    // empty File Manager queue
	writel(0x362, 0)
	writel(0x366, 0)
	writew(0x376, 0) // HFSFlags and SysCRefCnt
	writel(0x36a, fileSystemStack)
	writel(0x386, fileSystemStack+4) // no other mounted volumes
	writel(0x3e6, 0)                 // no external file system
	writel(0x770, romBase+0x65a6)    // CMSetUp
	writel(0x790, romBase+0x5358)    // RFNCall
	for addr, handler := range map[uint32]func(){
		0x700: flushCache,
		0x704: getVolumeBlock,
		0x70c: releaseVolumeBlock,
		0x738: flushCatalog,
		0x740: insertCatalog,
		0x748: lookupCatalog,
		0x74c: updateCatalog,
		0x78c: findFile,
	} {
		slot := uint16((addr - kOSTable) / 4)
		if my_traps[slot] != nil {
			panic("HFS vector already in use")
		}
		my_traps[slot] = handler
		writel(addr, executable_ftrap(0xf000|slot))
	}
	createFile, flushFile = table[512+0x08], table[512+0x45]
}

func hfsSuccess() {
	writel(d0ptr, 0)
	n, z, v, c = false, true, false, false
}

// mps has already resolved the volume and parent directory. Enter
// FndFilName with the last component, just after volume selection.
func findFile() {
	pb := readl(a0ptr)
	name := readl(pb + 18)
	writel(a2ptr, kVCB)
	writel(a4ptr, name+1)
	writel(d2ptr, uint32(readb(name)))
	writel(d6ptr, readl(pb+48))
	writel(d7ptr, 0)
	run68(romBase + 0x49ca)
}

// An HFS leaf contains the key (rounded up to a whole word) followed
// by the file record. Copy both from CMCreateCN's own buffers.
func insertCatalog() {
	key, record := readl(a0ptr), readl(a1ptr)
	size := (uint32(readb(key)) + 2) &^ 1
	if volume.entry != 0 || size < 8 || size > 38 || readw(d1ptr+2) != 102 {
		panic("invalid catalog insertion")
	}
	volume.entry = volume.key + size
	copy(mem[volume.key:], mem[key:key+size])
	copy(mem[volume.entry:], mem[record:record+102])
	hfsSuccess()
}

func lookupCatalog() {
	fcb := fcbFromRefnum(volume.ref)
	key := readl(a0ptr)
	if readl(key+2) != readl(fcb+58) {
		panic("unexpected HFS directory")
	}
	if readb(key+6) == 0 {
		// mps supplies the parent directory, already resolved by ID.
		writel(a1ptr, volume.parent)
	} else if volume.entry == 0 || readPstring(key+6) != readPstring(volume.key+6) {
		writel(d0ptr, 0x20) // BTnotFound
		n, z, v, c = false, false, false, false
		return
	} else {
		writel(a0ptr, volume.key)
		writel(a1ptr, volume.entry)
	}
	hfsSuccess()
}

// The ROM updates the leaf in place. There is no separate B-tree file
// to serialize on the host filesystem.
func updateCatalog() {
	volume.updated = true
	hfsSuccess()
}

func flushCatalog() {
	if !volume.updated {
		panic("HFS catalog was not updated")
	}
	hfsSuccess()
}

func getVolumeBlock() {
	ref := readw(d0ptr + 2)
	offset := uint64(readl(d2ptr)) * sectorSize
	if ref != volume.ref || volume.sector != nil {
		panic("unexpected HFS block request")
	}
	buf := *openBuffers[ref]
	if offset >= uint64(len(buf)) {
		panic("HFS block beyond end of file")
	}
	volume.sector = buf[offset:]
	if len(volume.sector) > sectorSize {
		volume.sector = volume.sector[:sectorSize]
	}
	copy(mem[volume.block:], volume.sector)
	writel(a0ptr, volume.block)
	hfsSuccess()
}

func releaseVolumeBlock() {
	if readl(a0ptr) != volume.block || volume.sector == nil {
		panic("invalid HFS block release")
	}
	volume.dirty = readl(d1ptr)&4 != 0
	hfsSuccess()
}

func flushCache() {
	if volume.dirty {
		copy(volume.sector, mem[volume.block:volume.block+sectorSize])
		volume.dirty = false
		volume.written = true
	}
	hfsSuccess()
}

// A synchronous call uses one parameter block, a catalog leaf, a
// directory record and a sector buffer. The ROM has its own HFS stack.
func callFileManager(ref uint16, create bool) {
	fcb := fcbFromRefnum(ref)
	path := openPaths[ref].hostpath
	var saved [64]byte
	copy(saved[:], mem[regs:])
	flags := get_ccr()
	pb, _ := pushzero(1024)
	volume = &volumeCache{ref: ref, key: pb + 128, parent: pb + 288, block: pb + 512}
	writeb(volume.parent, 1) // directory
	writel(volume.parent+6, readl(fcb+58))
	writel(a0ptr, pb)
	if create {
		writel(pb+18, fcb+62)
		writel(pb+48, readl(fcb+58))
		writel(d1ptr, 0xa208) // synchronous HCreate
		run68(createFile)
	} else {
		if catalog[path] == nil {
			panic("HFS file has no catalog record")
		}
		copy(mem[volume.key:], catalog[path])
		volume.entry = volume.key + ((uint32(readb(volume.key)) + 2) &^ 1)
		dataSize, info := dataForkSizeFinderInfo(path, false)
		copy(mem[volume.entry+4:], info[:])
		// Some hosts preserve both FInfo and FXInfo. mps reads
		// the standard 16 bytes. Carry over extended fields if present.
		if whichFormat(path) == kFileExchange {
			finder := platPathJoin(platPathDir(path), "FINDER.DAT", platPathBase(path))
			if fields, err := os.ReadFile(finder); err == nil && len(fields) == 32 {
				copy(mem[volume.entry+56:], fields[16:])
			}
		}
		writel(volume.entry+26, dataSize)
		size := uint32(len(*openBuffers[ref]))
		writel(fcb+8, size)
		writel(fcb+12, (size+511)&^511)
		writew(pb+24, ref)
		writel(d1ptr, 0xa045) // synchronous FlushFile
		run68(flushFile)
		if openPaths[ref].isRsrc && size >= 128 && !volume.written {
			panic("File Manager skipped resource fork flush")
		}
	}
	if readw(pb+16) != 0 || readl(spptr) != pb || !volume.updated || volume.dirty || volume.entry == 0 {
		panic("HFS File Manager call failed")
	}
	catalog[path] = append([]byte(nil), mem[volume.key:volume.entry+102]...)
	writel(fcb, readl(volume.entry+20))
	volume = nil
	copy(mem[regs:], saved[:])
	set_ccr(flags)
}

// mps starts a fresh volume with each MPW invocation. Import files
// lazily, sharing a single catalog ID between both forks of a file.
func openVolumeFile(ref uint16) {
	if createFile == 0 || readb(fcbFromRefnum(ref)+4)&1 == 0 {
		return
	}
	path := openPaths[ref].hostpath
	if leaf := catalog[path]; leaf != nil {
		entry := (int(leaf[0]) + 2) &^ 1
		writel(fcbFromRefnum(ref), binary.BigEndian.Uint32(leaf[entry+20:]))
	} else {
		callFileManager(ref, true)
	}
}

func flushFork(ref uint16) {
	if flushFile != 0 && readb(fcbFromRefnum(ref)+4)&0x80 != 0 {
		callFileManager(ref, false)
	}
}
