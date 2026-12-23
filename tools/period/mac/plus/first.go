// Run the 1.0 personalization dialog on a monochrome Plus. This guest
// implements only the startup services needed by that dialog.
// The application and the ROM Resource Manager own the application file.
package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"os"
)

func guestInput(path string) []byte {
	data, err := os.ReadFile(path)
	if err != nil {
		panic(err)
	}
	return data
}

// During MountVol the extents overflow and catalog B-trees need file
// control blocks. FindFCB in the Plus ROM reserves each entry and returns
// its reference number in D1. mps supplies storage for both trees.
func mountTrees() {
	saved := readRegs()
	for id := uint32(3); id <= 4; id++ {
		run68(romBase + 0x33c0) // FindFCB
		if readl(d0ptr) != 0 {
			panic("no free HFS file control block")
		}
		ref := readw(d1ptr + 2)
		fcb := fcbFromRefnum(ref)
		if readl(fcb) != 0xffffffff {
			panic("FindFCB did not reserve the entry")
		}
		writel(fcb, id)
		writel(fcb+20, kVCB)
		writew(kVCB+164+2*(id-3), ref) // vcbXTRef, vcbCTRef
	}
	for i, value := range saved {
		writel(regs+4*uint32(i), value)
	}
}

// Use the Plus allocator in the four megabytes below the ROM. mps keeps
// its own stack and bookkeeping outside that bank. MaxApplZone must use
// the ROM too, so the game can grow its heap before loading the dialog.
func bootZones() {
	saved := readRegs()
	table := plusDispatch(mem[romBase : romBase+romSize])
	for _, slot := range []uint32{
		0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f, 0x20, 0x21,
		0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2a, 0x2b,
		0x36, 0x57, 0x40, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d,
		0x61, 0x62, 0x63, 0x66, 0x69, 0x6a,
	} {
		if addr := table[512+slot]; addr != 0 {
			writel(kOSTable+4*slot, addr)
		}
	}
	for _, slot := range []uint32{
		0x196, 0x1fa, 0x1fb, 0x1fc, // resource zone and clipboard
		0x19c, 0x19d, 0x19e, 0x19f, 0x1a0, 0x1a1, 0x1a2, 0x1bc, // resource lookup
	} {
		if addr := table[slot]; addr != 0 {
			writel(kToolTable+4*slot, addr)
		}
	}

	writew(0x326, 0)              // MMDefFlags
	writew(0x28e, 0x7f00)         // ROM85
	writew(0x15a, 0x0608)         // SysVersion
	writeb(0x12f, 0)              // CPUFlag, 68000
	writel(0x108, romBase)        // MemTop
	writel(0x10c, romBase-0x5c00) // BufPtr, below screen and sound buffers
	writew(0xa58, 0xffff)         // SysMap is negative until System is open
	writel(0xa54, 0)              // SysMapHndl
	run68(romBase + 0x962)        // initialize system zone from ROM template
	run68(romBase + 0x13404)      // allocate ROM resource map
	run68(romBase + 0x1345a)      // load map and master pointers

	boot := guestInput("/boot")
	if len(boot) != 1024 || string(boot[:2]) != "LK" || binary.BigEndian.Uint16(boot[6:]) <= 0x14 {
		panic("unsupported startup boot blocks")
	}
	size := binary.BigEndian.Uint32(boot[0x86:]) // system heap size on a 512K or larger machine
	writel(a0ptr, readl(0x2a6)+size)             // SysZone + requested size
	lineA(0xa057)                                // SetApplBase
	writel(0x118, readl(0x2a6))                  // keep system zone current while loading System
	for i, value := range saved {
		writel(regs+4*uint32(i), value)
	}
}

