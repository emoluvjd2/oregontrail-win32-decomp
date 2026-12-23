# Assemble and link the CD application under System 7.0.1. The compiler
# used for the six game objects needs a newer processor than the SE.
# MPW for 68000 can build the three controls and the list tool here.
cd_commands() {
    local file='"Macintosh HD:Oregon Trail CD"' unit stamp v h position
    local flags='-case obj -model near -sym off'
    local attributes=(-code0 purgeable -ra Main=locked,preload)
    for unit in "${segments[@]:1}"; do attributes+=(-ra "$unit=purgeable"); done
    read -r v h < <(od --endian=big -An -j10 -N4 -td2 "$assets/Finder.dat")
    # The 1995 icon has no assigned location. SetFile rejects (-1,-1).
    position="-l $h,$v "
    if [[ $h == -1 && $v == -1 ]]; then position=; fi
    stamp=$(date -ur "$assets/Finder.dat" '+%m/%d/%y %H:%M:%S')
    {
        echo 'Set Commands ":,{ShellDirectory}"'
        echo 'Export Commands'
        echo 'Directory "{ShellDirectory}Source:"'
        echo 'Echo Starting'
        for unit in strings rows transfer background unpack; do
            echo "Asm $flags -o $unit.o $unit.a"
            echo "Echo $unit {Status}"
        done
        echo "Asm $flags -d configOnly -o completion.o callbacks.a"
        echo 'Echo completion {Status}'
        echo "Asm $flags -d timersOnly -o timers.o callbacks.a"
        echo 'Echo timers {Status}'
        echo "Asm $flags -o controls-data.o buttons.a"
        echo 'Echo controls-data {Status}'
        echo 'C32 -i "{ShellDirectory}Source:Headers:" -mbg off -o list.o make_list.c'
        echo 'Echo ListCompiler {Status}'
        echo 'Link -t MPST -c "MPS " -map -m MakeList -o MakeList list.o MacApp.lib Interface323.o'
        echo 'Echo ListLink {Status}'
        echo 'MakeList'
        echo 'Echo List {Status}'
        echo 'C -i : -mbg on -o controls.o controls.c'
        echo 'Echo Compiler {Status}'
        echo 'Lib -dm buttonUp,buttonDown -o procedures.o controls.o'
        echo 'Echo Librarian {Status}'
        echo 'Link -rt "CDEF=8" -m PAGECDEF -d -map -sg Page -o Page controls.o Runtime310.o Interface310.o'
        echo 'Echo Page {Status}'
        echo 'Link -rt "CDEF=14" -m INDEXCDEF -d -map -sg Index -o Index controls.o CInterface310.o Runtime310.o Interface310.o'
        echo 'Echo Index {Status}'
        echo 'Link -rt "CDEF=10" -m ICONPUSHBUTTON -d -map -sg Picture -o Picture procedures.o controls-data.o CInterface310.o Runtime310.o Interface310.o'
        echo 'Echo Picture {Status}'
        # Rez can build the artwork before the application's CODE exists.
        echo "Echo -n >$file"
        echo "SetFile -t APPL -c OTCD -a BI ${position}-d \"$stamp\" $file"
        echo 'Echo Created {Status}'
        echo "Rez -a -o $file artwork.r"
        echo 'Echo Resources {Status}'
        echo "Link -t APPL -c OTCD ${attributes[*]} -f -o Oregon strings.o globals.o dialogs.o completion.o config.o unpack.o main.o timers.o animator.o rows.o transfer.o background.o helpers.o Runtime323.o Interface323.o"
        echo 'Echo Link {Status}'
        echo "Rez -a -o $file messages.r"
        echo 'Echo messages {Status}'
        echo "Rez -a -ov -o $file cd.r"
        echo 'Echo cd {Status}'
        echo "Rez -a -o $file resident.r"
        echo 'Echo resident {Status}'
        echo 'Quit -y'
    } | tr '\n' '\r' >Startup
}

