# Package the diskettes and demo in MPW Shell on System 7.
# Use the same Rez sources as the Plus, including Apple Link's output.
check_shell_kit() {
    local dir=$shell_kit bin
    check 0dea05180e66fddb5f5577c89418de31b97e2d9dc6affe84871b031df8245487 "$dir/macse.rom"
    check 5d996015ad6e83ad41e37ef9e94d211ee664775a2feb9240dd6ada9bc73edd93 "$dir/Startup.img"
    check b039c558e857f4542c8b8c0b0e846d4796fef183562b4d977413100f4d9f0fd2 "$dir/shell.rsrc"
    check ddfa96acc0bad79f33dda2456b265d620ad8a5252876816841e3788c03775813 "$dir/Rez.rsrc"
    if [[ $1 == mac12 ]]; then
        check 6800f892baacd5e52cc482fa6076e810af6e2a5386f4a09b67261f3380a2a496 "$dir/SetVersion.rsrc"
    fi
    if [[ ! -s $dir/System.chd || ! -x $dir/shell || ! -x $dir/emulator/mame ||
          ! -s $dir/emulator/plugins/boot.lua ]]; then
        echo 'Incomplete MPW Shell kit. See tools/period/mac/se/README.md.' >&2
        exit 1
    fi
    # A private installation can keep hfsutils and chdman in the kit.
    export PATH="$PATH:$dir/bin"
    for bin in hmount hcopy humount hformat hmkdir hattrib chdman; do
        command -v "$bin" >/dev/null || { echo "Missing $bin on the WSL host" >&2; exit 1; }
    done
}

# Copy just the system software to a blank volume. System.chd supplies
# the partition table and SCSI driver, Startup.img the HFS boot blocks.
make_volume() {
    cp "$shell_kit/Startup.img" source.hfs
    hmount source.hfs
    hcopy -m ':System Folder:System' System.bin
    hcopy -m ':System Folder:Finder' Finder.bin
    humount
    truncate -s $(((40960-96)*512)) empty.hfs
    hformat -l 'Macintosh HD' empty.hfs
    hmkdir ':System Folder'
    hmkdir ':MPW'
    hmkdir ':MPW:Source'
    hcopy -m System.bin Finder.bin ':System Folder:'
    hattrib -b ':System Folder'
    humount
}

# Build both artwork collections with Rez. The title and legends have
# their own palettes, as on the CD. Only these newly built forks go to
# the SE, where a second Rez pass combines them into Oregon Color.
color_collections() {
    local file
    tool "$kit" Rez 'MPSTMPS '
    for file in graphics.r titles.r; do
        if [[ ! -s $assets/$file ]]; then
            echo 'Run prepare with MPW_SE, MPW_SHELL and MAC10_COLOR for the 1.0 artwork.' >&2
            exit 1
        fi
        install -m 444 "$assets/$file" work/
        finder "work/FINDER.DAT/$file" 'TEXTMPS !!!!!!!!'
    done
    rez_stage=Graphics rez_file Graphics 'rsrcMPS ' graphics.r
    rez_stage=Titles rez_file Titles 'rsrcMPS ' titles.r
    printf 'include "Titles";\ninclude "Graphics";\n' >work/color.r
}

