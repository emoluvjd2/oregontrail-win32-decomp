// Headless support for one document on the monochrome desktop. The emulated Finder
// hands the application its file. The application runs from its normal entry
// point and consumes keys through WaitNextEvent. The host never edits a fork.
package main

import (
	"encoding/binary"
	"fmt"
	"os"
	"strings"
)

var events []string
var menus = make(map[uint16]uint32)
var menuOrder []uint16
var front uint32

func desktop() {
	if len(os.Args) < 3 {
		panic("expected a document and key events")
	}
	name := os.Args[1]
	events = os.Args[2:]
	// AppParmHandle points to a launch message followed by an AppFile.
	file := unicodeToMacOrPanic(name)
	if len(file) > 31 || strings.Contains(name, "/") {
		panic("invalid document name")
	}
	args := readl(readl(0xaec))
	writew(args, 0) // appOpen
	writew(args+2, 1)
	writew(args+4, dirID("/work"))
	info := finderInfoWithoutTextHack("/work/" + name)
	copy(mem[args+6:], info[:4])
	writew(args+10, 0)
	writePstring(args+12, file)

	writew(0xbaa, 20) // menu bar height
	writew(kQDPort+20, 342)
	writew(kQDPort+22, 512)
	for id, fn := range map[uint16]func(){
		0xa81a: openHierarchical,
		0xa9f4: exitDesktop,
		0xa860: waitEvent,
		0xa971: peekEvent,
		0xa972: func() { writel(popl(), 0) }, // GetMouse
		0xa9c0: getBar,
		0xa949: getMenu,
		0xa939: func() { enableItem(true) },
		0xa93a: func() { enableItem(false) },
		0xa93e: menuShortcut,
		0xa910: func() { writel(popl(), kQDPort) }, // GetWMgrPort
		0xa9bd: getWindow,
		0xa915: showDoc,
		0xa917: func() { w := popl(); writel(readl(spptr), readl(w+152)) }, // GetWRefCon
		0xa918: func() { v, w := popl(), popl(); writel(w+152, v) },        // SetWRefCon
		0xa924: func() { writel(readl(spptr), front) },                     // FrontWindow
		0xa92d: closeWindow,
		0xa80a: tPop4RetZeroW, // GetWVariant, standard document
		0xa9be: control,
		0xa95a: func() { h := popl(); writel(readl(spptr), readl(readl(h)+36)) },        // GetCRefCon
		0xa95b: func() { v, h := popl(), popl(); writel(readl(h)+36, v) },               // SetCRefCon
		0xa95d: func() { state, h := popw(), popl(); writeb(readl(h)+17, byte(state)) }, // HiliteControl
		0xa956: killControls,
		0xa9e7: listManager,
		0xa8d8: func() { h := region(); writel(readl(spptr), h) }, // NewRgn
		0xa88b: fontInfo,
		// No audio device or screen. Ignore calls that only affect drawing.
		0xa806: func() { pop(6); writew(readl(spptr), 65536-201) },                // SndControl, notEnoughHardwareErr
		0xa98c: tPop4,                                                             // ErrorSound
		0xa887: tPop2,                                                             // TextFont
		0xa870: tPop4,                                                             // LocalToGlobal
		0xa878: tPop4,                                                             // SetOrigin
		0xa898: func() { p := popl(); copy(mem[p:], mem[kQDPort+48:kQDPort+66]) }, // GetPenState
		0xa899: tPop4,                                                             // SetPenState
		0xa89b: tPop4,                                                             // PenSize
		0xa89d: tPop4,                                                             // PenPat
		0xa89e: tNop,                                                              // PenNormal
		0xa8b0: tPop8,                                                             // FrameRoundRect
	} {
		slot := id & 0x3ff
		my_traps[tb_base+slot] = fn
		writel(kToolTable+uint32(slot)*4, executable_ftrap(0xf800|slot))
	}
	// Use QuickDraw in the ROM for point and region operations.
	table := plusDispatch(mem[romBase : romBase+romSize])
	for _, slot := range []uint32{0x7e, 0x7f, 0x80, 0xd9, 0xdc, 0xde, 0xdf, 0xe4, 0xe6, 0xe8} {
		writel(kToolTable+4*slot, table[slot])
	}
	my_traps[0x62] = func() { // PurgeSpace
		writel(d0ptr, memFree)
		writel(a0ptr, kHeapLimit-bump)
	}
}

