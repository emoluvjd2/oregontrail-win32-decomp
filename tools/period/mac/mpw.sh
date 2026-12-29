# Common helpers for the Macintosh MPW tools. They run on Windows with the
# Bash and GNU awk supplied by Git for Windows.

# The simulated Mac that runs the tools. See mac/native.
simulator=$(realpath -m "${MPS:-.}")

# A settings file describes the Mac that saves the application.
state=

# A build for a Macintosh emulator also records each step. See emulated.sh.
recording=
record_step() { :; }
record_products() { :; }
record_tool() { :; }
record_type() { :; }

# Convert Make's Windows paths once, on the way in.
host() { cygpath -au "$1"; }

use_state() {
    state=$(host "$1")
    [[ -s $state ]] || { echo "Missing settings $state" >&2; exit 1; }
}

check() {
    echo "$1  $2" | sha256sum --check --status || { echo "Unexpected input $2" >&2; exit 1; }
}

# The Apple tools use one temporary folder. The build removes it at exit.
make_guest() {
    scratch=$(mktemp -d)
    trap 'cd /; chmod -R u+w "$scratch"; rm -rf "$scratch"' EXIT
    guest=$scratch/mac
}

install_simulator() {
    [[ -f $simulator ]] || { echo 'Set MPS to the simulated Mac' >&2; exit 1; }
    install -m 555 "$simulator" mps.exe
    [[ -n $state ]] || return 0
    local metadata="$assets/Finder.dat"
    if [[ ! -f $metadata || -L $metadata || ! $(stat -c %s "$metadata") =~ ^(16|32)$ ]]; then
        echo 'Run prepare again for the Macintosh Finder information' >&2
        exit 1
    fi
    tr -d '\r' <"$state" >settings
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
run_simulator() {
    local runner=$1 command=$2 folder temporary
    shift 2
    folder=$(cygpath -aw "$guest")
    temporary=$(cygpath -aw "$guest/tmp")
    local volume=FS:${folder//:\\/:}
    volume=${volume//\\/:}
    # Some sources need constants rounded once. Only the steps that save the
    # application follow the settings.
    local settings= nearest=
    case $runner in
        nearest|link) nearest=1 ;;
        mac) if [[ -n $state ]]; then settings=$folder\\settings; fi ;;
    esac
    (
        cd work
        env -i SYSTEMROOT="$SYSTEMROOT" MPW="$folder\\MPW" HOME="$folder\\work" \
            TMP="$temporary" TEMP="$temporary" MPS_TIME="${mac_time:-}" MPS_NEAREST="$nearest" MSYS2_ARG_CONV_EXCL='*' \
            MAC_FILES="$folder" MAC_STATE="$settings" \
            "$guest/mps.exe" "$volume:MPW:$command" "${@//FS:MPW:/$volume:MPW:}" </dev/null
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
    record_step "$command" "$@"
    run_simulator "$runner" "$command" "$@" 2>"$output.log" || { cat "$output.log" >&2; exit 1; }
    record_products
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
    record_tool "$name"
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