// The startup floppy includes resources for many models. Follow Apple's
// Installer Script to find the package, patch and control resources visible
// under the minimal Plus installation. Only the guest's in-memory System
// map is filtered. Other services use the full startup System file.
func selectSystem() {
	handle := readl(0xa54)
	if tsRefNum != 0 || handle == 0 || handle != readl(0xa50) {
		panic("expected only the System file at startup")
	}
	p := readl(handle)
	system := dumpMap(mem[p:])
	if system.mRefNum != readw(0xa58) || system.mNext != 0 {
		panic("unexpected System resource map")
	}

	script := guestInput("/installer.rsrc")
	word, long := binary.BigEndian.Uint16, binary.BigEndian.Uint32
	type resource struct {
		tag uint32
		id  uint16
	}
	selected := make(map[resource]bool)
	categories := make(map[uint32]bool)
	for _, tag := range []string{"PACK", "proc", "ptch", "PTCH", "CDEF", "WDEF"} {
		categories[long([]byte(tag))] = true
	}
	fileName := func(id uint16) string {
		file := extractRes(script, "infs", int16(id))
		if len(file) < 15 || len(file) < 15+int(file[14]) {
			panic("invalid Installer file reference")
		}
		return string(file[15 : 15+int(file[14])])
	}

	// Each inpk contains a padded Pascal name, a count and six-byte
	// references to other packages or installation actions.
	var visit func(int16, int)
	visit = func(id int16, depth int) {
		if depth > 10 {
			panic("recursive Installer package")
		}
		pkg := extractRes(script, "inpk", id)
		start := (12 + int(pkg[10])) &^ 1
		count := int(word(pkg[start:]))
		if len(pkg) != start+2+6*count {
			panic("invalid Installer package length")
		}
		for i := 0; i < count; i++ {
			ref := pkg[start+2+6*i:]
			child := int16(word(ref[4:]))
			switch string(ref[:4]) {
			case "inpk":
				visit(child, depth+1)
			case "inra":
				item := extractRes(script, "inra", child)
				tag := long(item[8:])
				if !categories[tag] || fileName(word(item[4:])) != "Blessed:System" {
					continue
				}
				// Only direct copies retaining the original ID are supported.
				flags := word(item[2:])
				if fileName(word(item[6:])) != "System Startup:System Folder:System" ||
					word(item[12:]) != word(item[14:]) || (flags != 0x6002 && flags != 0x2022) {
					panic("unsupported System installation action")
				}
				selected[resource{tag, word(item[12:])}] = true
			}
		}
	}

	found := 0
	for _, entry := range dumpMap(script[long(script[4:]):]).list {
		if entry.tType != long([]byte("inpk")) {
			continue
		}
		pkg := extractRes(script, "inpk", int16(entry.rID))
		if string(pkg[11:11+int(pkg[10])]) == "Minimal software for Macintosh Plus\r" {
			visit(int16(entry.rID), 0)
			found++
		}
	}
	if found != 1 {
		panic("expected one minimal Plus installation")
	}
	all := system.list
	system.list = nil
	for _, r := range all {
		key := resource{r.tType, r.rID}
		if categories[r.tType] && !selected[key] {
			continue
		}
		delete(selected, key)
		system.list = append(system.list, r)
	}
	if len(selected) != 0 {
		panic("missing System resources")
	}
	flat := mkMap(system)
	if len(flat) > int(system.mapSize) {
		panic("System map too large")
	}
	copy(mem[p:], flat)
}

var pattern, systemPatch uint32
var font []byte

func systemResource(kind string, id uint16) uint32 {
	h := getData(kind, id)
	if h == 0 || readl(h)&0xffffff == 0 {
		panic("missing System patch")
	}
	return h
}

