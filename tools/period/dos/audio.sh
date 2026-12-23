#!/usr/bin/env bash
# Prepare private SDK sources once. This converts assembly source only.
# TASM and TLINK run separately in the DOS build.
set -euo pipefail
export LC_ALL=C
umask 077
if [[ $# != 2 ]]; then
    echo 'Usage: bash tools/period/dos/audio.sh original-kit new-kit' >&2
    exit 2
fi
kit=$1
out=$2
digital=$kit/DIGPLAY.ASM
music=$kit/MIDPAK.ASM

# These editions of the two interfaces have known routine names and order.
# Accept both DOS and Unix text files, including Git's CRLF checkouts.
source_text() {
    sed 's/\r$//' -- "$1"
}

check_source() {
    local hash
    hash=$(source_text "$1" | sha256sum)
    if [[ $hash != "$2  -" ]]; then
        echo "Unexpected source in $1. See src/otdos/README.md." >&2
        exit 1
    fi
}

check_source "$digital" 4332e6f7295a34370cda1a606647cb1662840eeedc040be1ba4f383d5544d113
check_source "$music" 2e8ad98bf7677b71b1c49e00af713c6cb96770ab3710db891b000945aa17d790
check_source "$kit/DOSCALLS.ASM" 5045e5110aa2e80e6cc483e1b8c632ecfcafe4f6f12246d7f5facd0853fb3084
check_source "$kit/PROLOGUE.MAC" b0c5a8fa7cb0d8088e22d6faf41487872024105743a74c9bf94ba52a223520c7
test -s "$kit/TASM.EXE" || { echo "Missing $kit/TASM.EXE" >&2; exit 1; }
mkdir -- "$out"
cp -- "$kit"/{TASM.EXE,DOSCALLS.ASM,PROLOGUE.MAC} "$out/"

# In the game CheckIn follows SetStereoPan. Omit the twelve later calls.
source_text "$digital" | sed '/^CPROC[[:space:]]*SetPlayMode/,/^;;.*CheckIn(void)/d' >"$out/DIGPLAY.ASM"

# The earlier MIDI service has no clock or polling calls. The game's loader
# uses the DigPak calling convention for both drivers, including memfree.
{
    source_text "$music" | sed '
        /^;;.*MidPakClock(void)/,/^;;.*RemapChannel(/d
        /^CPROC[[:space:]]*PollMidPak/,$d'
    echo 'IF LOADABLE_DRIVERS'
    echo '; Driver installation adapted from the digital interface below.'
    source_text "$digital" | sed -n '1p; /^;; The MIT license:/,/^;; CONNECTION WITH/p'
    source_text "$digital" | sed -n '/^LoadAddress[[:space:]]/,/^ENDIF/p' | sed "
        /^ENDIF/d
        s/UnloadSoundDriver/UnloadMusicDriver/g
        s/LoadSoundDriver/InstallMusic/g
        s/'D' ; D in DIGPAK/'M' ; M in MIDPAK/
        s/'G' ; G in DIGPAK/'D' ; D in MIDPAK/
        s/DIGPAK/MIDPAK/g"
    echo 'INCLUDE "MIDSTART.INC"'
    echo 'ENDIF'
    echo 'ENDS'
    echo 'END'
} >"$out/MIDPAK.ASM"
echo "Private sources prepared in $out. Set DOSCALLS_KIT to that folder."
