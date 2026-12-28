// Edit resource files the way the Macintosh Resource Manager does.
//
// mps rebuilds the whole file whenever it saves one. A Mac keeps the file and
// changes it in place, so the order of names, types and data records the
// history of an application. These routines follow the Mac's rules for placing
// each change. mps still finds and loads resources and supplies the memory.
package main

import (
	"bytes"
	"encoding/binary"
	"os"
	"sort"
)

const (
	mapChanged = 0x20 // the map in memory differs from the file
	mapCompact = 0x40 // the data has gaps to close on the next save
	mapLocked  = 0x80

	fileHeaderSize  = 256 // 16 bytes in use, the rest left to the File Manager
	mapHeaderSize   = 28
	typeEntrySize   = 8
	resourceSize    = 12
	resourceErr     = -192
	addErr          = -194
	removeErr       = -196
	protectedErr    = -198
	lockedErr       = -199
	masterRsrcFlag  = 0x20
)

// A resource map as it is stored. The first 16 bytes repeat the start of the
// file. The next file and the file reference are only meaningful in memory,
// but the Mac saves them with the rest.
type resourceMap struct {
	dataStart, mapStart, dataSize, mapSize uint32
	next                                   uint32
	file                                   uint16
	flags, unused                          byte
	types                                  []resourceType
	names                                  []byte
}

type resourceType struct {
	tag  uint32
	list []resourceEntry
}

type resourceEntry struct {
	id, name uint16 // the name is an offset, or 0xffff
	flags    byte
	offset   uint32 // from dataStart, 24 bits
	handle   uint32
}

func readMap(data []byte) *resourceMap {
	long, word := binary.BigEndian.Uint32, binary.BigEndian.Uint16
	m := &resourceMap{long(data), long(data[4:]), long(data[8:]), long(data[12:]),
		long(data[16:]), word(data[20:]), data[22], data[23], nil, nil}
	types := data[word(data[24:]):]
	for i := 0; i < int(word(types)+1); i++ {
		entry := types[2+typeEntrySize*i:]
		t := resourceType{tag: long(entry)}
		for j := 0; j <= int(word(entry[4:])); j++ {
			r := types[int(word(entry[6:]))+resourceSize*j:]
			t.list = append(t.list, resourceEntry{word(r), word(r[2:]), r[4], long(r[4:]) & 0xffffff, long(r[8:])})
		}
		m.types = append(m.types, t)
	}
	m.names = append([]byte(nil), data[word(data[26:]):m.mapSize]...)
	return m
}

func (m *resourceMap) bytes() []byte {
	var out bytes.Buffer
	put := func(values ...interface{}) {
		for _, v := range values {
			binary.Write(&out, binary.BigEndian, v)
		}
	}
	lists := 2 + typeEntrySize*len(m.types)
	names := mapHeaderSize + lists
	for _, t := range m.types {
		names += resourceSize * len(t.list)
	}
	put(m.dataStart, m.mapStart, m.dataSize, m.mapSize, m.next, m.file, m.flags, m.unused)
	put(uint16(mapHeaderSize), uint16(names), uint16(len(m.types)-1))
	for _, t := range m.types {
		put(t.tag, uint16(len(t.list)-1), uint16(lists))
		lists += resourceSize * len(t.list)
	}
	for _, t := range m.types {
		for _, r := range t.list {
			put(r.id, r.name, uint32(r.flags)<<24|r.offset, r.handle)
		}
	}
	return append(out.Bytes(), m.names...)
}

// An open resource file: its map in guest memory and the bytes of its fork.
type resourceFile struct {
	*resourceMap
	handle uint32
	fork   *[]byte
}

func openMap(address uint32) *resourceFile {
	m := readMap(mem[address:])
	return &resourceFile{m, usedBlocks[address].masterPtr, openBuffers[m.file]}
}

func (f *resourceFile) store() { setHandleBlock(f.handle, f.bytes()) }

