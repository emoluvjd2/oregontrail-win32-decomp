// Start diskette 1.0 for the first time and type the owner's name.
//
// The rebuilt game runs from its normal entry point. It opens its own dialog,
// checks each key and saves the registration. These routines stand in for the
// parts of System 6 it calls on the way, with the memory each one uses.
// Nothing is drawn. The program stops when the dialog has closed.
package main

import (
	"bytes"
	"fmt"
	"os"
)

var scrap, desktopRegion, dialog, dialogEdit uint32
var hiddenItems = make(map[int]bool)
var confirmed bool

const (
	dialogKind     = 2
	dialogSize     = 170
	portSize       = 108
	screenWidth    = 512
	screenHeight   = 342
	buttonItem     = 4
	radioItem      = 6
	staticTextItem = 8
	editTextItem   = 16
	pictureItem    = 64
)

const toolServer = "ToolServer"

func applicationName() string {
	if name := os.Getenv("MPS_APP"); name != "" {
		return name
	}
	return toolServer
}

// Launching releases the jump table once it has been copied.
func startApplication(jumpTable uint32) {
	pushl(jumpTable)
	lineA(0xa9a3) // ReleaseResource
	writePstring(0x910, unicodeToMacOrPanic(applicationName()))
	writel(readl(readl(0xaec)), 0) // no documents to open
	for trap, routine := range map[uint16]func(){
		0x027: hideItem,
		0x06e: startQuickDraw,
		0x08c: textWidth,
		0x0d8: func() { writel(readl(spptr), newRegion()) }, // NewRgn
		0x0d9: func() { disposeHandle(popl()) },             // DisposRgn
		0x0df: tPop8,                                        // RectRgn
		0x0e2: func() { popl(); writew(readl(spptr), 0x100) }, // EmptyRgn, the dialog is on the screen
		0x0e6: func() { popl(); popl(); popl() },            // DiffRgn
		0x112: startWindows,
		0x115: tPop4, // ShowWindow
		0x130: func() { newHandleFrom(make([]byte, 102)) }, // InitMenus, an empty menu list
		0x17b: tPop4,                                       // InitDialogs
		0x17c: openDialog,
		0x183: tPop4, // DisposDialog. The registration is already saved.
		0x189: finishRegistration,
		0x191: runDialog,
		0x1cb: editText,
		0x1cc: func() { newHandleFrom(nil) }, // TEInit, an empty clipboard
		0x1dc: typeCharacter,
		0x1fa: func() { disposeHandle(scrap); writel(d0ptr, 0) }, // UnloadScrap
	} {
		my_traps[tb_base+trap] = routine
		writel(kToolTable+4*uint32(trap), executable_ftrap(0xf800|trap))
	}
	my_traps[0x00] = pbWrap(openFile)
	writel(kOSTable, executable_ftrap(0xf000))
	my_traps[0x36] = func() { zone.moreMasters() }
	writel(kOSTable+4*0x36, executable_ftrap(0xf036))
}

// A name that starts with a period is a device driver, on no volume. The
// game looks for one while it starts and continues without it.
func openFile(pb uint32) int {
	if name := readPstring(readl(pb + 18)); len(name) > 0 && name[0] == '.' {
		return -43 // fnfErr
	}
	return tOpenDF(pb)
}

func newRegion() uint32 { return newHandleFrom(make([]byte, 10)) }

func startQuickDraw() {
	globals := popl()
	writel(readl(a5ptr), globals)
	writel(globals, kQDPort)
	const screenBounds = 116 // below the current port
	writew(globals-screenBounds+4, screenHeight)
	writew(globals-screenBounds+6, screenWidth)
}

// The Window Manager's port cannot move. Its two regions, the desktop's shape
// and the space for drawing windows make four handles.
func startWindows() {
	zone.fixedBlock(portSize)
	newRegion()
	newRegion()
	desktopRegion = newRegion()
	writel(0x9ee, desktopRegion) // GrayRgn
	newRegion()
}

func resource(kind string, id uint16) uint32 {
	pushl(0)
	pushl(uint32(kind[0])<<24 | uint32(kind[1])<<16 | uint32(kind[2])<<8 | uint32(kind[3]))
	pushw(id)
	lineA(0xa9a0) // GetResource
	handle := popl()
	if handle == 0 {
		panic(fmt.Sprintf("missing %s %d", kind, id))
	}
	return handle
}

