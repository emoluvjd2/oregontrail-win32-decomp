#!/usr/bin/env bash
# Estimate the CD layout before the icons were rearranged for distribution.
# Read only Finder metadata from the companion files. The game application
# and its own recovery record are never opened here.
set -euo pipefail
export LC_ALL=C
folder=$1

fail() { echo "Cannot determine the CD icon position. $1" >&2; exit 1; }

# The File Manager saved the type and creator at offset 82 followed by
# the flags and two signed coordinates (vertical first) at offset 92.
point() {
    local file=$1 expected=$2
    [[ -f $file && ! -L $file ]] || fail "Missing companion fork $file"
    [[ $(stat -c %s "$file") -ge 256 ]] || fail "Truncated resource fork $file"
    [[ $(dd if="$file" iflag=skip_bytes,count_bytes skip=82 count=8 status=none) == "$expected" ]] ||
        fail "Unexpected file type or creator for $file"
    od -An --endian=big -td2 -j 92 -N 4 "$file"
}

# The apostrophe in the guide name depends on the extraction encoding.
guides=("$folder"/On-line\ User*s\ Guide)
[[ ${#guides[@]} == 1 ]] || fail 'Expected one on-line guide.'
guide=$(point "${guides[0]}" APPLHypp)
license=$(point "$folder/License Information" HypDHypp)
help=$(point "$folder/MECC Reader Help" HypDHypp)
read -r guideRow guideCol <<<"$guide"
read -r licenseRow licenseCol <<<"$license"
read -r helpRow helpCol <<<"$help"

# In 1999 Installer heads the document column. The registration folder
# has three icons in the first row and two immediately below them.
# Place the game beside Installer using the distance between columns.
if [[ ${2:-demos} == registration ]]; then
    reg=$folder/Ereg/Mac
    installer=$(point "$folder/Installer" APPLSTi0)
    west=$(point "$reg/Cyber Patrol - FREE Trial!" APPLhcSA)
    middle=$(point "$reg/Install AOL" APPLVIS3)
    east=$(point "$reg/Install AOL - FREE Trial!" APPLhcSA)
    below=$(point "$reg/Install Cyber Patrol" APPLCpin)
    start=$(point "$reg/Register Startup" APPLercR)
    read -r top col <<<"$installer"
    read -r row left <<<"$west"
    read -r midRow center <<<"$middle"
    read -r rightRow right <<<"$east"
    read -r nextRow nextCol <<<"$below"
    read -r startRow startCol <<<"$start"
    spacing=$((guideRow - top))
    (( spacing > 0 && guideCol == col && licenseCol == col && helpCol == col &&
       licenseRow - guideRow == spacing && helpRow - licenseRow == spacing &&
       row == midRow && row == rightRow && nextRow == startRow &&
       nextRow - row == spacing && left == nextCol && center == startCol &&
       left < center && center - left == right - center )) ||
        fail 'Inconsistent installer, document and registration positions.'
    echo "$top $((col + center - left))"
    exit
fi

# On the earlier disc all three documents still have the Finder's
# unplaced position. The demos on that disc use a different layout.
if (( guideRow == -1 && guideCol == -1 && licenseRow == -1 && licenseCol == -1 &&
      helpRow == -1 && helpCol == -1 )); then
    echo "$guideRow $guideCol"
    exit
fi

# On later discs the guide heads a column above the license and help.
# Measure the spacing in the demos folder independently. Its first icon
# is centered over two columns, one row above the first pair.
demos=$folder/MECC\ Demos
first=$(point "$demos/Oregon Trail II" APPLPJ93)
west=$(point "$demos/Africa Trail" APPLPJ93)
east=$(point "$demos/MathMunchers DELUXE" APPLPJ93)
below=$(point "$demos/MayaQuest" APPLPJ93)
read -r titleRow center <<<"$first"
read -r pairRow left <<<"$west"
read -r rightRow right <<<"$east"
read -r nextRow nextCol <<<"$below"

spacing=$((licenseRow - guideRow))
(( spacing > 0 && guideCol == licenseCol && guideCol == helpCol && helpRow > licenseRow &&
   (helpRow - licenseRow) % spacing == 0 && pairRow == rightRow && left == nextCol &&
   nextRow - pairRow == spacing && pairRow - titleRow == spacing &&
   left < right && center * 2 == left + right )) || fail 'Inconsistent document and demo positions.'

# Align the first column with the guide and put the game above the row.
echo "$((guideRow - spacing)) $((guideCol + center - left))"
