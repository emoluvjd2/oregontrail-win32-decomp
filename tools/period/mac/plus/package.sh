# In append mode Rez asks the Resource Manager to create the empty
# fork. Direct output overwrites the entire 256-byte resource header.
# The sequence is inferred from the different orders of data, types and names.
rez_pass() {
    local stage=$1 source=$2
    shift 2
    [[ -s work/$source ]] || { echo "Missing Rez input $source" >&2; exit 1; }
    chmod 444 "work/$source"
    finder "work/FINDER.DAT/$source" 'TEXTMPS !!!!!!!!'
    rez_stage=$stage rez_product=Trail mpw "$rez_runner" Rez "RESOURCE.FRK/$application" "$@" -o "$destination" "$source"
}

# The diskette artwork had one monochrome About picture. Use the current
# edition's picture in that role, then add both CD pictures as purgeable
# resources when installing the CD dialogs. No other edition is required.
cd_package() {
    # The monochrome picture belongs before the first control color table.
    gawk -f "$tools/plus/pictures.awk" work/text.r work/pictures.r
    {
        application_start
        cat work/{scene,mono,colors}.r
        if (( sound )); then include_effects; fi
        cat work/script.r
        echo "read 'LDEF' (1) \"List\";"
    } >work/artwork.r
    cat work/newart.r work/Oregon.rdump work/extras.r >work/cd.r
    # In append mode the messages and artwork together exceed the
    # 24-bit guest's available memory. Keep the original data order.
    rez_pass Artwork artwork.r "${first_pass[@]}"
    rez_pass Messages messages.r -a
    rez_pass Application cd.r -a -ov

    # Main is already resident. Reissuing the other names as the flags
    # change appends them to the name list. Read the IDs and names from
    # Link's listing, starting with the last segment in the application.
    gawk -f "$tools/plus/resident.awk" work/Oregon.rdump >work/resident.r
    if (( sound )); then
        rez_pass Segments resident.r -a
        remove_effects
    else
        rez_pass '' resident.r -a
    fi
}

# Diskette 1.0 can register itself when there is a Macintosh to start it on.
registers() {
    [[ $edition == mac10 && -n ${startup_disk:-}${se:-}$state ]]
}

# Restore the registration from the private inputs only after building a
# first-use copy. Personalize expects a blank owner in a personalizable copy.
disk_base() {
    local edition=$1 pictures=work/pictures.r
    if (( update_version )); then
        pictures=work/draft.r
        gawk -f "$tools/plus/version.awk" work/pictures.r >"$pictures"
    fi
    {
        application_start
        sed "/^data 'ICON'/,\$d" "$pictures"
        if [[ $edition == mac10 ]]; then echo '#define EARLY 1'; fi
        cat "$tools/plus/registration.r"
        sed -n "/^data 'ICON'/,\$p" "$pictures"
        echo "read 'LDEF' (1) \"List\";"
        if [[ $edition == mac10 ]]; then
            sed "/^data 'MECC' (4)/,\$d" work/text.r
        else
            cat work/text.r work/Oregon.rdump
        fi
    } >work/base.r
}

disk_package() {
    local edition=$1
    disk_base "$edition"
    # The Mac had just packaged the color artwork when it started the 1.0
    # application. The settings name the block of it left in the cache.
    if [[ -n $state && $edition == mac10 ]]; then
        [[ -s $assets/graphics.r ]] || { echo 'Run prepare again with MAC10_COLOR' >&2; exit 1; }
        install -m 444 "$assets/graphics.r" work/
        finder work/FINDER.DAT/graphics.r 'TEXTMPS !!!!!!!!'
        rez_stage=Graphics rez_file Graphics 'rsrcMPS ' graphics.r
    fi
    rez_pass Base base.r "${first_pass[@]}"
    case $edition in
        mac10)
            if registers; then
                personalize
            else
                sed -n "/^data 'MECC' (4)/,\$p" work/text.r >work/owner.r
                rez_pass '' owner.r -a -ov
            fi ;;
        mac12)
            if (( update_version )); then
                rez_pass Dialogs extras.r -a -ov
                rez_stage=Trail.rsrc mpw "$rez_runner" SetVersion "RESOURCE.FRK/$application" \
                    -t vers -i 1 -sr 2 "$destination"
            else
                rez_pass '' extras.r -a -ov
            fi ;;
        mac13)
            demo_dialogs ;;
    esac
}

# The demo replaces the three sets of dialogs, then the registration.
# Compile the retail lists from the same layouts with their earlier label.
demo_sources() {
    {
        sed '/^#define versionText /s/1\.3"/1.2"/' work/captions.r
        sed '/^#include "captions.r"/d' work/about.r
    } >work/retail.r
    gawk -f "$tools/plus/dialogs.awk" work/extras.r
    cat work/{common,startup,styles,others}.r >work/additions.r
}

demo_dialogs() {
    demo_sources
    chmod 444 work/retail.r
    finder work/FINDER.DAT/retail.r 'TEXTMPS !!!!!!!!'
    rez_file RetailItems 'rsrcMPS ' retail.r
    rez_pass Retail additions.r -a -ov
    # Only the item lists change in these dialogs, but the demo stores
    # the templates (DLOG) and extensions (DLGX) alongside the new lists.
    # Leaving both in their retail positions displaces twelve resources.
    rez_pass Demo dialogs.r -a -ov
    rez_pass '' owner.r -a -ov
}

package_with_updates() {
    local edition finder_file seconds mac_time destination rez_runner=plus
    if [[ -n $state ]]; then rez_runner=mac; fi
    edition=$(<"$assets/edition")
    case $edition in
        mac) application='Oregon Trail CD' ;;
        mac10) application='OREGON TRAIL' ;;
        mac12|mac13) application='Oregon Trail' ;;
        *) echo "Unrecognized edition" >&2; exit 1 ;;
    esac

    # Rez preserves the Finder information of an existing application.
    # Give it an empty file and start the guest clock at its creation date.
    destination=$application
    if [[ -n ${system_fork:-} ]]; then
        # Disk 1 has the application at the top level of the volume.
        # Use its full Macintosh pathname for every pass in this guest.
        product_dir=.
        destination="FS:$application"
        rez_runner=system
        install -d -o 65534 -g 65534 -m 755 FINDER.DAT RESOURCE.FRK
    fi
    finder_file=$product_dir/FINDER.DAT/$application
    if [[ $(head -c 8 "$assets/Finder.dat") != "APPL$1" ]]; then
        echo 'Wrong application type or creator in Finder.dat' >&2
        exit 1
    fi
    install "${owner[@]}" -m 644 /dev/null "$product_dir/$application"
    if registers; then
        source "$tools/plus/personalize.sh"
        first_use_info "$assets/Finder.dat" "$finder_file"
    else
        install -p "${owner[@]}" -m 644 "$assets/Finder.dat" "$finder_file"
    fi
    seconds=$(stat -c %Y "$finder_file")
    mac_time=$((seconds + 2082844800)) # seconds from 1904 instead of 1970
    if [[ $edition == mac ]]; then cd_package; else disk_package "$edition"; fi
}
