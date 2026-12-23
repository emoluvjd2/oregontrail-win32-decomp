// Resource Manager support for Elliot Nunn's mps. This is emulator setup,
// independent of the MPW tools and the files an application builds.
package main

import (
	"crypto/sha256"
	"encoding/binary"
	"fmt"
	"os"
)

// mps has a gap between the A5 world and the CPU registers.
const romBase = 0x60000
const romSize = 128 * 1024

// The Plus stores flags in the high byte of a master pointer. mps keeps
// them just beyond it. Let byte operations in the firmware use that slot.
// A longword read still returns an address the emulated CPU can use.
func plusByte(addr uint32) uint32 {
	if pc >= romBase && pc < romBase+romSize && addr >= kHeap && addr < bump {
		if block := usedBlocks[addr]; block != nil && block.kind == masterPtrBlock {
			return addr + 4
		}
	}
	return addr
}

// Read the Plus startup table, with 512 Toolbox entries followed by
// 256 operating system entries. Distances are measured in words.
func plusDispatch(rom []byte) [768]uint32 {
	const trapDispatchTable = 0x7e58
	data := rom[trapDispatchTable:]
	var table [768]uint32
	var offset int
	for i := range table {
		code := data[0]
		data = data[1:]
		switch {
		case code == 0x80:
			continue // No service at this number.
		case code == 0xff:
			offset = int(binary.BigEndian.Uint32(data))
			data = data[4:]
		case code > 0x80:
			offset += 2 * int(code&0x7f)
		default:
			words := int(code)<<8 | int(data[0])
			data = data[1:]
			offset += int(int16(2 * words))
		}
		if offset < 0 || offset >= romSize {
			panic("invalid Macintosh Plus trap table")
		}
		table[i] = romBase + uint32(offset)
	}
	return table
}

// Install the file, map and resource editing calls after ToolServer starts.
// mps still supplies the allocator, resource lookup and tool
// loading. In particular its ToolServer console depends on its code loader.
func installPlus() {
	rom, err := os.ReadFile("/rom.bin")
	const plusV3 = "dd908e2b65772a6b1f0c859c24e9a0d3dcde17b1c6a24f4abd8955846d7895e7"
	if err != nil || fmt.Sprintf("%x", sha256.Sum256(rom)) != plusV3 {
		panic("expected Macintosh Plus revision 3 firmware")
	}
	copy(mem[romBase:], rom)
	writel(0x2ae, romBase)
	writel(0xaf2, 0)            // ResErrProc
	writel(0xb06, readl(0xa54)) // mps supplies a single system map
	for p := uint32(0xb80); p < 0xba6; p++ {
		writeb(p, 0) // start with an empty Resource Manager cache
	}

	table := plusDispatch(rom)
	installVolume(&table)
	// SuperLoad, CmpFrm, NewMap and CheckLoad occupy the last few
	// slots of the OS dispatch table. Resource operations call them
	// indirectly through low memory.
	for slot := uint32(0xf9); slot <= 0xfc; slot++ {
		writel(kOSTable+4*slot, table[512+slot])
	}
	for _, slot := range []uint32{
		0x192, 0x194, // DetachResource, CurResFile
		0x197, 0x198, 0x199, 0x19a, 0x19b, // Open, Use, Update, Close, SetResLoad
		0x1a3, 0x1a4, 0x1a5, // ReleaseResource, HomeResFile, SizeRsrc
		0x1a6, 0x1a7, 0x1a8, 0x1a9, // Get and set attributes and resource info
		0x1aa, 0x1ab, 0x1ad, // ChangedResource, AddResource, RmveResource
		0x1af, 0x1b0, 0x1b1, // ResError, WriteResource, CreateResFile
		0x1c4, 0x1c5, // OpenRFPerm, RsrcMapEntry
		0x1f6, 0x1f7, // GetResFileAttrs, SetResFileAttrs
	} {
		writel(kToolTable+4*slot, table[slot])
	}
}
