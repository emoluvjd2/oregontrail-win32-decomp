#!/usr/bin/env bash
# Build the four Windows programs that run Apple's MPW tools. Run once, in
# Git Bash or WSL. Needs Go 1.18 or later and a clean copy of mps.
# No Apple software is read here, and no game is built.
set -euo pipefail
export LC_ALL=C
if [[ $# != 2 || -z $1 || -z $2 ]]; then
    echo 'Usage: setup.sh path/to/mps path/to/output/folder' >&2
    exit 2
fi
go=go
if [[ -n ${GOROOT:-} ]]; then go=$GOROOT/bin/go; fi
"$go" version || { echo 'Install Go, or set GOROOT to its folder' >&2; exit 1; }
source=$(realpath "$1")
output=$(realpath -m "$2")
here=$(dirname "$(realpath "$0")")
export CGO_ENABLED=0 GOPROXY=off GOOS=windows GOARCH=amd64
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
mkdir "$scratch/mps"
cp "$source"/* "$scratch/mps/"
cd "$scratch/mps"
sha256sum --check --quiet <<'EOF' || { echo 'Use the mps version named in the instructions' >&2; exit 1; }
54de162e8b644d3827932dd15b19c8d0d0140c42f4958db68a5d084efa69ce4e  main.go
87b8de6690a24d3a983d133dc7e608dd80ee9a2b123dd99931478a8790c03ba8  68k.go
e6b217b163cd038d45e0edddf208c4e3cc4e01bb56b4cd0f8929bd384daf3b57  filemgrio.go
9b44940efb104b639804d59b8bb3213c54ccae96899a9c6521283458068b9635  forks.go
8b4ebc787c7302d6254ccbfc504e8803ce23f5337eddd6410ea18e451dc15bab  memorymgr.go
bf13c05428e7fc902061e801227305e06f5599a0b785fa2c2761058b3bb306d0  resourcemgr.go
6726360f8ce780ea044716547efc246be7607ea056600a006e5e4916a28f5be3  sane.go
EOF

build() { "$go" build -trimpath -buildvcs=false -o "../mps-$1.exe" .; }
# Start each program from the clean source.
variant() { rm -rf "../$1"; cp -R . "../$1"; cd "../$1"; }

build runner

# Apple Link asks for the largest free block of memory as well as the total.
(
    variant link
    sed -i '/0x4c: .*tCompactMem/{p;s/0x4c/0x61/;s/_CompactMem/_MaxBlock/}' main.go
    build link
)

# Round an extended decimal constant once, in the precision it is stored in.
(
    variant nearest
    sed -i -e '173s/)/, opword\&0x3800 == 0)/g' -e '1001s/)/, toExtended bool)/g' -e '1064r /dev/stdin' sane.go <<'EOF'
	// A final extended result needs no sticky low bit for later narrowing.
	// Every 19-digit significand and every 10^n for 0 <= n <= 27 fits
	// exactly in the 64-bit significand. Round once in the requested format.
	if toExtended && !truncatedNonzero && decimalExp >= -27 && decimalExp <= 27 &&
		getFPState()&0x6060 == 0 {
		f := Float{sign, 0x403e, decimalMant}
		if decimalExp < 0 {
			return reenter2(0x0006, f, exp10(decimalExp)) // FDIVX
		}
		return reenter2(0x0004, f, exp10(decimalExp)) // FMULX
	}
EOF
    echo '4ef81f850f1f05c0cdd41f111870c7c1563b6d863b500ffa7095f07d348d7ffa  sane.go' | sha256sum --check --quiet
    build nearest
)

# The simulated Mac saves an application and can start it once.
(
    variant mac
    cp "$here"/*.go .
    # Take memory slots in the Mac's order and keep each slot's flags.
    sed -i '
        /^func tNew\(Empty\)\?Handle() int {/,/^}/s/hand := newBlock(5, false)/hand := handleSlot()/
        /^func tDisposHandle() int {/,/^}/ {
            s/freeBlock(hand)/freeSlot(hand)/
            s/^\tptr := verifyHandle(hand)/\tif alreadyFree(hand) {\n\t\treturn -111 \/\/ memWZErr\n\t}\n&/
        }
        s/readb(hand+4)/readb(flagsOf(hand))/
        s/writeb(handle+4, flags)/writeb(flagsOf(handle), flags)/
    ' memorymgr.go
    sed -i '
        s/readb(handle+4)/readb(flagsOf(handle))/
        s/writeb(handle+4,/writeb(flagsOf(handle),/
        /^func tCloseResFile/,/^}/s/tUpdateResFile()/updateResFile()/
        s/empty := \[\]byte{.*/empty := newResourceFork()/
    ' resourcemgr.go
    # Choose between running an MPW tool, removing resources and starting
    # the game.
    sed -i '
        s|^\(\s*\)// Try to launch ToolServer from each candidate|\1placeApplication()\n&|
        s|try, "ToolServer"|try, applicationName()|
        s|^\(\s*\)tsRefNum = refNum|&\n\1preloadResources()|
        s|^\(\s*\)code0 = readl(code0)|\1jumpTable := code0\n&|
        s|^\(\s*\)initPuppetStrings(os.Args\[1:\])|\1startProgram(jumpTable)|
    ' main.go
    # Keep the second half of the Finder information when a program sets
    # the first.
    sed -i '
        /We do not care for the last few bytes/,/^\t}/d
        s/os.WriteFile(path2, finfo\[:\], 0o644)/os.WriteFile(path2, finderInfo(path2, finfo), 0o644)/
    ' forks.go
    # Mark a file as changed when it is written or resized. mps frees a file
    # entry in a byte loop, where a long write reaches into the next entry.
    sed -i '
        s/writel(fcb+i, 0)/writeb(fcb+i, 0)/
        /fcbMdRByt := readb(fcb + 4)/i\	saveFileRecord(ioRefNum)
        /if isWrite { .*_Write/a\		writeb(fcb+4, readb(fcb+4)|0x80)
        /for uint32(len([*]buf)) < ioMisc/i\	if uint32(len(*buf)) != ioMisc {\n\t\twriteb(fcb+4, readb(fcb+4)|0x80)\n\t}
    ' filemgrio.go
    build mac
)

mkdir -p "$output"
for program in runner nearest link mac; do cp "../mps-$program.exe" "$output/"; done
echo "Built mps-runner, mps-nearest, mps-link and mps-mac in $output"
