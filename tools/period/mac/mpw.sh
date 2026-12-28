# Common helpers for the Macintosh MPW tools. They run in WSL, or directly
# on Windows with the Bash and GNU awk supplied by Git for Windows.
windows=0
case $(uname -s) in MINGW*|MSYS*) windows=1 ;; esac

native=$(realpath -m "${MPW_NATIVE:-.}")

# WSL runs the Apple tools as nobody. Windows runs them as the user.
owner=(-o 65534 -g 65534)
if (( windows )); then owner=(); fi

# A settings file describes the Mac that saves the application. It selects
# the Windows runners that follow those settings. See mac/native.
state=

# Convert Make's Windows paths once, on the way in.
host() {
    if (( windows )); then cygpath -au "$1"; return; fi
    case "$1" in
        [A-Za-z]:*) wslpath -u "$1" ;;
        *) realpath -m "$1" ;;
    esac
}

use_state() {
    if (( !windows )); then
        echo 'The settings for a simulated Mac need the Windows runners in MPW_NATIVE' >&2
        exit 2
    fi
    state=$(host "$1")
    [[ -s $state ]] || { echo "Missing settings $state" >&2; exit 1; }
}

check() {
    echo "$1  $2" | sha256sum --check --status || { echo "Unexpected input $2" >&2; exit 1; }
}

# The Apple tools see one temporary folder. WSL keeps it in a private RAM
# disk that disappears with the build. Windows removes it at exit.
make_guest() {
    if (( windows )); then
        scratch=$(mktemp -d)
        trap 'cd /; chmod -R u+w "$scratch"; rm -rf "$scratch"' EXIT
    else
        scratch=/tmp
        mount -t tmpfs -o mode=755,size=64m,nosuid,nodev tmpfs "$scratch"
    fi
    guest=$scratch/mac
}
guest_owns() {
    if (( !windows )); then chown 65534:65534 "$@"; fi
}

# The same mps source builds both sets of runners.
install_runners() {
    local first=$1 runner
    if (( windows )); then
        for runner in runner nearest link ${state:+mac}; do
            if [[ -z ${MPW_NATIVE:-} || ! -f $native/mps-$runner.exe ]]; then
                echo 'Set MPW_NATIVE to the folder with the Windows MPW runners' >&2
                exit 1
            fi
            install -m 555 "$native/mps-$runner.exe" .
        done
        return
    fi
    check 5cb624c8654079c633546d3916f1980fe6f590e412e0fc40effbb0d7ebdc8ee5 "$first/mps-runner"
    check 9957c6787e19faf67a72614e3e69c0e12d5f395d79d38fc84117fd1ada7108d6 "$kit/mps-nearest"
    check 5a2ec42708880e85a8ed274e0ed2df705df92f3934acb0e8a9c9a0233aeca4b1 "$link/mps-link"
    install -m 555 "$first/mps-runner" "$kit/mps-nearest" "$link/mps-link" .
}

# The previous Plus kit handles CreateResFile in the host. Use Rez's
# direct writer there. New kits run the ROM call on the first Rez pass.
check_runner() {
    local name=$1 current=$2 previous=$3 digest
    digest=$(sha256sum < "$plus/$name")
    digest=${digest%% *}
    if [[ $digest != "$current" && $digest != "$previous" ]]; then
        echo "Unexpected emulator $plus/$name" >&2
        exit 1
    fi
    if [[ $name == mps-plus || $name == mps-system ]]; then
        first_pass=()
        if [[ $digest == "$current" ]]; then first_pass=(-a); fi
    fi
}

# Verify the optional Resource Manager kit before starting MPW.
install_plus() {
    [[ -n $plus$state ]] || return 0
    local metadata="$assets/Finder.dat"
    if [[ ! -f $metadata || -L $metadata || ! $(stat -c %s "$metadata") =~ ^(16|32)$ ]]; then
        echo 'Run prepare again for the Macintosh Finder information' >&2
        exit 1
    fi
    if [[ -n $state ]]; then
        tr -d '\r' <"$state" >settings
        first_pass=(-a)
        return
    fi
    check_runner mps-plus \
        452e9a3d914a2044ffd840384360097c8aac4625c2113a6707f0258b71517865 \
        32f50a2f88b0ad760b84da2f606960f9f010ed2aabe5285d20c0e6a386623b45
    check dd908e2b65772a6b1f0c859c24e9a0d3dcde17b1c6a24f4abd8955846d7895e7 "$plus/rom.bin"
    install -m 555 "$plus/mps-plus" .
    install -m 444 "$plus/rom.bin" .
}

