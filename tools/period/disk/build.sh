#!/usr/bin/env bash
# Build the 68K diskette game objects, CODE and CDEF resources with Apple tools.
# Run at the repository root in Git Bash.
set -euo pipefail
export LC_ALL=C
umask 077
emulated=0
if [[ ${1:-} == --emulated ]]; then emulated=1; shift; fi
state_file=
if [[ ${1:-} == --state ]]; then state_file=${2:?Missing settings for the simulated Mac}; shift 2; fi
if [[ $# != 7 || -z $4 || -z $5 ]]; then
    echo 'Expected MPW_KIT, MPW_LIBS, MPW_CONTROLS, MPW_LINK_KIT, prepared inputs, output directory and edition' >&2
    exit 2
fi
source tools/period/mac/mpw.sh
if (( emulated )); then source tools/period/mac/emulated.sh; fi
kit=$(host "$1")
libs=$(host "$2")
controls=$(host "$3")
link=$(host "$4")
assets=$(host "$5")
output=$(host "$6")
if [[ -n $state_file ]]; then use_state "$state_file"; fi
tools=$PWD/tools/period/mac
disk=$PWD/tools/period/disk
cdsrc=$PWD/src/otmac
early=$PWD/src/otmac10
src=$PWD/src/otmac12
later=1
case "$7" in
    mac10)
        src=$early
        later=0
        # Only the 1.0 application omits the CODE and CDEF resource names.
        link_name_options=(-rn) ;;
    mac12|mac13) ;;
    *) echo "Unknown edition $7" >&2; exit 2 ;;
esac
mkdir -p "$output"
out=$(mktemp -d "$output/mpw-XXXXXXXX")
echo "Building $7 in $out"
make_guest
mkdir -p "$guest"/{MPW/{RESOURCE.FRK,FINDER.DAT,Headers/FINDER.DAT},work/{FINDER.DAT,RESOURCE.FRK},tmp}
cd "$guest"
chmod 755 . MPW MPW/{RESOURCE.FRK,FINDER.DAT,Headers,Headers/FINDER.DAT}
install_simulator
if (( emulated )); then start_recording; fi
tool "$kit" ToolServer APPLMPSX
tool "$kit" C 'MPSTMPS '
tool "$kit" Asm 'MPSTMPS '
tool "$link" Link 'MPSTMPS '
tool "$link" Lib 'MPSTMPS '
for lib in CRuntime310 CInterface310 Runtime310 Interface310 Runtime323 Interface323; do
    install -m 444 "$libs/$lib.o" work/
    finder "work/FINDER.DAT/$lib.o" 'OBJ MPS !!!!!!!!'
done

install -m 444 "$cdsrc/unpack_tables.h" MPW/Headers/
finder MPW/Headers/FINDER.DAT/unpack_tables.h 'TEXTMPS !!!!!!!!'
install -m 444 "$kit"/*.h MPW/Headers/
for header in "$kit"/*.h; do
    finder "MPW/Headers/FINDER.DAT/${header##*/}" 'TEXTMPS !!!!!!!!'
done
load_assets "$7" "$cdsrc"/{controls.c,button_faces.h} "$src"/{about.c,startup_data.h}
if [[ $later == 1 ]]; then
    # Each of the three dialogs now includes four resources built by Rez.
    # Older prepared files still contain some of these as raw data.
    if [[ ! -s $assets/captions.r || $(grep -c '^include "AboutItems"' work/extras.r) != 12 ]]; then
        echo "Run prepare for $7 to refresh the About dialog inputs" >&2
        exit 1
    fi
    install -m 444 "$src/about.r" "$assets/captions.r" work/
    finder work/FINDER.DAT/about.r 'TEXTMPS !!!!!!!!'
    finder work/FINDER.DAT/captions.r 'TEXTMPS !!!!!!!!'
fi
build_tables "$cdsrc" "$7"

# MPW Asm takes the diskette helpers and the shared callback source.
for unit in strings transfer background fields; do
    tr -d '\r' < "$early/$unit.a" > "work/$unit.a"
    chmod 444 "work/$unit.a"
    finder "work/FINDER.DAT/$unit.a" 'TEXTMPS !!!!!!!!'
    mpw runner Asm "$unit.o" -case obj -model near -sym off -d localTables -o "$unit.o" "$unit.a"
done

