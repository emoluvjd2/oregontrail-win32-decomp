# The diskette stores six effects in the application. The CDs carry those
# IDs in a separate sound bank. Rehearse this change with the CD's sounds.
# No diskette files enter the CD build.
effects=(9001 9002 9003 9004 9006 9007)

check_bank() {
    case $(sha256sum < "$1" | cut -d' ' -f1) in
        cf70bac9fc4f5cd87654a2fa83aa7ede97b16c889f6fcac1b047b7cfca5e0d70|\
        0010486fc467c1f3920feaa878e87440febad016877bdd1f061b9c60ac62c693) ;;
        *) echo 'Expected the resource fork of Oregon Sound 5 from the CD' >&2; exit 1 ;;
    esac
}

install_sounds() {
    check_bank "$assets/Sound5.rsrc"
    install -m 444 "$assets/Sound5.rsrc" work/RESOURCE.FRK/Sound5
    install -m 444 /dev/null work/Sound5
    finder work/FINDER.DAT/Sound5 'CDDFOTCD!!!!!!!!'
}

include_effects() {
    printf "include \"Sound5\" 'snd ' (%d);\n" "${effects[@]}"
}

# Removing them was the last change to the game.
remove_effects() {
    rez_stage=Trail.rsrc mpw mac RemoveResources "RESOURCE.FRK/$application" "$application" 'snd ' "${effects[@]}"
}
