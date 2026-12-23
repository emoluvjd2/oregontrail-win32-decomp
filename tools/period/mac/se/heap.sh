#!/usr/bin/env bash
# Prepare a private Macintosh SE startup disk before registering a game.
# The original CHD is read-only. Set the initial System heap in the HFS
# boot header, leaving the boot program and the entire file system alone.
set -euo pipefail
export LC_ALL=C
umask 077

if [[ $# != 3 || ! -f $1 || ! $2 =~ ^[1-9][0-9]{0,6}$ || $2 -ge 4194304 ]]; then
    echo 'Usage: bash heap.sh startup.chd bytes new.chd (4 MiB Macintosh SE)' >&2
    exit 2
fi
source_disk=$1
bytes=$2
output=$3
if [[ -e $output || -L $output ]]; then
    echo "Choose a new disk name. Refusing to overwrite $output" >&2
    exit 1
fi

work=$(mktemp -d)
trap 'rm -f -- "$work/input" "$work/startup"; rmdir -- "$work"' EXIT
chdman extracthd -i "$source_disk" -o "$work/input"

# Apple HD SC Setup 2.0.3, 640 cylinders, 4 heads, 16 sectors.
# Verify the partition, boot header version and HFS signature before
# interpreting any field. Other startup disk layouts need separate checks.
sector=512
partition=$((2 * sector))
start=$((96 * sector))
read_at() {
    dd if="$work/input" bs=1 skip="$1" count="$2" status=none
}
if [[ $(stat -c %s "$work/input") != $((640 * 4 * 16 * sector)) ||
      $(read_at "$partition" 2) != PM ||
      $(read_at "$((partition + 48))" 9) != Apple_HFS ||
      $(od --endian=big -An -j "$((partition + 8))" -N4 -tu4 "$work/input") -ne 96 ||
      $(read_at "$start" 2) != LK ||
      $(od --endian=big -An -j "$((start + 6))" -N2 -tu2 "$work/input") -ne 23 ||
      $(read_at "$((start + 1024))" 2) != BD ]]; then
    echo 'Expected the 20 MiB System 6 startup disk described in se/README.md.' >&2
    exit 1
fi

# Inside Macintosh, File Manager, Boot Blocks. bbSysHeapSize is a
# big-endian long at byte 134 of this header. The boot code follows it.
field=$((start + 134))
{
    head -c "$field" "$work/input"
    for shift in 24 16 8 0; do
        printf '%b' "$(printf '\\%03o' "$((bytes >> shift & 255))")"
    done
    tail -c "+$((field + 5))" "$work/input"
} >"$work/startup"
[[ $(od --endian=big -An -j "$field" -N4 -tu4 "$work/startup") -eq bytes ]]
chdman createhd -i "$work/startup" -o "$output" -chs 640,4,16 -c none
