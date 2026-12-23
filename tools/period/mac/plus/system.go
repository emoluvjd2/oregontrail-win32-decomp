// Run the System 7.0.1 catalog extension with the Plus ROM.
package main

import (
	"crypto/sha256"
	"encoding/binary"
	"fmt"
	"os"
)

// The system software is supplied separately. This runner knows the
// resource and boot entry points for one particular System file.
func systemResource(file []byte, kind string, id uint16) []byte {
	word := func(offset int) int { return int(binary.BigEndian.Uint16(file[offset:])) }
	long := func(offset int) int { return int(binary.BigEndian.Uint32(file[offset:])) }
	resourceMap := long(4)
	types := resourceMap + word(resourceMap+24)
	for i := 0; i <= word(types); i++ {
		item := types + 2 + 8*i
		if string(file[item:item+4]) != kind {
			continue
		}
		refs := types + word(item+6)
		for j := 0; j <= word(item+4); j++ {
			pos := refs + 12*j
			if word(pos) == int(id) {
				start := long(0) + (long(pos+4) & 0xffffff)
				return file[start+4 : start+4+long(start)]
			}
		}
	}
	panic("missing System resource")
}

func systemCatalog() {
	file, err := os.ReadFile("/System.rsrc")
	if err != nil || fmt.Sprintf("%x", sha256.Sum256(file)) != "eac4b098e279be523570013a84bef621d5e11e4a4386341d2a261a52470bb55e" {
		panic("expected the B1-7.0.1 System resource fork")
	}
	var saved [64]byte
	copy(saved[:], mem[regs:])
	flags := get_ccr()
	defer func() { copy(mem[regs:], saved[:]); set_ccr(flags) }()
	load := func(data []byte) uint32 {
		p, _ := pushzero((uint32(len(data)) + 1) &^ 1)
		copy(mem[p:], data)
		return p
	}

	// Decompress lpch 31 with the System file's own dcmp 2.
	boot := load(systemResource(file, "boot", 2))
	packed := load(systemResource(file, "lpch", 31))
	size := readl(packed + 8)
	patch, _ := pushzero((size + 1) &^ 1)
	unpack := load(systemResource(file, "dcmp", readw(packed+12)))
	pushl(packed + uint32(readw(packed+4)))
	pushl(patch)
	pushl(packed)
	run68(unpack + uint32(readw(unpack+2)))
	if fmt.Sprintf("%x", sha256.Sum256(mem[patch:patch+size])) != "ca1d318ed250d3e135853c37d6c32e71282b02b8c650dfb210009d8f8234bbe4" {
		panic("failed to decompress the System catalog code")
	}

	// The installation tables describe five ROM families. Locate
	// the Plus, then let boot 2 build its ROM and routine tables.
	run68Range(boot+0xec8, boot+0xee2)
	model := uint32(readw(d3ptr + 2))
	if model >= 5 {
		panic("unknown System ROM")
	}
	count := uint32(readw(patch + 2))
	table, _ := pushzero(32 + 8*count)
	a5 := table + 16
	writew(a5-10, uint16(model))
	writel(a5ptr, a5)
	writel(d5ptr, count-1)
	desc, _ := pushzero(28)
	writew(desc, 31)
	writel(desc+6, patch+4)
	run68Range(boot+0x10e0, boot+0x1216)

	// Only CMSetUp is needed. The remaining low memory vectors
	// and traps still belong to the MPW host.
	const vector = 0x770 // CMSetUp
	cursor := readl(desc + 6)
	var index, mask uint32
	for {
		// Each group starts with a 24-bit machine mask. Entries
		// give a relative routine index and a trap or vector number.
		mask = readl(cursor) >> 8
		cursor += 3
		for readb(cursor) != 0xfe {
			step := uint32(readb(cursor))
			cursor++
			if step == 0xff {
				step = uint32(readw(cursor))
				cursor += 2
				if step == 0 {
					panic("no CMSetUp in System")
				}
			}
			index += step
			key := readw(cursor)
			cursor += 2
			if key != vector || mask&(1<<model) == 0 || mask&0x7fffe0 != 0 {
				continue
			}
			entry := a5 + 4 + 8*index

			catalogRoutine(boot, a5, entry, vector)
			return
		}
		cursor++
	}
}

func catalogRoutine(boot, a5, entry, vector uint32) {
	// Resolve the selected entry and its dependencies in RAM.
	const capacity = 4096
	start := newBlock(capacity, false)
	writel(a5-4, start)
	install := func(pass uint32) {
		writel(d0ptr, vector)
		writel(d1ptr, 0)
		writel(a0ptr, entry)
		writel(a1ptr, boot+pass)
		run68Range(boot+0x12e2, boot+0x12ee)
	}
	install(0x130a)

	if readl(a5-4) > start+capacity {
		panic("catalog code too large")
	}
	// The 68000 has no instruction cache. Use the System's no-op
	// cache callback and leave the debugger breakpoints disabled.
	cacheSync, breakpoints := readl(0x6f4), readl(0x922)
	writel(0x6f4, boot+0xd4a)
	writel(0x922, 0xfffefffe)
	install(0x151c)
	writel(0x6f4, cacheSync)
	writel(0x922, breakpoints)
	if readl(vector) < start || readl(vector) >= readl(a5-4) {
		panic("CMSetUp outside loaded code")
	}

}