# MPW uses carriage returns. Startup initializes the worksheet and adds
# a Build menu. Diskette 1.2 has a separate resource script because the
# version is updated by SetVersion after Rez has installed the dialogs.
write_project() {
    local edition=$1 info=$assets/Finder.dat stamp v h
    local app='"Macintosh HD:Oregon Trail"'
    local flags=2100
    if [[ $edition == mac10 ]]; then
        app='"Macintosh HD:OREGON TRAIL"'
        flags=2140   # The registered diskette copy has the shared bit set.
    fi
    [[ $(od -An -N10 -tx1 "$info" | tr -d ' ') == 4150504c4f52474e$flags ]] ||
        { echo 'Expected an initialized Oregon Trail application' >&2; exit 1; }
    stamp=$(date -ur "$info" '+%m/%d/%y %H:%M:%S')
    read -r v h < <(od --endian=big -An -j10 -N4 -td2 "$info")
    {
        echo 'Set Commands ":,{ShellDirectory}"'
        echo 'Export Commands'
        echo 'Directory "{ShellDirectory}Source:"'
        echo 'Echo Starting'
        if [[ $edition == mac10 ]]; then
            echo 'Rez -a -t ORDF -c ORGN -o "Macintosh HD:Oregon Color" color.r'
            echo 'Echo Color {Status}'
        else
            echo 'Rez -o AboutItems about.r'
            echo 'Echo About {Status}'
            echo "Echo -n >$app"
            echo "SetFile -t APPL -c ORGN -a BI -l $h,$v -d \"$stamp\" $app"
        fi
        echo "AddMenu Build 'Build Trail/Y' 'Execute Finish'"
    } | tr '\n' '\r' >Startup
    if [[ $edition == mac12 ]]; then
        {
            echo "Rez -a -o $app base.r"
            echo 'Echo Base {Status}'
            echo "Rez -a -ov -o $app extras.r"
            echo 'Echo Extras {Status}'
        } | tr '\n' '\r' >Resources
    fi
    {
        if [[ $edition == mac10 ]]; then
            echo "Echo -n >$app"
            echo "SetFile -t APPL -c ORGN -a BI -l $h,$v -d \"$stamp\" $app"
        fi
        echo 'Echo Catalog {Status}'
        if [[ $edition == mac10 ]]; then
            echo "Rez -a -o $app base.r"
        elif [[ $edition == mac12 ]]; then
            echo 'Execute Resources'
            echo "SetVersion -t vers -i 1 -sr 2 $app"
        else
            echo "Rez -a -o $app base.r"
            echo 'Echo Base {Status}'
            echo 'Rez -o RetailItems retail.r'
            echo "Rez -a -ov -o $app additions.r"
            echo 'Echo Additions {Status}'
            echo "Rez -a -ov -o $app dialogs.r"
            echo 'Echo Dialogs {Status}'
            if [[ -n $plus ]]; then
                echo 'Rez -o Owner owner.r'
            else
                echo "Rez -a -ov -o $app owner.r"
            fi
        fi
        echo 'Echo Finished {Status}'
        echo 'Quit -y'
    } | tr '\n' '\r' >Finish
}

# The demo registration is the last resource in the file. With a Plus
# available, take the blank application and the SE's compiled registration
# to that guest together. Its File Manager creates a fresh catalog entry.
finish_demo() (
    local draft=$PWD application='Oregon Trail' rez_runner=plus product_dir=work
    local destination=$application mac_time data_size resource_size
    cd "$guest"
    tool "$kit" Rez 'MPSTMPS '
    install -o 65534 -g 65534 -m 644 "$draft/Trail.data" "work/$application"
    install -o 65534 -g 65534 -m 644 "$draft/Trail.rsrc" "work/RESOURCE.FRK/$application"
    install -p -o 65534 -g 65534 -m 644 "$assets/Finder.dat" "work/FINDER.DAT/$application"
    mac_time=$(($(stat -c %Y "$assets/Finder.dat") + 2082844800))

    # hcopy -m wraps the two Owner forks in MacBinary. With no data fork,
    # the resource fork starts just after the 128-byte MacBinary header.
    read -r data_size resource_size < <(od --endian=big -An -j83 -N8 -tu4 "$draft/Owner.bin")
    (( data_size == 0 && resource_size > 0 )) || exit 1
    dd if="$draft/Owner.bin" of=work/RESOURCE.FRK/Owner iflag=skip_bytes,count_bytes \
        bs=64K skip=128 count="$resource_size" status=none
    [[ $(stat -c %s work/RESOURCE.FRK/Owner) == "$resource_size" ]]
    install -m 444 /dev/null work/Owner
    chmod 444 work/RESOURCE.FRK/Owner
    finder work/FINDER.DAT/Owner 'rsrcMPS !!!!!!!!'
    echo "include \"Owner\" 'MECC' (4);" >work/register.r
    rez_pass '' register.r -a -ov
    [[ ! -s work/$application ]]
    cp "work/$application" "$out/Trail.data"
)

# On the first diskette, leave registration to the game itself. Transfer
# the two untouched application forks to the System 6 registration step.
register_diskette() (
    local draft=$PWD application='OREGON TRAIL'
    local finder_file="work/FINDER.DAT/$application"
    cd "$guest"
    source "$tools/plus/personalize.sh"
    cp "$draft/Trail.rsrc" "work/RESOURCE.FRK/$application"
    cp "$draft/Trail.data" "work/$application"
    first_use_info "$assets/Finder.dat" "$finder_file"
    personalize
    cp "work/$application" "$out/Trail.data"
)

