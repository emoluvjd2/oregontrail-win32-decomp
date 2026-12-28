#!/usr/bin/env bash
# Unpack the owner's data before starting MPW. No Code resources, objects
# or expanded game sources are part of the reusable inputs.
set -euo pipefail
export LC_ALL=C
umask 077
icons=0
if [[ ${1:-} == --icons ]]; then icons=1; shift; fi
finder=
if [[ ${1:-} == --finder ]]; then
    finder=${2:?Set MAC10_HFS to the disk image of diskette 1.0}
    shift 2
fi
sound=0
if [[ ${1:-} == --sound ]]; then sound=1; shift; fi
color=
if [[ ${1:-} == --color ]]; then
    color=${2:?Set MAC10_COLOR to the Oregon Color resource fork}
    shift 2
fi
if [[ $# -lt 3 || $# -gt 4 || -z $2 || -z $3 ]]; then
    echo 'Expected an edition, a raw Macintosh resource fork and an input directory' >&2
    exit 2
fi
source tools/period/mac/mpw.sh
media=$(host "$2")
assets=$(host "$3")
if [[ -n $finder ]]; then finder=$(host "$finder"); fi
image=
if [[ -n ${4:-} ]]; then image=$(host "$4"); fi
tools=$PWD/tools/period/mac
reader=$PWD/tools/period/disk/assets.awk
# The File Manager saved the icon position twice for the 12-character name of
# diskette 1.2 and the demo. On 1.2 both predate the final Disk 1 layout. Read
# only the icon location for the Finder information, vertical first.
saved_position() {
    local v h old_v old_h
    read -r v h < <(od -An --endian=big -td2 -j92 -N4 "$media")
    read -r old_v old_h < <(od -An --endian=big -td2 -j76 -N4 "$media")
    if [[ $v != "$old_v" || $h != "$old_h" ]]; then
        echo 'The saved Finder icon positions disagree.' >&2
        exit 1
    fi
    position="$v $h"
    echo "Icon position (vertical, horizontal) $position"
}

later=1
position=
case "$1" in
    mac)
        # The four CD roots have the same game resources. Only the 1999
        # disc uses the registration utilities to measure its icon grid.
        layout=demos
        case $(sha256sum < "$media" | cut -d' ' -f1) in
            6e1753f7f4360a44a45fbdfdb10d4be1ba79e7e9fe20fc4b3dc80fd89bb93564|\
            87d5d7ad0897aa4782e0b65edb645fdbf1c3e172e8edd26cd0ae83968d5c56bf|\
            833c67b5b21dad4fa7a466958e3b4067f7ec7402e0ba683dca871a1a7594a72c) ;;
            411c0c6726fbeb73f4161d5274f20d863c0d135562340728ec4dfc91ae0d7175) layout=registration ;;
            *) echo 'Expected the raw Macintosh CD application fork' >&2; exit 1 ;;
        esac
        if (( icons )); then
            position=$(bash "$tools/icons.sh" "$(dirname "$media")" "$layout")
            echo "CD icon position (vertical, horizontal) $position"
        fi
        if (( sound )); then
            source "$tools/stages/sound.sh"
            bank="$(dirname "$media")/Oregon Data/Oregon Sound 5"
            check_bank "$bank"
        fi
        reader=$tools/assets.awk ;;
    mac10)
        later=0
        if [[ -n $color ]]; then
            color=$(host "$color")
            # The diskette and demo copies differ only in the header.
            case $(sha256sum < "$color" | cut -d' ' -f1) in
                3f2a48f3474cfc1fae743aed36b52eff0445f58837752b2a63fccc85c089b042|\
                865975e5d00498758a8af38266ee0d715fef3f38e6be8039008b2ad0f3e425d0) ;;
                *) echo 'Expected the raw Oregon Color resource fork' >&2; exit 1 ;;
            esac
        fi
        check 8c116a888d3ad6d4b8ab3c3f06a6157be4ae9dff8221ef1b2945df9c3d4183f5 "$media" ;;
    mac12)
        check 2a6d5d1091ba3f469b3d0cc7e3b5791de149340349059ced492a763705b1b216 "$media"
        if (( icons )); then
            saved_position
        fi ;;
    mac13)
        check 583a3c137cdfd183d7d3375a7a414ebb06d5ee883e0f7ad624ee34c7c98f3b41 "$media"
        if (( icons )); then
            saved_position
        fi ;;
    *) echo "Unknown edition $1" >&2; exit 2 ;;
esac
mkdir -p "$assets"
cd "$assets"
# Only mark this edition ready after all resource groups have been saved.
: >edition
if (( sound )); then cp "$bank" Sound5.rsrc; fi
if [[ -n $finder ]]; then
    # The later diskettes keep a trace of Finder 7.0. Diskette 1.0 has a copy.
    "$simulator" --read-disk "$finder" 'System Folder:Finder' Finder.rsrc
    check ff4326d8d03594b1ff90c1e1b8f1155764a6ad92a4279bb7a9a5eae257c7d6ba Finder.rsrc
fi
if [[ -n $color && $1 == mac10 ]]; then
    od -An -v -tu1 "$color" | gawk -f "$tools/resources.awk" -e 'END { resources(); artwork(62, 1) }'
fi
od -An -v -tu1 "$media" | gawk -v later="$later" -f "$tools/resources.awk" -f "$reader"
# Record the file properties from the HFS volume catalogs. A raw fork
# alone does not carry the original filesystem attributes. Use UTC here
# only to preserve the local wall clock reading across host time zones.
hasBundle=8192
hasBeenInited=256
isShared=64
flags=$((hasBundle | hasBeenInited))
case "$1" in
    mac)   creator=OTCD; created='1995-02-15 09:24:31' ;;
    mac10) creator=ORGN; created='1991-04-02 15:25:04'; flags=$((flags | isShared)) ;;
    mac12|mac13) creator=ORGN; created='1992-01-28 19:00:29' ;;
esac
gawk -v creator="$creator" -v flags="$flags" -v position="$position" 'BEGIN {
    printf "APPL%s%c%c", creator, int(flags / 256), flags % 256
    split(position, point)
    for (i = 1; i <= 2; i++) {
        value = (point[i] + 65536) % 65536
        printf "%c%c", int(value / 256), value % 256
    }
    printf "%c%c", 0, 0
}' >Finder.dat
touch -d "$created UTC" Finder.dat
if [[ -n $image ]]; then
    bash "$tools/catalog.sh" "$image" "$1" "$(stat -c %s "$media")" "$position"
fi
echo "$1" >edition
echo "Prepared $1 inputs in $assets"
