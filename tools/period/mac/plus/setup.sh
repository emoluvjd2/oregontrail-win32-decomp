#!/usr/bin/env bash
# Set up a separate emulator once. This script never builds a game.
# Run from the checkout root in Linux with GOROOT set to Go 1.19.13.
set -euo pipefail
if [[ $# != 2 || -z $2 ]]; then
    echo 'Usage: setup.sh path/to/mps path/to/private/kit' >&2
    exit 2
fi
source=$(realpath "$1")
kit=$(realpath -m "$2")
tools=$(dirname "$(realpath "$0")")
export CGO_ENABLED=0 GOPROXY=off
go=$GOROOT/bin/go
[[ $("$go" version) == 'go version go1.19.13 linux/amd64' ]]
mkdir -p "$kit"
for runner in mps-system mps-plus mps-desktop mps-first; do
    if [[ -e $kit/$runner || -L $kit/$runner ]]; then
        echo "Choose a new directory. A runner already exists in $kit." >&2
        exit 1
    fi
done
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
cp -R "$source" "$scratch/mps"
cd "$scratch/mps"
sha256sum --check <<'EOF'
54de162e8b644d3827932dd15b19c8d0d0140c42f4958db68a5d084efa69ce4e  main.go
87b8de6690a24d3a983d133dc7e608dd80ee9a2b123dd99931478a8790c03ba8  68k.go
e6b217b163cd038d45e0edddf208c4e3cc4e01bb56b4cd0f8929bd384daf3b57  filemgrio.go
8b4ebc787c7302d6254ccbfc504e8803ce23f5337eddd6410ea18e451dc15bab  memorymgr.go
EOF
"$go" build -trimpath -buildvcs=false -o ../standard .
echo "5cb624c8654079c633546d3916f1980fe6f590e412e0fc40effbb0d7ebdc8ee5  ../standard" | sha256sum --check

# Limit guest addresses to 24 bits. The Plus examines the high byte of
# a filename pointer when deciding whether it belongs to a resource.
# MaxBlock uses the same memory limit as mps's CompactMem.
sed -i '
    /kHeapLimit  *=/s/0x3f000000/0xe00000/
    /kStackLimit  *=/s/0x3f000000/0xe00000/
    /kStackBase  *=/s/0x3fffffe0/0xffffe0/
    /kReturnAddr  *=/s/0x3fffffea/0xffffea/
    /kLowestIllegal  *=/s/0x40000000/0x1000000/
    /kMemSize  *=/s/0x40000008/0x1000008/
    /0x60:  pbWrap(tFSDispatch)/a\        os_base + 0x61: memErrWrap(tCompactMem),
    /initPuppetStrings(os.Args\[1:\])/a\        installPlus()
' main.go
sed -i -E '
    /^func (read|write)\(numbytes /a\        if numbytes == 1 { addr = plusByte(addr) }
    /^func (readb|writeb)\(addr /a\        addr = plusByte(addr)
' 68k.go
# Mark modified forks on Write, Allocate and SetEOF. Flush while
# the guest file is still open, before mps writes anything to disk.
# mps frees a file control block in a byte loop. A long write there
# would overwrite the first three bytes of the next file's catalog ID.
# The Mac can extend a file by writing beyond its logical end. Reads
# still stop at EOF. On this empty volume the unwritten gap starts clear.
sed -i '
    /^[[:space:]]*if fcbCrPs > eof {$/i\
    if isWrite && ioActCount > 0 && fcbCrPs > eof {\
        *fileBuf = append(*fileBuf, make([]byte, fcbCrPs-eof)...)\
        eof = fcbCrPs\
    }
    s/writel(fcb+i, 0)/writeb(fcb+i, 0)/
    /writePstring(fcbPtr+62, ioName) .*fcbCName$/a\        openVolumeFile(ioRefNum)
    /fcbMdRByt := readb(fcb + 4)/i\        flushFork(ioRefNum)
    /if isWrite { .*_Write/a\        writeb(fcb+4, readb(fcb+4)|0x80)
    /[*]fileBuf = append([*]fileBuf, make/i\        if ioActCount > 0 { writeb(fcb+4, readb(fcb+4)|0x80) }
    /for uint32(len([*]buf)) < ioMisc/i\        if uint32(len(*buf)) != ioMisc { writeb(fcb+4, readb(fcb+4)|0x80) }
' filemgrio.go
cp "$tools/rom.go" "$tools/catalog.go" .
"$go" build -trimpath -buildvcs=false -o ../mps-plus .

# System 7 setup needs a way to stop at the next boot phase. Isolate
# that change in its own runner, keeping the original Plus kits usable.
cp -R . ../system
(
    cd ../system
    cp "$tools/system.go" .
    sed -i '/^\s*installVolume(\&table)/a\        systemCatalog()' rom.go
    sed -i '
        /^func run68(addr uint32) {$/,/^}/ {
            /^\s*save_pc := pc/d
            /^\s*pc = addr/i\    run68Range(addr, kReturnAddr)\n    poppedReturnAddr()\n}\n\nfunc run68Range(addr, stop uint32) {\n    save_pc := pc
            s/for pc < kReturnAddr {/for pc < kReturnAddr \&\& pc != stop {/
            s/if pc != kReturnAddr {/if pc != stop {/
            /poppedReturnAddr() .*for stack tracing/d
        }
    ' 68k.go
    "$go" build -trimpath -buildvcs=false -o ../mps-system .
)

# A separate desktop can open a document instead of sending a command
# to ToolServer. Keep the MPW runner and its memory layout unchanged.
sed -i '
    s/try, "ToolServer"/try, os.Getenv("MPS_APP")/
    s/writePstring(0x910, "ToolServer")/writePstring(0x910, unicodeToMacOrPanic(os.Getenv("MPS_APP")))/
    /initPuppetStrings(os.Args/d
    /installPlus()/a\        desktop()
' main.go
# The editor and its document exceed the 24-bit heap with a full spare
# block after every allocation. Keep room for expandable handles and
# round small allocations up to a word for the 68000.
sed -i -E '
    s/total:( +)1 << \(log \+ 1\)/total: 1 << log/
    /log := logbCeil\(size\)/a\        if log < 1 { log = 1 }
' memorymgr.go
cp "$tools/desktop.go" .
"$go" build -trimpath -buildvcs=false -o ../mps-desktop .
. "$tools/first.sh"
install -m 555 ../mps-first ../mps-plus ../mps-desktop ../mps-system "$kit/"
sha256sum "$kit/mps-first" "$kit/mps-plus" "$kit/mps-desktop" "$kit/mps-system"
