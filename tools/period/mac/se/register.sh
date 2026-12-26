# Start a complete System 6 installation without giving it access to
# host files, the original application, or the final output directory.
register_se() {
    local home=/tmp/first disk
    local floppy=$home/work/Floppy.img
    local host_tool=$se/transfer
    source "$tools/se/boot.sh"
    prepare_se "$home" "$se" "${registration_controller:-$tools/se/register.lua}" "$registration_model"
    [[ -f work/$application && ! -L work/$application && ! -s work/$application ]]
    for disk in System.chd Floppy.img; do
        install -m 600 -o 65534 -g 65534 "$se/$disk" "$home/work/"
    done
    # Confirm the application arrives intact, with the blank registration.
    TZ=UTC "$host_tool" put "$floppy" "work/RESOURCE.FRK/$application" "$finder_file"
    TZ=UTC "$host_tool" get "$floppy" /tmp/before.rsrc "$finder_file"
    cmp "work/RESOURCE.FRK/$application" /tmp/before.rsrc

    echo "Booting System 6 for registration with MAME driver $registration_model" >&2
    if ! run_se "$home" 180 "$registration_model" >"$out/SE.log" 2>&1 ||
       ! grep -Fxq 'Registration resource loaded and released' "$out/SE.log"; then
        echo "SE registration failed. See $out/SE.log" >&2
        exit 1
    fi
    # Read both file attributes and fork lengths back after Finder and
    # the application have run. Only publish the file that the Mac saved.
    [[ -f $floppy && ! -L $floppy ]]
    if ! TZ=UTC "$host_tool" get "$floppy" /tmp/after.rsrc "$assets/Finder.dat"; then
        echo "The registered file failed its disk checks. See $out/SE.log" >&2
        exit 1
    fi
    if cmp -s "work/RESOURCE.FRK/$application" /tmp/after.rsrc; then
        echo 'Registration left the application unchanged' >&2
        exit 1
    fi
    cp /tmp/after.rsrc "$out/Trail.rsrc"
}
