// Handle slots, laid out as on a real Mac.
//
// A handle is the address of a slot, and an application saves the handles of
// its loaded resources along with its resource map. The Mac prepares slots in
// blocks and always hands out the one that was freed last. Following that rule
// from the same starting point gives the same handles.
package main

import (
	"fmt"
	"sort"
)

const (
	blockHeader24, zoneHeader24 = 8, 52  // 24-bit memory manager
	blockHeader32, zoneHeader32 = 12, 52 // 32-bit memory manager
	slotsPerBlock               = 64
	slotFlags                   = 0x8000 // unused memory for the flags of each slot
)

// A zone holds an application's memory. Only blocks that cannot move matter
// here, because they decide where the next block of slots starts.
type memoryZone struct {
	free        []uint32
	next        uint32 // start of the next fixed block
	first, last uint32
}

var zone *memoryZone

func newZone(start uint32) *memoryZone {
	z := &memoryZone{next: start + zoneHeader24, first: start}
	z.moreMasters()
	return z
}

func (z *memoryZone) fixedBlock(size uint32) uint32 {
	address := z.next + blockHeader24
	z.next = (address + size + 1) &^ 1
	return address
}

func (z *memoryZone) moreMasters() {
	block := z.fixedBlock(4 * slotsPerBlock)
	for i := uint32(0); i < slotsPerBlock; i++ {
		z.free = append(z.free, block+4*i)
	}
	z.last = z.next
}

func (z *memoryZone) take() uint32 {
	if len(z.free) == 0 {
		panic("no free handle slots")
	}
	slot := z.free[len(z.free)-1]
	z.free = z.free[:len(z.free)-1]
	return slot
}

func (z *memoryZone) owns(handle uint32) bool {
	return z != nil && handle >= z.first && handle < z.last
}

// mps keeps the lock and purge flags just after its own handles. Real slots
// have no space between them.
func flagsOf(handle uint32) uint32 {
	if zone.owns(handle) {
		return handle + slotFlags
	}
	return handle + 4
}

func useSlot(address uint32) uint32 {
	usedBlocks[address] = &block{total: 8, max: 8, size: 5, original: 5}
	writel(address, 0)
	return address
}

func handleSlot() uint32 {
	if zone != nil {
		slot := useSlot(zone.take())
		writeb(flagsOf(slot), 0)
		return slot
	}
	if mapSlot != 0 {
		slot := useSlot(mapSlot)
		mapSlot = 0
		return slot
	}
	return newBlock(5, false)
}

func freeSlot(handle uint32) {
	if zone.owns(handle) {
		delete(usedBlocks, handle)
		writel(handle, 0)
		zone.free = append(zone.free, handle)
		return
	}
	freeBlock(handle)
}

// Every open file has an entry in the system's table, in order. Count the
// files already open, so the application gets the next entry.
func otherFiles() {
	size := uint32(readw(0x3f6))
	for i := uint32(0); i < numberSetting("open files", 0); i++ {
		fcb := fcbFromRefnum(uint16(2 + i*size))
		if fcb == 0 {
			panic("too many open files")
		}
		if readl(fcb) == 0 {
			writel(fcb, 1) // in use
		}
	}
}

// System 7 gives each program a block at the high end of free memory. The
// program's zone starts there with 64 slots. Launching takes the first and
// the program's own resource map the second.
var mapSlot uint32

func placeSystem7() {
	start := numberSetting("application end", 0) - numberSetting("application memory", 0)
	mapSlot = start + zoneHeader32 + blockHeader32 + 4*(slotsPerBlock-2)
	if mapSlot < bump+0x100000 || mapSlot >= kHeapLimit {
		panic("application memory outside the emulated heap")
	}
}

// System 6 runs one program, in a zone directly above the system's own.
// The system's resource map keeps the slot it took at startup.
func placeSystem6() {
	system := numberSetting("system zone", 0)
	startup := newZone(system)
	for i := numberSetting("startup handles", 0); i > 0; i-- {
		startup.take()
	}
	old := readl(0xa50)
	resources := readl(old)
	handle := useSlot(startup.take())
	usedBlocks[handle].kind = masterPtrBlock
	usedBlocks[resources].masterPtr = handle
	writel(handle, resources)
	writel(0xa50, handle)
	writel(0xa54, handle)
	freeBlock(old)

	zone = newZone(system + numberSetting("system heap", 0))
	// Definition procedures and packages from the System file, then the
	// clipboard, take their slots before the application opens.
	for i := numberSetting("startup packages", 0); i > 0; i-- {
		emptyHandle()
	}
	scrap = newHandleFrom(nil)
	otherFiles()
}

// The System 7 layout describes the last program to save the application. The
// System 6 one describes the game, not the tools that packaged it.
func placeApplication() {
	if _, ok := setting("application end"); ok {
		placeSystem7()
	} else if _, ok := setting("system zone"); ok && applicationName() != toolServer {
		placeSystem6()
	}
}

// The game releases the version resource and then disposes of its handle as
// well. The Mac answers the second request with an error and changes nothing.
func alreadyFree(handle uint32) bool {
	return zone.owns(handle) && usedBlocks[handle] == nil
}

func emptyHandle() uint32 {
	lineA(0xa166) // NewEmptyHandle
	return readl(a0ptr)
}

func disposeHandle(handle uint32) {
	writel(a0ptr, handle)
	lineA(0xa023) // DisposHandle
}

// On opening an application the Mac loads the resources marked for it, in the
// order of their data. A locked one stays at the bottom of the zone.
func preloadResources() {
	if zone == nil {
		return
	}
	address := readl(readl(0xa50))
	type item struct{ kind, entry uint32 }
	var items []item
	for _, list := range resMapEntries(address) {
		for _, entry := range list[1:] {
			if readb(entry+4)&resPreload != 0 {
				items = append(items, item{list[0], entry})
			}
		}
	}
	place := func(i int) uint32 { return readl(items[i].entry+4) & 0xffffff }
	sort.SliceStable(items, func(i, j int) bool { return place(i) < place(j) })
	from, until := numberSetting("hold from resource", 0), numberSetting("hold until resource", 0)
	var held uint32
	for i, each := range items {
		switch uint32(i + 1) {
		case from:
			held = emptyHandle()
		case until:
			disposeHandle(held)
		}
		handle := resToHand(address, each.kind, each.entry, true)
		if readb(each.entry+4)&resLocked != 0 {
			zone.fixedBlock(uint32(len(getBlock(readl(handle)))))
		}
	}
	if from != 0 && until > uint32(len(items)) {
		panic(fmt.Sprintf("only %d resources load at startup", len(items)))
	}
}
