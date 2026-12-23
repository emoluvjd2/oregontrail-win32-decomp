#!/usr/bin/env bash
# Run only VC4's resource converter and linker under a private Wine clock.
# CL runs normally. The two PE files come straight from these LINK invocations.
set -euo pipefail
if [[ $# != 6 || ($1 != dll && $1 != exe) ]]; then
    echo 'Expected target, emulator clock, VC4 binaries, libraries, output and inputs' >&2
    exit 2
fi
if [[ $$ != 1 ]]; then
    exec env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin /usr/bin/unshare \
        --mount --propagation private --net --pid --fork --mount-proc /bin/bash "$0" "$@"
fi
clock=$(wslpath -u "$2")
bin=$(wslpath -u "$3")
lib=$(wslpath -u "$4")
out=$(wslpath -u "$5")
assets=$(wslpath -u "$6")
tools=$PWD/tools/period/win32
wine=/usr/lib/wine/wine
if [[ ! -x $wine || ! -r $clock || ! -r $bin/MSVCRT40.DLL ]]; then
    echo 'Check Wine 32-bit, VC4_CLOCK and VC4_CRT in the period build guide.' >&2
    exit 1
fi
if ! objdump -T "$clock" | grep -E '[[:space:]]__clock_gettime64$' >/dev/null; then
    echo 'Build VC4_CLOCK for 32-bit Wine with the time64 interface.' >&2
    exit 1
fi

# Conversion uses the prepared resource copy's modification time. The
# separate text record holds the LINK and LIB dates in seconds since 1970.
read_dates() {
    local file=$assets/$1.utc time
    if [[ ! -s $file ]]; then
        echo "Missing $file. Run prepare TARGET=win32 again." >&2
        exit 1
    fi
    read -r link_time export_time < "$file"
    resource_time=$(stat -c %Y "$assets/$1.res")
    for time in "$resource_time" "$link_time" "$export_time"; do
        if [[ ! $time =~ ^[0-9]{1,10}$ ]] || (( 10#$time > 2147483647 )); then
            echo "Invalid VC4 clock reading for $1" >&2
            exit 1
        fi
    done
}

# Neither the clock module nor any Windows executable runs as root.
# The guest and its Wine prefix disappear with this private mount.
mount -t tmpfs -o mode=1777,size=1536m,nosuid,nodev tmpfs /tmp
install -m 555 "$clock" /tmp/wine-clock.so
mkdir -p /tmp/work/{bin,lib}
cd /tmp/work
install -m 555 "$bin"/{LINK.EXE,CVTRES.EXE,MSPDB40.DLL,MSVCRT40.DLL} bin/
if [[ -f $bin/CVTRES.ERR ]]; then install -m 444 "$bin/CVTRES.ERR" bin/; fi
install -m 444 "$lib"/{KERNEL32,LIBCMT}.LIB lib/
install -m 444 "$tools/dll.rsp" "$out/library.res" .
if [[ $1 == exe ]]; then
    install -m 444 "$lib"/{LIBC,USER32,GDI32,COMDLG32,WINMM,OLDNAMES}.LIB lib/
    install -m 444 "$tools/exe.rsp" "$out"/{game.rsp,game.res,oregon.def} .
    # Only pass this build's compiler objects, even if the folder was reused.
    (cd "$out"
     mapfile -t objects < <(tr -d '\r' < game.rsp)
     install -m 444 -- "${objects[@]}" /tmp/work/)
fi
chown 65534:65534 .
run() {
    setpriv --reuid=65534 --regid=65534 --clear-groups --no-new-privs -- "$@"
}
save() {
    local target=$out/$1
    if [[ ! -f $1 || ! -s $1 || -L $1 || -L $target ]]; then
        echo "Expected a regular output file for $1" >&2
        exit 1
    fi
    run cat -- "$1" > "$target"
}
export HOME=$PWD WINEPREFIX=$PWD/.wine WINEARCH=win32 TZ=UTC LIB='Z:\tmp\work\lib'
export WINEDLLOVERRIDES='mscoree,mshtml=;msvcrt40=n' WINEDEBUG=-all
# Keep this private Wine server alive between tools. A slow output
# copy can otherwise cause Wine to boot again under VC4's fixed clock.
# The server leaves with the isolated process namespace.
# Wine uses system32 as its working directory during the first boot.
run mkdir -p -m 700 "$WINEPREFIX/drive_c/windows/system32"
run /usr/lib/wine/wineserver -p
run timeout -k 10 180 "$wine" wineboot.exe -i

# Start each tool with its own clock. LINK /DEF invokes the librarian as
# a child. A separate .exp on the command line would change data order.
dated() {
    local primary=$1 child=$2
    shift 2
    echo "$1 at $(date -u -d "@$primary" '+%F %T UTC')"
    if [[ -n $child ]]; then echo "  LIB at $(date -u -d "@$child" '+%F %T UTC')"; fi
    run timeout -k 10 180 bash -c 'exec env WINE_CLOCK_PID=$BASHPID "$@"' bash \
        LD_PRELOAD=/tmp/wine-clock.so WINE_UTC="$primary" WINE_CHILD_UTC="$child" "$wine" "$@"
}
read_dates library
dated "$resource_time" '' bin/CVTRES.EXE /nologo /readonly /machine:IX86 /out:library.obj library.res
dated "$link_time" '' bin/LINK.EXE library.obj @dll.rsp
save OREGON32.DLL
save OREGON32-DLL.map
if [[ $1 == exe ]]; then
    read_dates game
    dated "$resource_time" '' bin/CVTRES.EXE /nologo /readonly /machine:IX86 /out:game.res.obj game.res
    dated "$link_time" "$export_time" bin/LINK.EXE /nologo @exe.rsp @game.rsp game.res.obj \
        kernel32.lib user32.lib gdi32.lib comdlg32.lib winmm.lib
    for file in OREGON.EXE OREGON.map OREGON.lib OREGON.exp; do save "$file"; done
    run cp OREGON.EXE OREGON32.EXE
    save OREGON32.EXE
fi