# Include the HFS resources straight from Link. The segment list used
# for Link also supplies the IDs for Rez's last pass, in reverse order.
cd_resources() {
    local id
    gawk -f "$tools/plus/pictures.awk" work/text.r work/pictures.r
    {
        echo '#include "application.r"'
        echo 'include "Page";'
        echo 'include "Index";'
        cat work/icons.r
        echo 'include "Picture";'
        cat work/{scene,mono,colors}.r
        include_effects
        cat work/script.r
        echo "read 'LDEF' (1) \"List\";"
    } >work/artwork.r
    { cat work/newart.r; echo 'include "Oregon";'; cat work/extras.r; } >work/cd.r
    {
        echo "change 'CODE' (0) to 'CODE' (0, locked, preload);"
        for ((id=${#segments[@]}; id>1; --id)); do
            echo "change 'CODE' ($id) to 'CODE' ($id, \"${segments[id-1]}\", locked, preload);"
        done
    } >work/resident.r
}

# The order of files on the startup disk affects the File Manager's
# cache. No part of the original application or its header goes here.
cd_volume() {
    local file
    make_volume
    cp "$shell_kit"/{shell,Rez}.rsrc .
    cd_commands
    for file in "$src"/*.a "$tools"/{buttons.a,make_list.c} \
        "$sources"/{controls.c,button_faces.h,artwork.r,messages.r,cd.r,resident.r} \
        "$controls"/{Types,Quickdraw,Memory,Resources,Controls,OSUtils}.h; do
        sed 's/\r$//' "$file" | tr '\n' '\r' >"${file##*/}"
    done
    cp "$sources"/*.inc .
    sed 's/\r$//' "$sources/controls.r" | tr '\n' '\r' >application.r
    cp "$assets/Sound5.rsrc" Sound5
    "$shell_kit/shell" putcd empty.hfs *.a *.inc controls.c [A-Z]*.h application.r \
        button_faces.h artwork.r messages.r cd.r resident.r make_list.c Sound5
    hmount empty.hfs
    for file in "$libs/MacApp.lib" "$sources"/{globals,dialogs,config,main,animator,helpers}.o \
        "$libs"/{Runtime323,Interface323,CInterface310,Interface310,Runtime310}.o; do
        hcopy -r "$file" ":MPW:Source:${file##*/}"
        hattrib -t 'OBJ ' -c 'MPS ' ":MPW:Source:${file##*/}"
    done
    hmkdir ':MPW:Source:Headers'
    for file in "$kit"/*.h; do
        hcopy -r "$file" ":MPW:Source:Headers:${file##*/}"
        hattrib -c 'MPS ' -t TEXT ":MPW:Source:Headers:${file##*/}"
    done
    humount
    for file in Asm Link Lib; do
        "$shell_kit/shell" tool empty.hfs ":MPW:$file" "$shell_kit/$file.rsrc" "$shell_kit/$file.data"
    done
    "$shell_kit/shell" tool empty.hfs :MPW:C "$controls/C.rsrc"
    "$shell_kit/shell" tool empty.hfs :MPW:C32 "$shell_kit/C32.rsrc"
}

cd_session() (
    local sources=$PWD/work
    source "$tools/se/boot.sh"
    mkdir /tmp/desktop
    mount -t tmpfs -o size=192m,mode=700,nosuid,nodev tmpfs /tmp/desktop
    cd /tmp/desktop
    export HOME=$PWD TZ=UTC
    cd_volume
    run_shell_project mac "$out/SE.log" strings rows transfer background unpack \
        completion timers controls-data ListCompiler ListLink List Compiler Librarian \
        Page Index Picture Created Resources Link messages cd resident
    "$shell_kit/shell" getcd final.hfs Trail.rsrc Trail.data
    install -m644 -o 65534 -g 65534 Trail.rsrc "$sources/RESOURCE.FRK/$application"
    install -m644 -o 65534 -g 65534 Trail.data "$sources/$application"
)

check_cd_kit() {
    check_shell_kit mac
    if [[ ! -f $shell_kit/rtc || $(stat -c %s "$shell_kit/rtc") != 256 ]]; then
        echo 'Supply the saved SE preferences in rtc. See tools/period/mac/se/README.md.' >&2
        exit 1
    fi
    check 4349298dd871ec0b334fa8debd61216ca1d11d9d14abae4a8d3684194699e69f "$shell_kit/Asm.data"
    check 5c3ac5ab0c4caaecb621be445c21acd4214c7e4c279dccb5d2a12826d0049da4 "$shell_kit/Link.data"
    check 5c3ac5ab0c4caaecb621be445c21acd4214c7e4c279dccb5d2a12826d0049da4 "$shell_kit/Lib.data"
    check 809866936a840cf224859709d3b8d615c565bbba7abac7e5228e968d087ac357 "$shell_kit/Asm.rsrc"
    check 89f25f10cf5bcc4f35b4e87dcda5097a31bff9e50cc9d7ff68c8b26ae5a0a1f5 "$shell_kit/C32.rsrc"
    check 605a21b1144528f44d3f73c460771ba9e929a72aabd4f612e76c5528ff3c5d67 "$shell_kit/Link.rsrc"
    check 09f5703660ecce377566baf69ecc2999c4590690cb94dc19c82547d27c037da6 "$shell_kit/Lib.rsrc"
}

build_cd_in_shell() {
    local application='Oregon Trail CD' mac_time
    if [[ $(head -c 8 "$assets/Finder.dat") != APPLOTCD ]]; then
        echo 'Expected a Macintosh CD application in Finder.dat' >&2
        exit 1
    fi
    cd_resources
    cd_session
    if [[ -n $editor_kit ]]; then
        edit_on_iici
        echo "Packaged $out/Trail.rsrc and $out/Trail.data"
        return
    fi
    install -p -o 65534 -g 65534 -m644 "$assets/Finder.dat" "work/FINDER.DAT/$application"
    mac_time=$(($(stat -c %Y "$assets/Finder.dat") + 2082844800))
    remove_effects
    cp "work/$application" "$out/Trail.data"
    echo "Packaged $out/Trail.rsrc and $out/Trail.data"
}