// System 6.0.8 installs additional trap handlers from its patch resources.
// Use their entry tables and displacements. Only the package-related fields
// in the expanded low-memory record are needed during InitAllPacks.
func startZone() {
	selectSystem()
	system := guestInput("/font.rsrc")
	pattern = newHandleFrom(extractRes(system, "PAT ", 16))
	systemPatch = systemResource("ptch", 0)
	plusPatch := systemResource("PTCH", 117)
	dispatch := readl(systemResource("ptch", 43)) & 0xffffff
	if readw(dispatch+0x9f4) != 0x303c || readw(dispatch+0x9f6) != 0xa9e6 || readb(dispatch+0x9e0) != 0x70 {
		panic("unexpected InitAllPacks installer")
	}
	writel(d0ptr, 0x26+4)
	lineA(0xa71e) // NewPtrSysClear
	aux := readl(a0ptr)
	writel(readl(0x2b6)+0x110, aux)
	writel(d0ptr, uint32(readb(dispatch+0x9e1)))
	lineA(0xa71e)
	writel(aux+0x26, readl(a0ptr))

	// PTCH 117 installs two handle-state routines with PC-relative LEA,
	// MOVEQ of the OS trap number and SetTrapAddress.
	for _, offset := range []uint32{0x461c, 0x4624} {
		p := (readl(plusPatch) & 0xffffff) + offset
		if readw(p-4) != 0x41fa || readb(p) != 0x70 || readw(p+2) != 0xa247 {
			panic("unexpected handle-state installer")
		}
		writel(kOSTable+4*uint32(readb(p+1)), p-2+uint32(int16(readw(p-2))))
	}
	saved := readRegs()
	run68(romBase + 0xfe92) // SetApplBase continuation, rebuilding the application zone
	for i, value := range saved {
		writel(regs+4*uint32(i), value)
	}

	// ptch 43 requests two proc resources and chains to the previous
	// InitAllPacks handler. The ROM requests the installed PACK entries.
	table := plusDispatch(mem[romBase : romBase+romSize])
	writel(kToolTable+4*0x1e5, table[0x1e5]) // InitPack
	writel(readl(aux+0x26)+0x1a, table[0x1e6])
	relative := dispatch + 0xa10
	writel(kToolTable+4*0x1e6, relative+uint32(int16(readw(relative))))
	lineA(0xa9e6)

	// Start with an empty clipboard. ZeroScrap allocates the handle.
	writel(0x960, 0)      // ScrapSize
	writel(0x964, 0)      // ScrapHandle
	writel(0x968, 0xffff) // ScrapCount = 0, ScrapState = -1
	writel(0x96c, 0x970)  // ScrapName
	writePstring(0x970, "Clipboard File")
	pushl(0)
	lineA(0xa9fc)
	if popl() != 0 || readl(0x964) == 0 {
		panic("clipboard initialization failed")
	}
}

// Install the patched TextEdit routines and ROM control services. TENew
// allocates the edit record and callback. NewControl loads the button CDEF.
func installDialog(table [768]uint32) {
	p := readl(systemPatch) & 0xffffff
	base := p + 0x46a2
	for j := base; ; j += 4 {
		if j >= p+0x4712 {
			panic("unterminated TextEdit routine table")
		}
		dst, offset := readw(j), int16(readw(j+2))
		if dst == 0 && offset == 0 {
			break
		}
		writel(readl(0x2b6)+uint32(dst), base+uint32(offset))
	}
	if readw(p+0x4660) != 0xa9d2 {
		panic("TENew missing")
	}
	writel(kToolTable+4*0x1d2, p+readl(p+0x465c)) // TENew
	writel(kToolTable+4*0x1cd, p+0xf0)            // TEDispose
	my_traps[tb_base+0xb5] = func() {
		// The dialog needs only the default Roman script.
		switch popl() {
		case 0x82020006:
			popw()
			writew(readl(spptr), 0)
		case 0x8404000c:
			popl()
			writel(readl(spptr), 0)
		default:
			panic("unexpected ScriptUtil selector")
		}
	}
	writel(kToolTable+4*0xb5, executable_ftrap(0xf8b5))
	for _, slot := range []uint32{0x154, 0x157, 0x158, 0x15f, 0x7a, 0x7b} {
		writel(kToolTable+4*slot, table[slot])
	}
}

