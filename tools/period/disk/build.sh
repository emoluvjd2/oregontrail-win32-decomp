#!/usr/bin/env bash
# Build the 68K diskette game objects, CODE and CDEF resources with Apple tools.
# Run at the repository root in WSL. The guest can see only its RAM disk.
set -euo pipefail
export LC_ALL=C
umask 077
if [[ $(uname -s) == Linux && $$ != 1 ]]; then
    exec env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin /usr/bin/unshare \
        --mount --propagation private --net --pid --fork /bin/bash "$0" "$@"
fi
update_version=0
system_fork=
startup_disk=
se=
shell_kit=
state_file=
if [[ ${1:-} == --state ]]; then state_file=${2:?Missing settings for the simulated Mac}; shift 2; fi
if [[ ${1:-} == --shell ]]; then shell_kit=${2:?Missing SE and MPW Shell kit}; shift 2; fi
if [[ ${1:-} == --se ]]; then se=${2:?Missing Macintosh SE kit}; shift 2; fi
if [[ ${1:-} == --startup ]]; then startup_disk=${2:?Missing System Startup disk image}; shift 2; fi
if [[ ${1:-} == --version ]]; then update_version=1; shift; fi
if [[ ${1:-} == --system ]]; then system_fork=${2:?Missing System resource fork}; shift 2; fi
if [[ $# -lt 7 || $# -gt 8 || -z $4 || -z $5 ]]; then
    echo 'Expected MPW_KIT, MPW_LIBS, MPW_CONTROLS, MPW_LINK_KIT, prepared inputs, output directory and edition' >&2
    exit 2
fi
source tools/period/mac/mpw.sh
kit=$(host "$1")
libs=$(host "$2")
controls=$(host "$3")
link=$(host "$4")
assets=$(host "$5")
output=$(host "$6")
plus=
if [[ $# == 8 ]]; then plus=$(host "$8"); fi
if [[ -n $state_file ]]; then use_state "$state_file"; fi
if [[ -n $state && $startup_disk$se$shell_kit$system_fork != '' ]]; then
    echo 'MPW_STATE replaces the Macintosh system software. Omit its options.' >&2
    exit 2
fi
if [[ -n $shell_kit ]]; then
    if [[ -n $startup_disk$system_fork || $update_version != 0 ]]; then
        echo 'MPW Shell uses its own System disk and version tools.' >&2
        exit 2
    fi
    if [[ $7 == mac10 && -z $se ]]; then
        echo 'Set MPW_SE for registration after the first diskette build.' >&2
        exit 2
    fi
    shell_kit=$(host "$shell_kit")
    source tools/period/mac/se/shell.sh
    check_shell_kit "$7"
    # For the demo, a second Macintosh can install the final registration.
    # The two diskettes finish on the SE.
    if [[ $7 != mac13 ]]; then plus=; fi
fi
if (( update_version )) || [[ -n $system_fork ]]; then
    if [[ $7 != mac12 || -z $plus ]]; then
        echo 'The diskette version and System options require mac12 with MPW_PLUS' >&2
        exit 2
    fi
    if [[ -n $system_fork ]]; then system_fork=$(host "$system_fork"); fi
fi
if [[ -n $se ]]; then
    if [[ $7 != mac10 || -z $plus$shell_kit || -n $startup_disk ]]; then
        echo 'The SE requires mac10 and MPW_PLUS or MPW_SHELL. Omit MPW_STARTUP.' >&2
        exit 2
    fi
    se=$(host "$se")
    # The registration Mac can differ from the one running MPW Shell.
    if [[ -f $se/be06e171.rom ]]; then
        registration_model=macsefd
        check bb0cb4786e2e004b701dda9bec475598bc82a4f27eb7b11e6b78dfcee1434f71 "$se/be06e171.rom"
    else
        registration_model=macse
        check 0dea05180e66fddb5f5577c89418de31b97e2d9dc6affe84871b031df8245487 "$se/macse.rom"
    fi
    if [[ ! -x $se/transfer || ! -x $se/emulator/mame || ! -s $se/emulator/plugins/boot.lua ||
          ! -s $se/System.chd || ! -s $se/Floppy.img || $(stat -c %s "$assets/Finder.dat") != 32 ]]; then
        echo 'Check the SE kit and prepare the complete Finder information with MAC10_HFS' >&2
        exit 1
    fi
elif [[ -n $startup_disk ]]; then
    if [[ $7 != mac10 || -z $plus ]]; then
        echo 'The startup disk requires mac10 with MPW_PLUS' >&2
        exit 2
    fi
    startup_disk=$(host "$startup_disk")
    check 464ff9b8a55b0a8fe10d394b411f9c753fcd9d477c0d2f1118ce9927b19bee54 "$startup_disk"
    check_runner mps-first \
        64e421a8879d3e37745a027af2a3f5595766f38ceba4f98830e301e637691482 \
        49bd4917188cd6cf6b62f824acea2e2072d3d2467d7c20440794aa8421cadb45
fi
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
guest_owns tmp work work/{FINDER.DAT,RESOURCE.FRK}
install_plus
if [[ -n $system_fork ]]; then
    check eac4b098e279be523570013a84bef621d5e11e4a4386341d2a261a52470bb55e "$system_fork"
    check_runner mps-system \
        9331a9bb506f7a564525170b4c5f515db6bbc94b85370b825fe2885ae7ae0dfb \
        7640d89e91f4dd5a08bff66312efe4853928918ee30e341f143e9a16a9ed9662
    install -m 555 "$plus/mps-system" .
    install -m 444 "$system_fork" System.rsrc
fi
if (( update_version )); then
    check 11a068b842885def590ed1a8cb6e587c754a88c19ebd47426878e2db9e957eb6 "$plus/SetVersion.rsrc"
    install -m 444 "$plus/SetVersion.rsrc" MPW/RESOURCE.FRK/SetVersion
    install -m 444 /dev/null MPW/SetVersion
    finder MPW/FINDER.DAT/SetVersion 'MPSTMPS !!!!!!!!'
fi
install_runners "$controls"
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
if [[ -n $shell_kit ]]; then
    source "$tools/plus/package.sh"
    package_in_shell "$7"
else
    package ORGN
fi
