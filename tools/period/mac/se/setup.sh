#!/usr/bin/env bash
# One-time setup on an x86-64 Linux host. Supply an installed MAME,
# its plugin directory, the built libhfs source directory and a new kit.
set -euo pipefail
if [[ $# != 4 || ! -x $1 || ! -f $2/boot.lua || ! -f $3/libhfs.a || -e $4 ]]; then
    echo 'Usage: setup.sh MAME PLUGINS LIBHFS NEW_KIT' >&2
    exit 2
fi
umask 077
tools=$(dirname "$0")
kit=$4
"$1" -version | grep -E '^0\.242( |$)' || { echo 'Use MAME 0.242 for this keyboard layout' >&2; exit 1; }
mkdir "$kit"
mkdir -p "$kit"/emulator/{lib,lib64,plugins}
install -m 555 "$1" "$kit/emulator/mame"
install -m 444 "$2/boot.lua" "$kit/emulator/plugins/"
# Only the emulator and its shared libraries will be visible inside the
# guest process. Give the loader a fixed, private library search path.
ldd "$1" > "$kit/libraries.txt"
if grep -q 'not found' "$kit/libraries.txt"; then
    echo 'Install the missing MAME libraries listed in libraries.txt' >&2
    exit 1
fi
awk '$2 == "=>" && $3 ~ /^\// {print $3}
     $1 ~ /^\/lib64\// {print $1}' "$kit/libraries.txt" |
while read -r library; do
    case "$library" in
        /lib64/*) install -m 555 "$library" "$kit/emulator/lib64/" ;;
        *) install -m 555 "$library" "$kit/emulator/lib/" ;;
    esac
done
test -f "$kit/emulator/lib64/ld-linux-x86-64.so.2"
chmod -R a+rX "$kit/emulator"
cc -std=c99 -O2 -Wall -Wextra -I"$3" "$tools/transfer.c" "$3/libhfs.a" -o "$kit/transfer"
cc -std=c99 -O2 -Wall -Wextra -I"$3" "$tools/shell.c" "$3/libhfs.a" -o "$kit/shell"
echo 'Add the SE ROM and private disks for your edition as described in se/README.md.'
