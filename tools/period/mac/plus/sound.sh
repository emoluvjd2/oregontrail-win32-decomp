# The diskette stores six effects in the application. The CDs carry those
# IDs in a separate sound bank. Rehearse this change with the CD's sounds
# and Apple's sound editor. No diskette files enter the CD build.
effects=(9001 9002 9003 9004 9006 9007)

check_bank() {
    case $(sha256sum < "$1" | cut -d' ' -f1) in
        cf70bac9fc4f5cd87654a2fa83aa7ede97b16c889f6fcac1b047b7cfca5e0d70|\
        0010486fc467c1f3920feaa878e87440febad016877bdd1f061b9c60ac62c693) ;;
        *) echo 'Expected the resource fork of Oregon Sound 5 from the CD' >&2; exit 1 ;;
    esac
}

install_editor() {
    check_bank "$assets/Sound5.rsrc"
    # The simulated Mac removes the sounds without an editor.
    if [[ -z $state ]]; then
        check_runner mps-desktop \
            3ad63d8317834654f0d0cf76a7f75771581ae26c2ba4c08de7254d3b83b2cb41 \
            826c187d4dddff121752250990f39137b03de3e0708f2ed3088ab271f6661a56
        check a5f5a42bca7f35fcf95442cf4191027078f67e90f6714705fc60ff11c12e002b "$plus/PSoundApp.rsrc"
        install -m 555 "$plus/mps-desktop" .
        install -m 444 "$plus/PSoundApp.rsrc" MPW/RESOURCE.FRK/PSoundApp
        install -m 444 /dev/null MPW/PSoundApp
        finder MPW/FINDER.DAT/PSoundApp 'APPLSAPP!!!!!!!!'
    fi
    install -m 444 "$assets/Sound5.rsrc" work/RESOURCE.FRK/Sound5
    install -m 444 /dev/null work/Sound5
    finder work/FINDER.DAT/Sound5 'CDDFOTCD!!!!!!!!'
}

include_effects() {
    printf "include \"Sound5\" 'snd ' (%d);\n" "${effects[@]}"
}

# PSoundApp selects the first sound on open and the next one after each
# removal. Wait for a normal quit before publishing the application's forks.
remove_effects() {
    if [[ -n $state ]]; then
        rez_stage=Trail.rsrc mpw mac RemoveResources "RESOURCE.FRK/$application" "$application" 'snd ' "${effects[@]}"
        return
    fi
    local id keys=()
    for id in "${effects[@]}"; do keys+=(Delete); done
    echo "PSoundApp $application ${keys[*]} Command-Q" >&2
    (
        ulimit -c 0 -t 40 -f 4096
        env -i HOME=/work MPW=/MPW TMPDIR=/tmp GOMAXPROCS=2 LANG=C MPS_TIME="$mac_time" MPS_APP=PSoundApp \
            /usr/bin/setpriv --no-new-privs --clear-groups \
            /usr/bin/unshare -R "$guest" -w /work -S 65534 -G 65534 \
            /mps-desktop "$application" "${keys[@]}" Command-Q </dev/null
    ) >"$out/Trail.log" 2>&1 || { cat "$out/Trail.log" >&2; exit 1; }
    if [[ $(<"$out/Trail.log") != 'Application closed its document and quit' ||
          ! -s work/RESOURCE.FRK/$application || -L work/RESOURCE.FRK/$application ]]; then
        cat "$out/Trail.log" >&2
        echo 'PSoundApp failed to finish the document' >&2
        exit 1
    fi
    cp "work/RESOURCE.FRK/$application" "$out/Trail.rsrc"
}