# Keep the original media out of the guest. Copy only artwork and the
# Rez lists for this edition. Always expand a fresh copy of today's sources.
load_assets() {
    local edition=$1
    shift
    if [[ ! -s $assets/edition || $(<"$assets/edition") != "$edition" ]]; then
        echo "Run prepare for $edition before using these inputs" >&2
        exit 1
    fi
    install -p -m 444 "$assets"/{controls,icons,pictures,text}.r work/
    if [[ $edition != mac10 ]]; then
        install -p -m 444 "$assets/extras.r" work/
    fi
    gawk -v fields="$assets/fields" -f "$tools/expand.awk" "$@"
    chmod 444 work/*.c
}

# MPW tools and headers use the File Exchange representation of HFS forks.
finder() {
    rm -f "$1" # An earlier record may be read-only.
    printf '%.8s\0\0\0\0\0\0\0\0' "$2" > "$1"
    chmod 444 "$1"
}
tool() {
    if [[ -f $1/$2.data ]]; then
        install -m 444 "$1/$2.data" "MPW/$2"
    else
        install -m 444 /dev/null "MPW/$2"
    fi
    install -m 444 "$1/$2.rsrc" "MPW/RESOURCE.FRK/$2"
    finder "MPW/FINDER.DAT/$2" "$3!!!!!!!!"
}

# A Mac path starts with the disk name, so spell out the drive and folder
# that hold MPW. The tools need no other setting from the environment.
run_on_windows() {
    local runner=$1 command=$2 folder temporary
    shift 2
    folder=$(cygpath -aw "$guest")
    temporary=$(cygpath -aw "$guest/tmp")
    local volume=FS:${folder//:\\/:}
    volume=${volume//\\/:}
    local settings=
    if [[ -n $state && $runner == mac ]]; then settings=$folder\\settings; fi
    (
        cd work
        env -i SYSTEMROOT="$SYSTEMROOT" MPW="$folder\\MPW" HOME="$folder\\work" \
            TMP="$temporary" TEMP="$temporary" GOMAXPROCS=2 MPS_TIME="${mac_time:-}" MSYS2_ARG_CONV_EXCL='*' \
            MAC_FILES="$folder" MAC_STATE="$settings" \
            "$guest/mps-$runner.exe" "$volume:MPW:$command" "${@//FS:MPW:/$volume:MPW:}" </dev/null
    )
}

# The emulator sometimes returns success after an MPW error. Permit the
# C compiler's unused-parameter warnings but reject linker diagnostics.
mpw() {
    local runner=$1 command=$2 product=$3
    local file=${product_dir:-work}/$product
    local output=$out/${rez_stage:-${rez_product:-$(basename "$product")}}
    shift 3
    echo "MPW $command $*" >&2
    if (( windows )); then
        run_on_windows "$runner" "$command" "$@"
    else (
        ulimit -c 0 -t 40 -f 4096
        env -i HOME=/work MPW=/MPW TMPDIR=/tmp GOMAXPROCS=2 LANG=C MPS_TIME="${mac_time:-}" \
            /usr/bin/setpriv --no-new-privs --clear-groups \
            /usr/bin/unshare -R "$guest" -w /work -S 65534 -G 65534 \
            "/mps-$runner" "FS:MPW:$command" "$@" </dev/null
    ) fi 2>"$output.log" || { cat "$output.log" >&2; exit 1; }
    if [[ ! -s $file || -L $file ]] ||
       { [[ -s $output.log ]] && { [[ $command != C ]] || grep -q 'Error' "$output.log"; }; }; then
        cat "$output.log" >&2
        echo "MPW $command failed to build $product cleanly" >&2
        exit 1
    fi
    if [[ $command == Rez ]]; then
        # Only the last successful Rez invocation publishes a finished fork.
        if [[ -z ${rez_stage:-} ]]; then cp "$file" "$output.rsrc"; fi
    else
        cp "$file" "$output"
    fi
}

# Install a newly linked tool in the private MPW folder. Link produces the
# resource fork as Rez text. ToolServer also needs a file type and creator.
run_tool() {
    local name=$1 product=$2
    install -m 444 "work/$name.rdump" "MPW/$name.rdump"
    install -m 444 /dev/null "MPW/$name"
    printf 'MPSTMPS ' > "MPW/$name.idump"
    chmod 444 "MPW/$name.idump"
    mpw runner "$name" "$product"
}

# The lookup tables belong beside the instructions that read them, outside
# the game's A5 globals. Run a separate MPW program with the C initializers.
build_tables() {
    local dir=$1 table
    local tables=(transferEdges backgroundEdges unpackTables indexContinuation buttonUp buttonDown)
    local options=()
    if [[ $2 == mac ]]; then
        tables+=(maskRowOffsets copyRowOffsets)
    else
        options=(-d DISKETTE)
    fi

    install -m 444 "$dir/pixel_tables.c" "$tools/tables.c" work/
    chmod 444 work/button_faces.h
    finder work/FINDER.DAT/button_faces.h 'TEXTMPS !!!!!!!!'
    mpw runner C tables.o -i FS:MPW:Headers: -mbg off "${options[@]}" -o tables.o tables.c
    mpw link Link Tables.rdump -t MPST -c 'MPS ' -map -o Tables tables.o Runtime323.o Interface323.o > "$out/tables.map"
    run_tool Tables indexContinuation.inc
    for table in "${tables[@]}"; do
        [[ -s work/$table.inc ]] || { echo "Missing table $table" >&2; exit 1; }
        chmod 444 "work/$table.inc"
    done
}

# The application and its three controls use the same resource naming policy.
link_name_options=()
control() {
    local name=$1 resource=$2 entry=$3
    shift 3
    mpw link Link "$name.rdump" -rt "CDEF=$resource" -m "$entry" -d -sg "$name" "${link_name_options[@]}" \
        -map -o "$name" "$@" Runtime310.o Interface310.o > "$out/$name.map"
}

build_controls() {
    # The three controls use the previous compiler and the matching Toolbox headers.
    tool "$controls" C 'MPSTMPS '
    for header in Types Quickdraw Controls Memory OSUtils Resources; do
        install -m 444 "$controls/$header.h" MPW/Headers/
    done
    mpw runner C controls.o -i FS:MPW:Headers: -mbg on -o controls.o controls.c
    mpw link Lib procedures.o -dm buttonUp,buttonDown -o procedures.o controls.o
    install -m 444 "$tools/buttons.a" work/
    finder work/FINDER.DAT/buttons.a 'TEXTMPS !!!!!!!!'
    mpw runner Asm controls-data.o -case obj -model near -sym off -o controls-data.o buttons.a
    control Page 8 PAGECDEF controls.o
    control Index 14 INDEXCDEF controls.o CInterface310.o
    control Picture 10 ICONPUSHBUTTON procedures.o controls-data.o CInterface310.o
}
