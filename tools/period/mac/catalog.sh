#!/usr/bin/env bash
# Optional private input preparation. Read Finder information from the
# volume catalog. Never follow the data or resource extents of a file.
set -euo pipefail
export LC_ALL=C
image=$1
case "$2" in
    mac) name='Oregon Trail CD' ;;
    mac10) name='OREGON TRAIL' ;;
    mac12|mac13) name='Oregon Trail' ;;
    *) exit 2 ;;
esac

fail() { echo "Cannot read HFS catalog for $name. $1" >&2; exit 1; }
[[ -f $image ]] || fail 'Expected a raw disk image.'
integer() {
    od -An -tu1 -j "$1" -N "$2" "$image" |
        gawk -v bytes="$2" 'NF != bytes { exit 1 }
            { for (i=1; i<=NF; i++) n = n*256 + $i; printf "%.0f\n", n }'
}

# An unpartitioned floppy starts at byte zero. On the hybrid CDs the
# second Apple partition map entry supplies the HFS start sector.
volume=0
if [[ $(integer 1024 2) == $((0x504d)) ]]; then # PM
    volume=$((512 * $(integer 1032 4)))
fi
mdb=$((volume + 1024))
[[ $(integer "$mdb" 2) == $((0x4244)) ]] || fail 'Expected a classic HFS volume.'
first=$((volume + 512 * $(integer $((mdb+28)) 2)))
block=$(integer $((mdb+20)) 4)
remaining=$(integer $((mdb+146)) 4)

# The catalog fits in the three extents in the master directory block.
catalog() {
    local offset start count
    for offset in 150 154 158; do
        start=$((first + block * $(integer $((mdb+offset)) 2)))
        count=$((block * $(integer $((mdb+offset+2)) 2)))
        if ((count > remaining)); then count=$remaining; fi
        dd if="$image" bs=64K iflag=skip_bytes,count_bytes skip="$start" count="$count" status=none
        remaining=$((remaining-count))
        if ((remaining == 0)); then return; fi
    done
    fail 'The catalog needs more extents.'
}

# Follow the linked leaves from the B-tree header. A leaf record starts
# with a word-aligned key, then the file or directory description.
temp=$(mktemp -d)
trap 'rm -rf -- "$temp"' EXIT
catalog | od -An -tu1 -v | gawk -v name="$name" -v edition="$2" -v lengthR="$3" -v total="$remaining" -v tmp="$temp" '
    { for (i=1; i<=NF; i++) b[n++]=$i }
    function word(p) { return b[p]*256 + b[p+1] }
    function longword(p) { return word(p)*65536 + word(p+2) }
    function bytes(p, count,    text,i) {
        for (i=0; i<count; i++) text = text sprintf("%c", b[p+i])
        return text
    }
    END {
        nodeSize=word(32)
        if (n != total || nodeSize != 512) exit 1
        for (node=longword(24); node; node=longword(page)) {
            page=node*nodeSize
            if (page+nodeSize > n || seen[node]++ || b[page+8] != 255) exit 1
            for (i=0; i<word(page+10); i++) {
                key=page+word(page+nodeSize-2*(i+1))
                if (key < page+14 || key+7 > page+nodeSize) exit 1
                if (b[key+6] != length(name) || bytes(key+7,length(name)) != name) continue
                # The CD also has an installation copy. Use the root file.
                if (edition == "mac" && longword(key+2) != 2) continue
                f=key+2*int((b[key]+2)/2)
                if (b[f] != 2 || f+102 > page+nodeSize || longword(f+36) != lengthR) continue
                printf "%s%s", bytes(f+4,16), bytes(f+56,16) > (tmp "/info")
                printf "%.0f\n", longword(f+44)-2082844800 > (tmp "/created")
                found++
            }
        }
        if (found != 1) exit 1
    }
' || fail 'Expected one matching file in the catalog.'
cmp --silent -n 10 Finder.dat "$temp/info" || fail 'Wrong type, creator or Finder flags.'
[[ $(stat -c %Y Finder.dat) == $(<"$temp/created") ]] || fail 'Wrong creation date.'
if [[ -n ${4:-} ]]; then
    # A release layout supplies the earlier icon position. Keep the folder
    # and extended Finder information from the distribution volume.
    { head -c 14 Finder.dat; tail -c +15 "$temp/info"; } > "$temp/layout"
    mv "$temp/layout" "$temp/info"
fi
touch -d "@$(<"$temp/created")" "$temp/info"
cp -p "$temp/info" Finder.dat