// In mps a nonzero directory ID doubles as a working directory reference.
// Translate HOpenResFile to the Plus ROM's OpenRFPerm, keeping the caller's
// permission and the current SetResLoad policy.
func openHierarchical() {
	perm, name, id, volume := popw(), popl(), popl(), popw()
	if id != 0 {
		volume = uint16(id)
	}
	pushl(name)
	pushw(volume)
	pushw(perm)
	lineA(0xa9c4)
}

func exitDesktop() {
	if len(events) != 0 || readw(0xa60) != 0 {
		panic("early exit or Resource Manager error")
	}
	for _, file := range openPaths {
		if strings.HasPrefix(file.hostpath, "/work/") {
			panic("document still open")
		}
	}
	fmt.Println("Application closed its document and quit")
	tExitToShell()
}

func getData(typ string, id uint16) uint32 {
	pushl(0)
	pushl(binary.BigEndian.Uint32([]byte(typ)))
	pushw(id)
	tGetResource()
	return popl()
}

func getBar() {
	m := getData("MBAR", popw())
	a := readl(m)
	for i := uint32(0); i < uint32(readw(a)); i++ {
		id := readw(a + 2 + 2*i)
		menuOrder = append(menuOrder, id)
		menus[id] = getData("MENU", id)
	}
	writel(readl(spptr), newHandleFrom(getBlock(a)))
}

func getMenu() {
	id := popw()
	writel(readl(spptr), menus[id])
}

func enableItem(enabled bool) {
	item, h := popw(), popl()
	p := readl(h) + 10
	mask := uint32(1) << item
	if enabled {
		writel(p, readl(p)|mask)
	} else {
		writel(p, readl(p)&^mask)
	}
}

// A MENU starts with a 14-byte header and a Pascal title. Four bytes
// follow each item's text. The second is the command-key equivalent.
func menuShortcut() {
	key := popw()
	for _, id := range menuOrder {
		menu := readl(menus[id])
		flags := readl(menu + 10)
		if flags&1 == 0 {
			continue
		}
		p := menu + 14
		p += uint32(readb(p)) + 1
		for item := uint32(1); readb(p) != 0; item++ {
			p += uint32(readb(p)) + 1
			if flags&(1<<item) != 0 && strings.EqualFold(string(rune(readb(p+1))), string(rune(key))) {
				writel(readl(spptr), uint32(id)<<16|item)
				return
			}
			p += 4
		}
	}
	writel(readl(spptr), 0)
}

func peekEvent() {
	p := popl()
	popw()
	copy(mem[p:], make([]byte, 16))
	writew(readl(spptr), 0)
}

// KeyDown stores the physical key code and character in the message.
// Deliver one key per wait. EventAvail polls never advance the script.
func waitEvent() {
	pop(8)
	p, mask := popl(), popw()
	copy(mem[p:], make([]byte, 16))
	if len(events) == 0 || mask&8 == 0 {
		panic("no further key events")
	}
	key := events[0]
	events = events[1:]
	writew(p, 3)
	switch key {
	case "Delete":
		writel(p+2, 0x3308)
	case "Command-Q":
		writel(p+2, 0xc71)
		writew(p+14, 256)
	default:
		panic("unsupported key")
	}
	writel(p+6, readl(0x16a))
	writew(readl(spptr), 0xffff)
}

// A rectangular region is a size word and a bounding rectangle.
func region() uint32 { h := newHandleFrom(make([]byte, 10)); writew(readl(h), 10); return h }

func fontInfo() {
	p := popl()
	writew(p, 12)
	writew(p+2, 3)
	writew(p+4, 14)
	writew(p+6, 1)
}

func getWindow() {
	back, w, id := popl(), popl(), popw()
	p := readl(getData("WIND", id))
	pushl(w)
	pushl(p)
	pushl(p + 18)
	pushw(readw(p + 10))
	pushw(readw(p + 8))
	pushl(back)
	pushw(readw(p + 12))
	pushl(readl(p + 14))
	newWindow()
}

// Fill the WindowRecord, starting with the port bounds and regions.
// The window owns its title and links to the previous front window.
func newWindow() {
	ref, close := popl(), popb()
	popl()
	popw()
	visible := popb()
	title, r, w := popl(), popl(), popl()
	if w == 0 {
		writel(d0ptr, 156)
		tNewPtr()
		w = readl(a0ptr)
	}
	writel(w+16, 0)
	writew(w+20, readw(r+4)-readw(r))
	writew(w+22, readw(r+6)-readw(r+2))
	writew(w+108, 8)
	writeb(w+110, visible)
	writeb(w+112, close)
	writel(w+152, ref)
	writel(w+134, newHandleFrom(mem[title:title+uint32(readb(title))+1]))
	writel(w+24, region())
	writel(w+28, region())
	writel(w+114, region())
	writel(w+118, region())
	writel(w+122, region())
	if visible != 0 {
		writel(w+144, front)
		front = w
	}
	writel(readl(spptr), w)
}