func (f *resourceFile) find(handle uint32) (*resourceType, *resourceEntry) {
	for i := range f.types {
		for j := range f.types[i].list {
			if f.types[i].list[j].handle == handle {
				return &f.types[i], &f.types[i].list[j]
			}
		}
	}
	return nil, nil
}

func fileWith(handle uint32) (*resourceFile, *resourceType, *resourceEntry) {
	if handle != 0 {
		if address, _, _, ok := lookupResHandle(handle); ok {
			f := openMap(address)
			t, r := f.find(handle)
			return f, t, r
		}
	}
	return nil, nil, nil
}

// The file ends after its data or its map, whichever comes last.
func (f *resourceFile) end() uint32 {
	data, resources := f.dataStart+f.dataSize, f.mapStart+f.mapSize
	if data > resources {
		return data
	}
	return resources
}

func (f *resourceFile) resize() {
	size := int(f.end())
	if size > len(*f.fork) {
		*f.fork = append(*f.fork, make([]byte, size-len(*f.fork))...)
	}
	*f.fork = (*f.fork)[:size]
	fcb := fcbFromRefnum(f.file)
	writeb(fcb+4, readb(fcb+4)|0x80) // changed since it was opened
}

// Bytes a resource can occupy before the next one, the map or the end.
func (f *resourceFile) room(r *resourceEntry) uint32 {
	limit := f.end() - f.dataStart
	if m := f.mapStart - f.dataStart; f.mapStart >= f.dataStart && m >= r.offset {
		limit = m
	}
	for _, t := range f.types {
		for _, other := range t.list {
			if other.offset > r.offset && other.offset < limit {
				limit = other.offset
			}
		}
	}
	return limit - r.offset
}

// New data goes at the very end, past the map. Saving closes the gap.
func (f *resourceFile) moveToEnd(r *resourceEntry) {
	r.offset = f.end() - f.dataStart
	f.dataSize = r.offset + 4 + uint32(len(getBlock(readl(r.handle))))
	f.flags |= mapChanged | mapCompact
	f.resize()
}

func (f *resourceFile) saved(r *resourceEntry) []byte {
	data := (*f.fork)[f.dataStart+r.offset:]
	return data[:4+binary.BigEndian.Uint32(data)]
}

func record(r *resourceEntry) []byte {
	var data []byte
	if readl(r.handle) != 0 {
		data = getBlock(readl(r.handle))
	}
	out := make([]byte, 4, 4+len(data))
	binary.BigEndian.PutUint32(out, uint32(len(data)))
	return append(out, data...)
}

func (f *resourceFile) write(r *resourceEntry) {
	copy((*f.fork)[f.dataStart+r.offset:], record(r))
	r.flags &^= resChanged
}

func (f *resourceFile) addName(r *resourceEntry, name macstring) {
	r.name = 0xffff
	if len(name) == 0 {
		return
	}
	r.name = uint16(len(f.names))
	f.names = append(append(f.names, byte(len(name))), name...)
	f.mapSize += uint32(len(name)) + 1
}

func (f *resourceFile) removeName(r *resourceEntry) {
	if r.name == 0xffff {
		return
	}
	at := r.name
	size := uint16(f.names[at]) + 1
	f.names = append(f.names[:at:at], f.names[at+size:]...)
	f.mapSize -= uint32(size)
	for _, t := range f.types {
		for i := range t.list {
			if n := t.list[i].name; n != 0xffff && n > at {
				t.list[i].name -= size
			}
		}
	}
	r.name = 0xffff
}