// Build the dialog's window, its text editor and one handle for each item.
func openDialog() {
	popl() // in front of the other windows
	popl() // no storage supplied
	template := resource("DLOG", popw())
	items := resource("DITL", readw(readl(template)+18))
	items = newHandleFrom(getBlock(readl(items)))

	writel(d0ptr, dialogSize)
	lineA(0xa11e) // NewPtr
	dialog = readl(a0ptr)
	copy(mem[dialog:], make([]byte, dialogSize))
	bounds := readl(template)
	writew(dialog+20, readw(bounds+4)-readw(bounds))
	writew(dialog+22, readw(bounds+6)-readw(bounds+2))
	writew(dialog+108, dialogKind)
	writel(dialog+134, newHandleFrom(getBlock(readl(template))[20:21])) // title
	// Visible and clipping regions belong to the port. The others describe
	// the frame, the contents and the part to redraw.
	for _, field := range []uint32{24, 28, 114, 118, 122} {
		writel(dialog+field, newRegion())
	}
	writel(dialog+156, items)

	dialogEdit = newHandleFrom(make([]byte, 104))
	writel(dialog+160, dialogEdit)
	text := newHandleFrom(nil)
	newHandleFrom(make([]byte, 28)) // line starts and styles
	disposeHandle(text)             // the items supply the text

	list := readl(items)
	buttons, focused := false, false
	for i, item := 0, list+2; i <= int(readw(list)); i, item = i+1, ditlNext(item) {
		content := append([]byte(nil), mem[item+14:item+14+uint32(readb(item+13))]...)
		var handle uint32
		switch kind := readb(item+12) & 0x7f; {
		case kind >= buttonItem && kind <= radioItem:
			handle = newHandleFrom(append(make([]byte, 40), content...))
			if !buttons {
				newHandleFrom(nil) // the procedure that draws every button
				buttons = true
			}
		case kind == staticTextItem || kind == editTextItem:
			handle = newHandleFrom(content)
			if kind == editTextItem && !focused {
				focused = true
				writel(readl(dialogEdit)+62, handle)
				writew(dialog+164, uint16(i))
			}
		case kind == pictureItem:
			handle = resource("PICT", uint16(content[0])<<8|uint16(content[1]))
		case kind == 0: // an area the game draws itself
			continue
		default:
			panic(fmt.Sprintf("unsupported dialog item %d", kind))
		}
		writel(item, handle)
	}
	if !focused {
		panic("missing edit field")
	}
	writel(readl(spptr), dialog)
}

func hideItem() {
	hiddenItems[int(popw())] = true
	popl()
}

// The game checks that a name fits its field. The original name did, so a
// narrow font gives the same answer without the Mac's own.
func textWidth() {
	const width = 6
	text := popl()
	writew(readl(spptr), width*uint16(readb(text)))
}

func editText() {
	popl()
	writel(readl(spptr), readl(readl(dialogEdit)+62))
}

func typeCharacter() {
	popl()
	character := byte(popw())
	edit := readl(dialogEdit)
	handle := readl(edit + 62)
	text := append(getBlock(readl(handle)), character)
	setHandleBlock(handle, text)
	for _, field := range []uint32{32, 34, 60} { // selection and length
		writew(edit+field, uint16(len(text)))
	}
}

// Send each key to the game's own filter, then click its first button that is
// still visible. The name comes from the private build inputs.
func runDialog() {
	result, filter := popl(), popl()
	keys, err := os.ReadFile(os.Getenv("MAC_FILES") + string(os.PathSeparator) + "keys")
	keys = bytes.TrimSuffix(keys, []byte{'\n'})
	if err != nil || len(keys) == 0 || len(keys) > 31 {
		panic("invalid owner name")
	}
	event, stack := pushzero(16)
	for _, key := range keys {
		const keyDown = 3
		writew(event, keyDown)
		writel(event+2, uint32(key))
		pushb(0)
		pushl(dialog)
		pushl(event)
		pushl(result)
		run68(filter)
		if popb() == 0 {
			panic("the game did not accept a key")
		}
	}
	writel(spptr, stack)
	if !bytes.Equal(keys, getBlock(readl(readl(readl(dialogEdit)+62)))) {
		panic("the name was not entered")
	}
	list := readl(readl(dialog + 156))
	for i, item := 1, list+2; i <= int(readw(list))+1; i, item = i+1, ditlNext(item) {
		if readb(item+12) == buttonItem && !hiddenItems[i] {
			writew(result, uint16(i))
			confirmed = true
			return
		}
	}
	panic("no visible button")
}

// The game prepares its next alert once the registration is complete.
func finishRegistration() {
	if !confirmed || readw(0xa60) != 0 {
		panic("the registration was not saved")
	}
	pushw(tsRefNum)
	lineA(0xa99a) // CloseResFile
	fmt.Println("Registered the application")
	os.Exit(0)
}