// Install the desktop without a document. Run the game through its
// ordinary entry point on return. Traps that only paint pixels can discard
// their arguments, while layout, measurement and input still affect the form.
func application() {
	panelTraps()
	my_traps[0] = pbWrap(func(pb uint32) int {
		name := readPstring(readl(pb + 18))
		if len(name) > 0 && name[0] == '.' {
			return -43 // no peripheral drivers
		}
		return tOpenDF(pb)
	})
	for id, fn := range map[uint16]func(){
		0xa885: tPop8, // DrawText
		0xa886: widthText,
		0xa88c: stringWidth,
		0xa891: tPop4, // LineTo
		0xa893: tPop4, // MoveTo
		0xa89c: tPop2, // PenMode
		0xa8a1: tPop4, // FrameRect
		0xa8a2: tPop4, // PaintRect
		0xa8a3: tPop4, // EraseRect
		0xa8a5: tPop8, // FillRect
		0xa8b0: frame,
		0xa8b2: tPop8,                       // EraseRoundRect
		0xa8b3: tPop8,                       // InvertRoundRect
		0xa8b7: tPop4,                       // FrameOval
		0xa8b8: tPop4,                       // PaintOval
		0xa8da: func() { recording = true }, // OpenRgn
		0xa8db: endShape,
		0xa913: newWindow,
		0xa92a: tPop4, // ValidRect
		0xa9b8: func() {
			if popw() != 16 {
				panic("unexpected pattern")
			}
			writel(readl(spptr), pattern)
		},
		0xa827: hideDialogItem,
		0xa9cb: textHandle,
		0xa9dc: typeKey,
		0xa97c: openDialog,
		0xa991: modal,
		0xa989: finish,
	} {
		slot := id & 0x3ff
		my_traps[tb_base+slot] = fn
		writel(kToolTable+uint32(slot)*4, executable_ftrap(0xf800|slot))
	}
	writel(0x824, kStackLimit) // ScrnBase, display memory outside guest heap
	writew(0x106, 64)          // ScreenRow for 512 monochrome pixels
	table := plusDispatch(mem[romBase : romBase+romSize])
	for _, slot := range []uint32{
		0x33, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c, // bitmap and math
		0x6e, 0x6f, 0x79, 0x96, 0x97, 0x9b, 0x9e, // ports and pens
		0xa8, 0xa9, 0xaa, 0xad, 0xae, 0xd8, 0xe2, // rectangles and regions
		0x112, 0x130, 0x134, 0x17b, 0x17d, // windows, menus and dialogs
		0x1cc, 0x1e1, 0x1e3, // TextEdit and handle copies
	} {
		writel(kToolTable+4*slot, table[slot])
	}
	installDialog(table)
	writel(readl(readl(0xaec)), 0) // appOpen with no files
}

// Only the bounding rectangle is needed to position the form.
var recording bool
var shape uint64

func frame() {
	popl() // corner dimensions
	r := popl()
	if recording {
		shape = readd(r)
	}
}

func endShape() {
	if !recording {
		panic("no open region")
	}
	recording = false
	h := popl()
	writew(readl(h), 10)
	writed(readl(h)+2, shape)
}

func widthText() {
	count, first, source := popw(), popw(), popl()
	width(source+uint32(first), int(count))
}

func stringWidth() {
	p := popl()
	width(p+1, int(readb(p)))
}

// The filter checks how much room remains on the line. The low byte
// of each offset/width entry gives the character's advance in pixels.
func width(p uint32, count int) {
	if font == nil {
		sys := guestInput("/font.rsrc")
		assoc := extractRes(sys, "FOND", 0)
		if len(assoc) == 60 {
			font = extractRes(sys, "FONT", 12)
		} else {
			if binary.BigEndian.Uint32(assoc[60:]) != 12<<16 {
				panic("expected 12 point system font")
			}
			font = extractRes(sys, "NFNT", int16(binary.BigEndian.Uint16(assoc[64:])))
		}
	}
	first, last := int(binary.BigEndian.Uint16(font[2:])), int(binary.BigEndian.Uint16(font[4:]))
	base := 16 + 2*int(binary.BigEndian.Uint16(font[16:]))
	var w uint16
	for _, ch := range mem[p&0xffffff:][:count] {
		if int(ch) < first || int(ch) > last {
			panic("unsupported character")
		}
		w += uint16(font[base+2*(int(ch)-first)+1])
	}
	writew(readl(spptr), w)
}

