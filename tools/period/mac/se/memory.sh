#!/usr/bin/env bash
# Register a finished diskette 1.0 build again with a prepared memory state.
#
# This is a separate step after the ordinary build. It never changes that
# build. It repeats the first launch on the emulated SE with one difference.
# slots.lua sets the order of three empty memory slots before the game loads.
# The original file supplied that order, so a match made this way shows what
# state the original Mac was in. It does not show how it got there.
set -euo pipefail
export LC_ALL=C
umask 077
if [[ $$ != 1 ]]; then
    exec env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin /usr/bin/unshare \
        --mount --propagation private --net --pid --fork /bin/bash "$0" "$@"
fi
if [[ $# != 4 ]]; then
    echo 'Usage: bash memory.sh SE_KIT PREPARED_INPUTS MPW_OUTPUT NEW_OUTPUT' >&2
    exit 2
fi
source tools/period/mac/mpw.sh
se=$(host "$1")
assets=$(host "$2")
build=$(host "$3")
out=$(host "$4")
tools=$PWD/tools/period/mac
application='OREGON TRAIL'
finder_file=$build/FirstUse/Finder.dat
registration_model=macse
check 0dea05180e66fddb5f5577c89418de31b97e2d9dc6affe84871b031df8245487 "$se/macse.rom"
for file in "$se/System.chd" "$se/Floppy.img" "$se/emulator/mame" "$se/transfer" \
            "$assets/text.r" "$assets/Finder.dat" "$build/FirstUse/Trail.rsrc" "$finder_file"; do
    [[ -s $file ]] || { echo "Missing $file" >&2; exit 1; }
done
[[ -f $build/FirstUse/Trail.data && ! -s $build/FirstUse/Trail.data ]]
mkdir "$out" || { echo 'Choose a new output folder' >&2; exit 1; }

mount -t tmpfs -o mode=755,size=132m,nosuid,nodev tmpfs /tmp
cd /tmp
mkdir -p work/RESOURCE.FRK
cp "$build/FirstUse/Trail.data" "work/$application"
cp "$build/FirstUse/Trail.rsrc" "work/RESOURCE.FRK/$application"
cp "$assets/text.r" work/
cat "$tools/se/register.lua" "$tools/se/slots.lua" >controller.lua
registration_controller=/tmp/controller.lua
source "$tools/plus/personalize.sh"
personalize
if ! grep -Fxq 'Reordered three empty memory slots' "$out/SE.log"; then
    echo "The Mac never reached the expected memory layout. See $out/SE.log" >&2
    exit 1
fi
cp "work/$application" "$out/Trail.data"
echo "Registered with a prepared memory state in $out"