func showDoc() {
	w := popl()
	if front != w {
		writel(w+144, front)
		front = w
	}
	writeb(w+110, 1)
}

// Link each CNTL into its window's control list.
func control() {
	w, id := popl(), popw()
	t := readl(getData("CNTL", id))
	h := newHandleFrom(make([]byte, 296))
	p := readl(h)
	writel(p, readl(w+140))
	writel(w+140, h)
	writel(p+4, w)
	copy(mem[p+8:], mem[t:t+8])
	writeb(p+16, readb(t+10))
	writew(p+18, readw(t+8))
	writel(p+36, readl(t+18))
	writel(readl(spptr), h)
}

func release(h uint32) {
	writel(a0ptr, h)
	tDisposHandle()
}

func killControls() {
	w := popl()
	for h := readl(w + 140); h != 0; h = readl(w + 140) {
		writel(w+140, readl(readl(h)))
		release(h)
	}
}

// The list retains its data bounds in the guest ListRec. Only the
// single-column, single-selection operations used here are implemented.
type selection struct {
	cells   []string
	current int
}

var lists = map[uint32]*selection{}

func listManager() {
	op := popw()
	if op == 0x44 { // LNew
		pop(8)
		port := popl()
		popw()
		size, bounds, view := popl(), popl(), popl()
		h := newHandleFrom(make([]byte, 88))
		p := readl(h)
		copy(mem[p:], mem[view:view+8])
		writel(p+8, port)
		writel(p+16, size)
		if readw(p+16) == 0 {
			writew(p+16, 16)
		}
		if readw(p+18) == 0 {
			writew(p+18, readw(p+6)-readw(p+2))
		}
		if readw(bounds+2) != 0 || readw(bounds+6) != 1 || readw(bounds) != 0 || readw(bounds+4) != 0 {
			panic("expected empty one-column list")
		}
		copy(mem[p+72:], mem[bounds:bounds+8])
		lists[h] = &selection{current: -1}
		writel(readl(spptr), h)
		return
	}
	h := popl()
	sel := lists[h]
	if sel == nil {
		panic("missing list")
	}
	switch op {
	case 8: // LAddRow
		start, n := int(popw()), int(popw())
		if start > len(sel.cells) {
			start = len(sel.cells)
		}
		tail := append([]string(nil), sel.cells[start:]...)
		sel.cells = append(append(sel.cells[:start], make([]string, n)...), tail...)
		writew(readl(h)+76, uint16(len(sel.cells)))
		writew(readl(spptr), uint16(start))
	case 0x58: // LSetCell
		row, n, p := int(popl()>>16), uint32(popw()), popl()
		sel.cells[row] = string(mem[p : p+n])
	case 0x3c: // LGetSelect
		p, next := popl(), popb()
		cell := int(readl(p) >> 16)
		if sel.current >= 0 && (cell == sel.current || (next != 0 && cell <= sel.current)) {
			writel(p, uint32(sel.current)<<16)
			writeb(readl(spptr), 1)
		} else {
			writeb(readl(spptr), 0)
		}
	case 0x5c: // LSetSelect
		row, value := int(popl()>>16), popb()
		if value != 0 && row < len(sel.cells) {
			sel.current = row
		} else {
			sel.current = -1
		}
	case 0x24: // LDelRow
		start, n := int(popw()), int(popw())
		if n == 0 {
			start = 0
			n = len(sel.cells)
		}
		sel.cells = append(sel.cells[:start], sel.cells[start+n:]...)
		sel.current = -1
		writew(readl(h)+76, uint16(len(sel.cells)))
	case 0x60: // LSize
		v, u := popw(), popw()
		p := readl(h)
		writew(p+4, readw(p)+v)
		writew(p+6, readw(p+2)+u)
	case 0x2c:
		popw() // LDoDraw
	case 0x28:
		delete(lists, h)
		release(h) // LDispose
	default:
		panic(fmt.Sprintf("List selector %x", op))
	}
}

func closeWindow() {
	w := popl()
	if w == front {
		front = readl(w + 144)
	}
	for _, offset := range []uint32{24, 28, 114, 118, 122, 134} {
		release(readl(w + offset))
	}
}