var edit uint32
var hidden = make(map[int]bool)
var buttonHit bool

func hideDialogItem() {
	n := popw()
	if popl() != front {
		panic("expected front dialog")
	}
	hidden[int(n)] = true
}

// GetNewDialog uses the ROM for construction. Bind the first enabled
// editText item to the dialog's TextEdit record for keyboard focus.
func openDialog() {
	table := plusDispatch(mem[romBase : romBase+romSize])
	run68(table[0x17c])
	d := readl(readl(spptr))
	items := readl(readl(d + 156))
	edit = readl(d + 160)
	for i, item := 0, items+2; i <= int(readw(items)); i, item = i+1, ditlNext(item) {
		if readb(item+12) == 16 {
			writel(readl(edit)+62, readl(item)) // hText
			writew(d+164, uint16(i))            // editField
			return
		}
	}
	panic("missing edit field")
}

func textHandle() {
	if popl() != edit {
		panic("unexpected TextEdit handle")
	}
	writel(readl(spptr), readl(readl(edit)+62))
}

// Only insertion at the end of the line is supported. TextEdit tracks
// the insertion point with a zero-length selection.
func typeKey() {
	if popl() != edit {
		panic("unexpected TextEdit handle")
	}
	ch := byte(popw())
	p := readl(edit)
	h := readl(p + 62)
	b := getBlock(readl(h))
	if len(b) != int(readw(p+60)) || len(b) != int(readw(p+32)) || len(b) != int(readw(p+34)) {
		panic("expected insertion at end of line")
	}
	b = append(b, ch)
	setHandleBlock(h, b)
	for _, offset := range []uint32{32, 34, 60} { // selStart, selEnd, teLength
		writew(readl(edit)+offset, uint16(len(b)))
	}
}

// Drive the game's modal filter with one keyDown per character. Never
// print the contents of the form. Only accept a click inside a visible,
// enabled button in the application's own dialog item list.
func modal() {
	result, filter := popl(), popl()
	keys := guestInput("/keys")
	if len(keys) < 2 || len(keys) > 32 || keys[len(keys)-1] != '\n' {
		panic("invalid keyboard input")
	}
	keys = bytes.TrimSuffix(keys, []byte{'\n'})
	ev, sp := pushzero(16)
	send := func(kind uint16) bool {
		writew(ev, kind)
		pushb(0)
		pushl(front)
		pushl(ev)
		pushl(result)
		run68(filter)
		handled := popb() != 0
		if readl(spptr) != ev {
			panic("unexpected modal stack")
		}
		return handled
	}
	for _, c := range keys {
		writel(ev+2, uint32(c))
		if c < 32 || c > 126 || !send(3) {
			panic("key not consumed")
		}
	}
	if !bytes.Equal(keys, getBlock(readl(readl(readl(edit)+62)))) {
		panic("TextEdit mismatch")
	}
	const x, y = 196, 180 // click the confirmation button
	writel(ev+2, 0)
	writel(ev+10, y<<16|x)
	if send(1) {
		panic("click intercepted")
	}
	writel(spptr, sp)
	items := readl(readl(front + 156))
	for i, p := 1, items+2; i <= int(readw(items))+1; i, p = i+1, ditlNext(p) {
		if !hidden[i] && readb(p+12) == 4 && readw(p+4) <= y && y < readw(p+8) && readw(p+6) <= x && x < readw(p+10) {
			buttonHit = true
			writew(result, uint16(i))
			return
		}
	}
	panic("no button at click location")
}

// CouldAlert follows the return from Personalize. Close the application
// through the ROM before the title and the main event loop.
func finish() {
	if !buttonHit || popw() != 1000 || readw(0xa60) != 0 {
		panic("unexpected dialog close")
	}
	pushw(tsRefNum)
	lineA(0xa99a) // CloseResFile
	if _, ok := openPaths[tsRefNum]; ok || readw(0xa60) != 0 {
		panic("application close failed")
	}
	fmt.Println("Stopped after form disposal, application closed")
	tExitToShell()
}
