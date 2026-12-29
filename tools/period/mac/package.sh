# Use the MacApp library in a private MPW tool, outside the game link.
make_list() {
    install -m 444 "$tools/make_list.c" "$libs/MacApp.lib" work/
    finder work/FINDER.DAT/MacApp.lib 'OBJ MPS !!!!!!!!'
    mpw runner C list.o -i FS:MPW:Headers: -mbg off -o list.o make_list.c
    mpw link Link MakeList.rdump -t MPST -c 'MPS ' -m MakeList -map -o MakeList list.o MacApp.lib Interface323.o > "$out/list.map"
    run_tool MakeList List
    [[ $(stat -c%s work/List) == 6 ]] || { echo 'Expected a six-byte LDEF' >&2; exit 1; }
}

# A Finder record selects binary resource output in the MPW emulator.
rez_file() {
    local name=$1 type=$2 source=$3
    finder "work/FINDER.DAT/$name" "${type}!!!!!!!!"
    chmod 644 "work/FINDER.DAT/$name"
    record_type "$type"
    mpw runner Rez "RESOURCE.FRK/$name" -o "$name" "$source"
}

package() {
    local application=Trail product_dir=work
    tool "$kit" Rez 'MPSTMPS '
    # Diskette 1.2 and the demo share the definitions of three dialogs.
    # Include each resource separately to preserve the order in each edition.
    if [[ -f work/about.r ]]; then
        rez_file AboutItems 'rsrcMPS ' about.r
    fi
    if [[ -n $state ]]; then
        source "$tools/stages/passes.sh"
        package_with_updates "$1"
    else
        package_once "$1"
    fi
    cp "$product_dir/$application" "$out/Trail.data"
    echo "Packaged $out/Trail.rsrc and $out/Trail.data"
}

# The resources of a file that Link wrote. Windows keeps them as Rez text.
# A Mac keeps them in the file, so a recorded build includes the file.
linked() {
    local name
    for name in "$@"; do
        if [[ -n $recording ]]; then echo "include \"$name\";"; else cat "work/$name.rdump"; fi
    done
}

# Page and Index belong with the controls, Picture with the button artwork.
application_start() {
    if [[ ! -f work/extras.r ]]; then linked Oregon; fi
    cat work/controls.r
    linked Page Index
    cat work/icons.r
    linked Picture
}

package_once() {
    # The 1.0 diskette starts with the application. Later editions store
    # the application between the text resources and the extra dialogs.
    {
        application_start
        cat work/pictures.r
        echo "read 'LDEF' (1) \"List\";"
        cat work/text.r
        if [[ -f work/extras.r ]]; then
            linked Oregon
            cat work/extras.r
        fi
    } >work/application.r
    chmod 444 work/application.r
    finder work/FINDER.DAT/application.r 'TEXTMPS !!!!!!!!'
    rez_file Trail "APPL$1" application.r
}
