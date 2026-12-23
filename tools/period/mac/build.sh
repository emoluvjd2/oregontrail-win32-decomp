#!/usr/bin/env bash
# Run from the repository root in WSL. The Apple tools see only a private
# RAM disk. They create the objects and links without a replacement linker.
set -euo pipefail
export LC_ALL=C
umask 077
if [[ $$ != 1 ]]; then
    exec env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin /usr/bin/unshare \
        --mount --propagation private --net --pid --fork /bin/bash "$0" "$@"
fi
sound=0
if [[ ${1:-} == --sound ]]; then sound=1; shift; fi
shell_kit=
if [[ ${1:-} == --shell ]]; then
    if (( !sound )) || [[ -z ${2:-} ]]; then
        echo 'Use --sound --shell with a CD Shell kit and Plus kit' >&2
        exit 2
    fi
    shell_kit=$2
    shift 2
fi
editor_kit=
if [[ ${1:-} == --iici ]]; then
    if [[ -z $shell_kit || -z ${2:-} ]]; then
        echo 'The IIci editor requires the CD Shell kit and the editor kit.' >&2
        exit 2
    fi
    editor_kit=$2
    shift 2
fi
if [[ $# -lt 6 || $# -gt 7 || -z $4 || -z $5 ]]; then
    echo 'Expected MPW_KIT, MPW_LIBS, MPW_CONTROLS, MPW_LINK_KIT, prepared inputs and output directory' >&2
    exit 2
fi
if (( sound )) && [[ -z ${7:-} ]]; then echo 'Missing Plus kit' >&2; exit 2; fi

source tools/period/mac/mpw.sh
source tools/period/mac/package.sh
if [[ -n $shell_kit ]]; then
    shell_kit=$(host "$shell_kit")
    source tools/period/mac/se/shell.sh
    source tools/period/mac/se/cd.sh
    check_cd_kit
    if [[ -n $editor_kit ]]; then
        editor_kit=$(host "$editor_kit")
        source tools/period/mac/se/editor.sh
        check_editor_kit
    fi
fi
kit=$(host "$1")
libs=$(host "$2")
controls=$(host "$3")
link=$(host "$4")
assets=$(host "$5")
output=$(host "$6")
plus=
if [[ $# == 7 ]]; then plus=$(host "$7"); fi
src=$PWD/src/otmac
tools=$PWD/tools/period/mac
mkdir -p "$output"
out=$(mktemp -d "$output/mpw-XXXXXXXX")
echo "Building the Macintosh CD application in $out"

# Unmounting the private /tmp at exit discards the guest and all its inputs.
mount -t tmpfs -o mode=755,size=64m,nosuid,nodev tmpfs /tmp
guest=/tmp/mac
mkdir -p "$guest"/{MPW/{RESOURCE.FRK,FINDER.DAT,Headers/FINDER.DAT},work/{FINDER.DAT,RESOURCE.FRK},tmp}
cd "$guest"
chmod 755 . MPW MPW/{RESOURCE.FRK,FINDER.DAT,Headers,Headers/FINDER.DAT}
chown 65534:65534 tmp work work/{FINDER.DAT,RESOURCE.FRK}
install_plus
if (( sound )); then
    source "$tools/plus/sound.sh"
    install_editor
fi
check 5cb624c8654079c633546d3916f1980fe6f590e412e0fc40effbb0d7ebdc8ee5 "$kit/mps-runner"
check 9957c6787e19faf67a72614e3e69c0e12d5f395d79d38fc84117fd1ada7108d6 "$kit/mps-nearest"
check 5a2ec42708880e85a8ed274e0ed2df705df92f3934acb0e8a9c9a0233aeca4b1 "$link/mps-link"
install -m 555 "$kit"/mps-{runner,nearest} "$link/mps-link" .

tool "$kit" ToolServer APPLMPSX
tool "$kit" C 'MPSTMPS '
tool "$kit" Asm 'MPSTMPS '
tool "$link" Link 'MPSTMPS '
tool "$link" Lib 'MPSTMPS '
install -m 444 "$kit"/*.h "$src"/{application,game,game_state,unpack_tables}.h MPW/Headers/
for header in "$kit"/*.h "$src"/{application,game,game_state,unpack_tables}.h; do
    finder "MPW/Headers/FINDER.DAT/${header##*/}" 'TEXTMPS !!!!!!!!'
done
for lib in Runtime323 Interface323 Runtime310 Interface310 CInterface310; do
    install -m 444 "$libs/$lib.o" work/
    finder "work/FINDER.DAT/$lib.o" 'OBJ MPS !!!!!!!!'
done

# Only the original interface strings, palette and button faces enter the C sources.
load_assets mac "$src"/{application_data.c,controls.c,button_faces.h}
mpw runner C globals.o -i FS:MPW:Headers: -mbg off -o globals.o application_data.c
build_tables "$src" mac

for unit in dialogs config main animator helpers; do
    install -m 444 "$src/$unit.c" work/
    mpw nearest C "$unit.o" -i FS:MPW:Headers: -mbg off -o "$unit.o" "$unit.c"
done
segments=(Main About Init Main2 Attract Animator Main3 Buy Config Display
          Ending Export Game Hunt Message Management Model Raft River
          Startup UnPack SANELIB %A5Init)
if [[ -n $shell_kit ]]; then
    build_cd_in_shell
    exit 0
fi
for unit in strings rows transfer background unpack; do
    install -m 444 "$src/$unit.a" work/
    finder "work/FINDER.DAT/$unit.a" 'TEXTMPS !!!!!!!!'
    mpw runner Asm "$unit.o" -case obj -model near -sym off -o "$unit.o" "$unit.a"
done

# ConfigCompletion belongs with the timeout check. The two retrace
# entries share a separate unit at the start of the packet and model code.
install -m 444 "$src/callbacks.a" work/
finder work/FINDER.DAT/callbacks.a 'TEXTMPS !!!!!!!!'
mpw runner Asm completion.o -case obj -model near -sym off -d configOnly -o completion.o callbacks.a
mpw runner Asm timers.o -case obj -model near -sym off -d timersOnly -o timers.o callbacks.a

make_list
build_controls

# The CD preloads and locks all its code, including the jump table.
# Link assigns segment IDs on first mention. Declare the segment names
# in disc order before Link sees the procedures in each object.
# The step-by-step build starts with the diskette policy. Rez switches
# the remaining segments to locked and preloaded when making the CD.
policy=locked,preload
if [[ -n $plus ]]; then policy=purgeable; fi
attributes=(-code0 "$policy")
for segment in "${segments[@]}"; do
    if [[ $segment == Main ]]; then
        attributes+=(-ra "Main=locked,preload")
    else
        attributes+=(-ra "$segment=$policy")
    fi
done
# Main starts with CopyString and EditString. Apple's startup code and
# Toolbox routines follow the game's procedures in the same segment.
# The game modules share tentative definitions in game_state.h. With
# -f, Link uses the largest definition of each variable. globals.o
# supplies the initial values and the bounds of the shared tables.
mpw link Link Oregon.rdump -t APPL -c OTCD "${attributes[@]}" -f -map -o Oregon \
    strings.o globals.o dialogs.o completion.o config.o unpack.o main.o timers.o \
    animator.o rows.o transfer.o background.o helpers.o Runtime323.o Interface323.o > "$out/Oregon.map"
echo "Apple Link produced $(grep -c "^data 'CODE'" "$out/Oregon.rdump") CODE resources and three controls in $out"
package OTCD