# Boot a fresh disk, wait for MPW to quit and check the status of
# every requested command before copying any finished files.
run_shell_project() {
    local edition=$1 log=$2 home=/tmp/desktop/guest limit=740 step
    shift 2
    chdman extracthd -i "$shell_kit/System.chd" -o boot.raw -ib 49152
    [[ $(stat -c %s boot.raw) == 49152 ]]
    head -c 1024 source.hfs >>boot.raw
    tail -c +1025 empty.hfs >>boot.raw
    chdman createhd -i boot.raw -o System.chd -chs 640,4,16 -c none
    echo "local edition = '$edition'" >controller.lua
    cat "$tools/se/shell.lua" >>controller.lua
    prepare_se "$home" "$shell_kit" controller.lua
    install -m600 -o 65534 -g 65534 System.chd "$home/work/"
    if [[ $edition == mac ]]; then
        limit=820
        install -d -m700 -o 65534 -g 65534 "$home/work/nvram/macse"
        install -m600 -o 65534 -g 65534 "$shell_kit/rtc" "$home/work/nvram/macse/rtc"
    fi
    echo 'Booting System 7.0.1 on the Macintosh SE to run MPW Shell' >&2
    if ! run_se "$home" "$limit" >"$log" 2>&1 ||
       ! grep -Fxq 'MPW returned to Finder' "$log"; then
        echo "MPW Shell did not finish. See $log" >&2
        exit 1
    fi

    [[ -f $home/work/System.chd && ! -L $home/work/System.chd ]]
    chdman extracthd -i "$home/work/System.chd" -o final.raw
    dd if=final.raw of=final.hfs bs=512 skip=96 status=none
    hmount final.hfs
    hcopy -r ':MPW:Worksheet' Worksheet
    if [[ $edition != mac && -n $plus ]]; then hcopy -m ':MPW:Source:Owner' Owner.bin; fi
    humount
    tr '\r' '\n' <Worksheet >results
    cat results >>"$log"
    for step in "$@"; do
        grep -Fxq "$step 0" results || { echo "Check $step in $log" >&2; exit 1; }
    done
}

# Only a fresh copy of the disk is writable inside the emulator.
package_in_shell() (
    local edition=$1 files=(about.r base.r captions.r) scripts=(Finish)
    local sources=$PWD/work file
    local checks=(About Catalog Base Finished)
    local put=put log=$out/SE.log
    if [[ $edition == mac10 ]]; then
        color_collections
        files=(base.r color.r)
        scripts=(Graphics Titles Finish)
        checks=(Color Catalog Finished)
        put=put10
        log=$out/Shell.log  # The second boot writes its own SE.log.
    elif [[ $edition == mac12 ]]; then
        update_version=1
        files+=(extras.r)
        scripts+=(Resources)
        checks+=(Extras)
    else
        demo_sources
        files+=(retail.r additions.r dialogs.r owner.r)
        checks+=(Additions Dialogs)
    fi
    disk_base "$edition"
    source "$tools/se/boot.sh"
    mkdir /tmp/desktop
    mount -t tmpfs -o size=192m,mode=700,nosuid,nodev tmpfs /tmp/desktop
    cd /tmp/desktop
    # hfsutils stores its current volume in the user's home directory.
    export HOME=$PWD TZ=UTC
    make_volume
    cp "$shell_kit"/{shell,Rez}.rsrc .
    if [[ $edition == mac12 ]]; then cp "$shell_kit/SetVersion.rsrc" .; fi
    for file in "${files[@]}"; do
        sed 's/\r$//' "$sources/$file" | tr '\n' '\r' >"$file"
    done
    cp "$sources/List" .
    if [[ $edition == mac10 ]]; then
        cp "$sources/RESOURCE.FRK/"{Graphics,Titles} .
    fi
    write_project "$edition"
    "$shell_kit/shell" "$put" empty.hfs *.r List "${scripts[@]}"

    run_shell_project "$edition" "$log" "${checks[@]}"
    if [[ $edition == mac10 ]]; then
        "$shell_kit/shell" get10 final.hfs Trail.rsrc Trail.data
        register_diskette
    elif [[ -n $plus ]]; then
        "$shell_kit/shell" get final.hfs Trail.rsrc Trail.data
        finish_demo
    else
        "$shell_kit/shell" get final.hfs "$out/Trail.rsrc" "$out/Trail.data"
    fi
    echo "Packaged $out/Trail.rsrc and $out/Trail.data"
)