# ConfigCompletion belongs with the timeout check. The two retrace
# entries share a separate unit at the start of the packet and model code.
install -m 444 "$cdsrc/callbacks.a" work/
finder work/FINDER.DAT/callbacks.a 'TEXTMPS !!!!!!!!'
mpw runner Asm completion.o -case obj -model near -sym off -d configOnly -o completion.o callbacks.a
mpw runner Asm timers.o -case obj -model near -sym off -d timersOnly -o timers.o callbacks.a

chmod 444 work/startup_data.h
finder work/FINDER.DAT/startup_data.h 'TEXTMPS !!!!!!!!'
for header in Types Quickdraw Controls Memory OSUtils Resources; do
    finder "MPW/Headers/FINDER.DAT/$header.h" 'TEXTMPS !!!!!!!!'
done
build_controls

# Each group uses the matching Apple CIncludes. System 7 calls use the
# later declarations with the parameter syntax supported by MPW C 3.1.
includes=$scratch/includes
mkdir "$includes"
cp "$controls"/*.h "$controls"/*.p "$includes/"
compile() {
    local profile=$1 unit runner header
    shift
    # Each group replaces the previous read-only headers.
    chmod u+w MPW/Headers/*.h
    gawk -v profile="$profile" -v kit="$includes" -v later="$later" \
         -v dest=MPW/Headers -f "$disk/headers.awk" "$includes"/*.h
    for header in MPW/Headers/*.h; do
        if [[ ! -f MPW/Headers/FINDER.DAT/${header##*/} ]]; then
            finder "MPW/Headers/FINDER.DAT/${header##*/}" 'TEXTMPS !!!!!!!!'
        fi
    done
    chmod 444 MPW/Headers/*.h
    for unit in "$@"; do
        if [[ ! -f work/$unit.c ]]; then
            tr -d '\r' < "$src/$unit.c" > "work/$unit.c"
            chmod 444 "work/$unit.c"
        fi
        runner=runner
        if [[ $unit == raft && $later == 1 ]]; then runner=nearest; fi
        mpw "$runner" C "$unit.o" -i FS:MPW:Headers: -mbg off -o "$unit.o" "$unit.c"
    done
}
for header in items wagon journal journey config images main application; do
    tr -d '\r' < "$src/$header.h" > "MPW/Headers/$header.h"
done
compile base export unpack buy startup ending
compile memory game river raft hunt attract message
compile config config management
compile display display
compile files files main2
compile init init model sound
# In 1.0 the animation state follows Main2. The later games keep that
# state with the other application data. The strings are resident in Main.
if [[ $later == 0 ]]; then
    compile main about application_data animation_data dialogs timeout main packets trail
    startup=(strings.o about.o message.o application_data.o main2.o animation_data.o)
    remaining=()
else
    compile main application_data about dialogs timeout main packets trail
    startup=(about.o message.o application_data.o strings.o)
    remaining=(main2.o)
fi

# MPW C 3.1 emits zero-filled definitions for shared variables. Link
# the storage owners before the users and suppress duplicate messages.
segments=()
for section in Main About Main2 Attract Display Main3 Buy Config Init Ending Export Game Hunt Message Management Model Raft River Startup UnPack %A5Init; do
    attribute=purgeable
    if [[ $section == Main ]]; then attribute=locked,preload; fi
    segments+=(-ra "$section=$attribute")
done
# Keep initialized data ahead of MPW C's zero-filled definitions. Link
# keeps the first definition and -d silences the duplicate warnings.
mpw link Link Oregon.rdump -t APPL -c ORGN "${segments[@]}" "${link_name_options[@]}" -d -map -o Oregon \
    "${startup[@]}" dialogs.o completion.o timeout.o transfer.o background.o fields.o \
    main.o timers.o packets.o sound.o trail.o \
    "${remaining[@]}" attract.o display.o files.o buy.o config.o init.o \
    ending.o export.o game.o hunt.o management.o model.o \
    raft.o river.o startup.o unpack.o CRuntime310.o CInterface310.o Interface310.o \
    > "$out/Oregon.map"
echo "Apple Link produced $(grep -c "^data 'CODE'" "$out/Oregon.rdump") CODE resources and three controls in $out"
# Return to MPW C 3.2.4 for the separate MacApp list definition tool.
source "$tools/package.sh"
tool "$kit" C 'MPSTMPS '
install -m 444 "$kit"/*.h MPW/Headers/
for header in "$kit"/*.h; do
    finder "MPW/Headers/FINDER.DAT/${header##*/}" 'TEXTMPS !!!!!!!!'
done
make_list
package ORGN
if (( emulated )); then finish_recording; fi
