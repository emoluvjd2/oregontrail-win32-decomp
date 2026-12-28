# In append mode Rez asks the Resource Manager to create the empty
# fork. Direct output overwrites the entire 256-byte resource header.
# The sequence is inferred from the different orders of data, types and names.
rez_pass() {
    local stage=$1 source=$2
    shift 2
    [[ -s work/$source ]] || { echo "Missing Rez input $source" >&2; exit 1; }
    chmod 444 "work/$source"
    finder "work/FINDER.DAT/$source" 'TEXTMPS !!!!!!!!'
    rez_stage=$stage rez_product=Trail mpw mac Rez "RESOURCE.FRK/$application" "$@" -o "$application" "$source"
}

# The diskette artwork had one monochrome About picture. Use the current
# edition's picture in that role, then add both CD pictures as purgeable
# resources when installing the CD dialogs. No other edition is required.
cd_package() {
    # The monochrome picture belongs before the first control color table.
    gawk -f "$tools/stages/pictures.awk" work/text.r work/pictures.r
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
    rez_pass Artwork artwork.r -a
    rez_pass Messages messages.r -a
    rez_pass Application cd.r -a -ov

    # Main is already resident. Reissuing the other names as the flags
    # change appends them to the name list. Read the IDs and names from
    # Link's listing, starting with the last segment in the application.
    gawk -f "$tools/stages/resident.awk" work/Oregon.rdump >work/resident.r
    if (( sound )); then
        rez_pass Segments resident.r -a
        remove_effects
    else
        rez_pass '' resident.r -a
    fi
}

# The application starts with a blank registration. Diskette 1.0 fills it in
# on first use. The later two get it from the private inputs.
disk_base() {
    local edition=$1
    {
        application_start
        sed "/^data 'ICON'/,\$d" work/pictures.r
        if [[ $edition == mac10 ]]; then echo '#define EARLY 1'; fi
        cat "$tools/stages/registration.r"
        sed -n "/^data 'ICON'/,\$p" work/pictures.r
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
    if [[ $edition == mac10 ]]; then
        [[ -s $assets/graphics.r ]] || { echo 'Run prepare again with MAC10_COLOR' >&2; exit 1; }
        install -m 444 "$assets/graphics.r" work/
        finder work/FINDER.DAT/graphics.r 'TEXTMPS !!!!!!!!'
        rez_stage=Graphics rez_file Graphics 'rsrcMPS ' graphics.r
    else
        # A block of Finder was in the disk cache when Rez started these.
        [[ -s $assets/Finder.rsrc ]] || { echo 'Run prepare again with MAC10_HFS' >&2; exit 1; }
        install -m 444 "$assets/Finder.rsrc" work/RESOURCE.FRK/Finder
    fi
    rez_pass Base base.r -a
    case $edition in
        mac10)
            personalize ;;
        mac12)
            rez_pass Dialogs extras.r -a -ov
            save_again ;;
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
    gawk -f "$tools/stages/dialogs.awk" work/extras.r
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
    rez_pass Owner owner.r -a -ov
    save_again MECC 4
}

# An editor opened and saved the finished application, which stores where its
# resources were in memory. Name any resource it read as well.
save_again() {
    rez_stage=Trail.rsrc mpw mac SaveAgain "RESOURCE.FRK/$application" "$application" "$@"
}

package_with_updates() {
    local edition finder_file seconds mac_time
    edition=$(<"$assets/edition")
    case $edition in
        mac) application='Oregon Trail CD' ;;
        mac10) application='OREGON TRAIL' ;;
        mac12|mac13) application='Oregon Trail' ;;
        *) echo "Unrecognized edition" >&2; exit 1 ;;
    esac

    # Rez preserves the Finder information of an existing application.
    # Give it an empty file and start the guest clock at its creation date.
    finder_file=$product_dir/FINDER.DAT/$application
    if [[ $(head -c 8 "$assets/Finder.dat") != "APPL$1" ]]; then
        echo 'Wrong application type or creator in Finder.dat' >&2
        exit 1
    fi
    install -m 644 /dev/null "$product_dir/$application"
    if [[ $edition == mac10 ]]; then
        source "$tools/stages/personalize.sh"
        first_use_info "$assets/Finder.dat" "$finder_file"
    else
        install -p -m 644 "$assets/Finder.dat" "$finder_file"
    fi
    seconds=$(stat -c %Y "$finder_file")
    mac_time=$((seconds + 2082844800)) # seconds from 1904 instead of 1970
    if [[ $edition == mac ]]; then cd_package; else disk_package "$edition"; fi
}
