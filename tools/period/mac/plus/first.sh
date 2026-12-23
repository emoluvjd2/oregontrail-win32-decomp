#!/usr/bin/env bash
# Sourced by setup.sh after building mps-desktop. Give first launch its
# own copy of the emulator so neither the MPW tools nor the editor see
# changes to the memory map, launch sequence or operating system.
(
    cp -R . ../first
    cd ../first
    cp "$tools/first.go" .

    # Reserve the low 4 MiB for Plus RAM and map the ROM immediately
    # above it. Move mps work areas up by 8 MiB. The Plus has 512
    # Toolbox trap slots at $C00, ending where its system heap starts.
    sed -i '
        /kToolTable  *=/s/0xe00/0xc00/
        /kA5World  *=/,/kHeap  *=/s/= 0x/= 0x800000 + 0x/
    ' main.go
    sed -i 's/const romBase = 0x60000/const romBase = 0x400000/' rom.go
    sed -i '
        s/fileSystemStack = 0xbe000/fileSystemStack = 0x8be000/
        /Reserve the last file control block/,/writew(kVCB+166, catalogRef)/c\    mountTrees()
    ' catalog.go

    # A 68000 on the Plus ignores the top byte for memory access. The
    # Memory Manager uses that byte for flags in relocatable pointers.
    # Keep those flags in the registers until the CPU addresses memory.
    sed -i -E '
        s/regs  = 0x80000/regs  = 0x880000/
        s/for pc < kReturnAddr/for pc\&0xffffff < kReturnAddr/
        /^func (read|write)[bldw]?\(.*addr uint32/a\    addr \&= 0xffffff
        /^func (readPstring|writePstring)\(addr uint32/a\    addr \&= 0xffffff
        /^func run68\(addr uint32\) \{/i\var guestDepth int
        /^func run68\(addr uint32\) \{/a\
            guestDepth++\
            if guestDepth > 128 { panic("nested traps") }\
            defer func() { guestDepth-- }()
    ' 68k.go
    sed -i 's/mem\[ioBuffer:/mem[ioBuffer\&0xffffff:/' filemgrio.go
    # Share the desktop traps without sending a document to the game.
    sed -i '
        /title, r, w := popl()/a\        title \&= 0xffffff
        /writew(0xbaa, 20)/i\    panelTraps()\n}\n\nfunc panelTraps() {
    ' desktop.go

    # Between SysZone and the ROM the Plus owns the heap. The low
    # nibble of the block header counts padding, and the 24-bit length
    # includes that padding and the eight-byte header. Keep the mps
    # allocation table for blocks in the emulator's private heap.
    sed -i '
        s/src := readl(a0ptr)/src := readl(a0ptr)\&0xffffff/
        s/dest := readl(a1ptr)/dest := readl(a1ptr)\&0xffffff/
        /^func getBlock(ptr uint32)/a\
            if addr := ptr\&0xffffff; addr >= readl(0x2a6) \&\& addr < romBase {\
                size := (readl(addr-8)\&0xffffff) - 8 - uint32(readb(addr-8)\&15)\
                return append([]byte{}, mem[addr:addr+size]...)\
            }
        /^func setHandleBlock(/,/^}/s/tSetHandleSize()/lineA(0xa024)/
        s/copy(mem\[readl(handle):/copy(mem[readl(handle)\&0xffffff:/
    ' memorymgr.go
    sed -i '
        s/copy(mem\[readl(handle):/copy(mem[readl(handle)\&0xffffff:/
        /writeb(handle+4, readb(handle+4)|0x20)/c\
            if handle >= readl(0x2a6) \&\& handle < romBase {\
                writeb(handle, readb(handle)|0x20)\
            } else {\
                writeb(handle+4, readb(handle+4)|0x20)\
            }
    ' resourcemgr.go

    # SetFInfo updates the complete 16-byte FInfo and leaves any
    # extended Finder information following it in the sidecar intact.
    sed -i '
        /\/\/ We do not care for the last few bytes/,/^\s*}/d
        /os.WriteFile(path2, finfo\[:\], 0o644)/c\
            f, err := os.OpenFile(path2, os.O_WRONLY|os.O_CREATE, 0o644)\
            if err != nil { panic(err) }\
            if _, err = f.Write(finfo[:]); err != nil { panic(err) }\
            if err = f.Close(); err != nil { panic(err) }
    ' forks.go

    # Open the System file on the mounted volume before launching the
    # application. Release CODE 0 after copying its jump table. Lock
    # subsequent segments so the ROM cannot move running code.
    sed -i '
        /^\s*installPlus()/d
        /^\s*desktop()/d
        /os.WriteFile(platPathJoin(systemFolder, "System.rdump")/c\
            systemBytes, e := os.ReadFile("/font.rsrc")\
            if e != nil { panic(e) }\
            forks := platPathJoin(systemFolder, "RESOURCE.FRK")\
            if e = os.MkdirAll(forks, 0755); e != nil { panic(e) }\
            if e = os.WriteFile(platPathJoin(forks, "System"), systemBytes, 0644); e != nil { panic(e) }
        /writePstring(0xad8, "System")/i\
            installPlus()\
            bootZones()
        /Strategies to find an MPW/i\        startZone()
        /code0 = readl(code0)/i\        code0Handle := code0
        s/code0 = readl(code0)/code0 = readl(code0)\&0xffffff/
        /run68(kA5World/i\
            pushl(code0Handle)\
            lineA(0xa9a3) // ReleaseResource\
            application()
        /segPtr := readl(popl())/c\
            segHandle := popl()\
            writel(a0ptr, segHandle)\
            lineA(0xa029) // HLock\
            segPtr := readl(segHandle)\&0xffffff
    ' main.go
    "$GOROOT/bin/gofmt" -w 68k.go main.go filemgrio.go forks.go memorymgr.go resourcemgr.go catalog.go desktop.go rom.go first.go
    "$go" build -trimpath -buildvcs=false -o ../mps-first .
)