// Save the changed resources, closing any gaps in order of position. The map
// follows the data, exactly as it stands in memory. Only the first 16 bytes
// of the file header are written.
func (f *resourceFile) save() {
	f.resize()
	var order []*resourceEntry
	for _, t := range f.types {
		for i := range t.list {
			order = append(order, &t.list[i])
		}
	}
	sort.SliceStable(order, func(i, j int) bool { return order[i].offset < order[j].offset })
	if f.flags&mapCompact != 0 && len(order) > 0 {
		var data []byte
		for _, r := range order {
			next := record
			if r.flags&resChanged == 0 {
				next = f.saved
			}
			item := next(r)
			r.offset = uint32(len(data))
			r.flags &^= resChanged
			data = append(data, item...)
		}
		copy((*f.fork)[f.dataStart:], data)
		f.dataSize = uint32(len(data))
	} else {
		for _, r := range order {
			if r.flags&resChanged != 0 {
				f.write(r)
			}
		}
	}
	f.flags &^= mapChanged | mapCompact
	f.mapStart = f.dataStart + f.dataSize
	f.resize()
	image := f.bytes()
	copy((*f.fork)[f.mapStart:], image)
	copy(*f.fork, image[:16])
	f.store()
}

func updateResFile() {
	address, ok := lookupMapRefnum(popw())
	if !ok {
		setResError(-193)
		return
	}
	f := openMap(address)
	if f.flags&mapLocked != 0 {
		setResError(lockedErr)
		return
	}
	if f.flags&mapChanged != 0 {
		f.save()
	}
	setResError(0)
}

func addResource() {
	name, id, tag, handle := popl(), popw(), popl(), popl()
	if _, _, r := fileWith(handle); handle == 0 || r != nil {
		setResError(addErr)
		return
	}
	f := openMap(currentResMaps(true)[0])
	at := -1
	for i := range f.types {
		if f.types[i].tag == tag {
			at = i
		}
	}
	if at < 0 {
		at = len(f.types)
		f.types = append(f.types, resourceType{tag: tag})
		f.mapSize += typeEntrySize
	}
	t := &f.types[at]
	t.list = append(t.list, resourceEntry{id: id, flags: resChanged, handle: handle})
	f.mapSize += resourceSize
	r := &t.list[len(t.list)-1]
	var text macstring
	if name != 0 {
		text = readPstring(name)
	}
	f.addName(r, text)
	writeb(flagsOf(handle), readb(flagsOf(handle))|masterRsrcFlag)
	f.moveToEnd(r)
	f.store()
	setResError(0)
}

func changedResource() {
	f, _, r := fileWith(popl())
	if r == nil {
		setResError(resourceErr)
		return
	}
	if r.flags&resProtected != 0 {
		setResError(protectedErr)
		return
	}
	r.flags |= resChanged
	if uint32(len(record(r))) > f.room(r) {
		f.moveToEnd(r)
	}
	f.flags |= mapChanged
	f.resize()
	f.store()
	setResError(0)
}

func writeResource() {
	f, _, r := fileWith(popl())
	if r == nil {
		setResError(resourceErr)
		return
	}
	if r.flags&resChanged != 0 && f.flags&mapLocked == 0 {
		f.write(r)
		f.store()
	}
	setResError(0)
}

func removeResource() {
	handle := popl()
	f, t, r := fileWith(handle)
	if r == nil || r.flags&resProtected != 0 || f.file != readw(0xa5a) {
		setResError(removeErr)
		return
	}
	writeb(flagsOf(handle), readb(flagsOf(handle))&^masterRsrcFlag)
	f.removeName(r)
	for i := range t.list {
		if t.list[i].handle == handle {
			t.list = append(t.list[:i], t.list[i+1:]...)
			break
		}
	}
	f.mapSize -= resourceSize
	if len(t.list) == 0 {
		for i := range f.types {
			if f.types[i].tag == t.tag {
				f.types = append(f.types[:i], f.types[i+1:]...)
				break
			}
		}
		f.mapSize -= typeEntrySize
	}
	f.flags |= mapChanged | mapCompact
	f.resize()
	f.store()
	setResError(0)
}

func setResInfo() {
	name, id, handle := popl(), popw(), popl()
	f, _, r := fileWith(handle)
	if r == nil {
		setResError(resourceErr)
		return
	}
	if r.flags&resProtected != 0 {
		setResError(protectedErr)
		return
	}
	if name != 0 {
		f.removeName(r)
		f.addName(r, readPstring(name))
		f.resize()
	}
	r.id = id
	f.flags |= mapChanged
	f.store()
	setResError(0)
}

func setResAttrs() {
	flags, handle := popw(), popl()
	f, _, r := fileWith(handle)
	if r == nil {
		setResError(resourceErr)
		return
	}
	r.flags = byte(flags)
	f.flags |= mapChanged
	f.store()
	setResError(0)
}

// The offset of a resource's entry from the start of its map.
func mapEntry() {
	address, _, entry, ok := lookupResHandle(popl())
	if !ok {
		writel(readl(spptr), 0)
		setResError(resourceErr)
		return
	}
	writel(readl(spptr), entry-address)
	setResError(0)
}

// A new resource file holds a header and a map without any types. Nothing
// writes the space between them. On a Mac it keeps what its disk buffer
// held before.
func newResourceFork() []byte {
	fork := make([]byte, fileHeaderSize)
	empty := &resourceMap{dataStart: fileHeaderSize, mapStart: fileHeaderSize, mapSize: mapHeaderSize + 2}
	image := empty.bytes()
	copy(fork, image[:16])
	if name, ok := setting("reused file"); ok {
		old, err := os.ReadFile(name)
		start := int(numberSetting("reused offset", 0))
		if err != nil || len(old) < start+fileHeaderSize {
			panic("missing reused block in " + name)
		}
		copy(fork[16:], old[start+16:start+fileHeaderSize])
	}
	return append(fork, image...)
}

// On closing a changed resource file, the Mac's File Manager keeps a copy of
// its directory entry in the header, to help recover a damaged disk. The name
// and the start of the entry fill 32 bytes. The complete Finder information,
// the date and the length follow.
func saveFileRecord(ref uint16) {
	fcb := fcbFromRefnum(ref)
	path, fork := openPaths[ref], *openBuffers[ref]
	if !path.isRsrc || readb(fcb+4)&0x80 == 0 || len(fork) < fileHeaderSize {
		return
	}
	info := make([]byte, 32)
	short := finderInfoWithoutTextHack(path.hostpath)
	copy(info, short[:])
	if whichFormat(path.hostpath) == kFileExchange {
		finder := platPathJoin(platPathDir(path.hostpath), "FINDER.DAT", platPathBase(path.hostpath))
		if data, err := os.ReadFile(finder); err == nil && len(data) == len(info) {
			info = data
		}
	}
	name := readPstring(fcb + 62)
	entry := append([]byte{byte(len(name))}, name...)
	if len(entry)%2 != 0 {
		entry = append(entry, ' ')
	}
	const fileEntry = 2
	entry = append(append(entry, fileEntry, 0, 0, 0), info[:16]...)

	area := fork[48:126]
	for i := range area {
		area[i] = 0
	}
	copy(area[:32], entry)
	copy(area[34:], info)
	copy(area[66:], mem[0x20c:0x210]) // the clock
	binary.BigEndian.PutUint32(area[74:], uint32(len(fork)))
}

func installResources() {
	setClock()
	for trap, routine := range map[uint16]func(){
		0x199: updateResFile, 0x1a7: setResAttrs, 0x1a9: setResInfo,
		0x1aa: changedResource, 0x1ab: addResource, 0x1ad: removeResource,
		0x1b0: writeResource, 0x1c5: mapEntry,
	} {
		my_traps[tb_base+trap] = routine
		writel(kToolTable+4*uint32(trap), executable_ftrap(0xf800|trap))
	}
}

// A program can change the first half of a file's Finder information. Keep
// the second half, with the comment and folder fields, if the file has one.
func finderInfo(path string, first [16]byte) []byte {
	info := first[:]
	if old, err := os.ReadFile(path); err == nil && len(old) == 32 {
		info = append(info, old[16:]...)
	}
	return info
}
