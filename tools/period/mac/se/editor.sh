# Edit the fresh CD application with the System 7.1 File Manager. Settings
# for PSoundApp and the open documents affect the resource map it saves.
check_editor_kit() {
    local file digest
    command -v hrename >/dev/null || { echo 'Missing hrename on the WSL host' >&2; exit 1; }
    for file in System.bin Finder.bin Editor.bin maciici.zip rtc; do
        [[ -s $editor_kit/$file ]] || { echo "Missing IIci input $file" >&2; exit 1; }
    done
    [[ -x $editor_kit/transfer && -x $editor_kit/shell && $(stat -c %s "$editor_kit/rtc") == 256 ]] ||
        { echo 'Check the IIci transfer utilities and clock settings.' >&2; exit 1; }

    # MacBinary has a 128-byte wrapper. Check the 69,481-byte fork without
    # its 256-byte header, which can include installation-specific data.
    # This covers the editor's 77 resources and both user SIZE records.
    digest=$(dd if="$editor_kit/Editor.bin" iflag=skip_bytes,count_bytes \
        skip=384 count=69225 status=none | sha256sum)
    if [[ ${digest%% *} != afff436cbd74d20e2fe3fe831256a6c1b425fcbb3925af5a5d5d04a9d4e8617f ]]; then
        echo 'Expected PSoundApp 1.1b3 with the IIci preferences. See se/README.md.' >&2
        exit 1
    fi
}

# The Finder opens each font suitcase when the Mac starts. MPW opens the
# project read-only. Opening the sound source from the Build menu lets it
# take the file number released by Startup when the script finishes.
editor_project() {
    local prefix folder file name
    # Keep this measured desktop session independent of directory order
    # and of any other files a developer happens to have in their tree.
    local documents=(
        CD.animator.c CD.application.h CD.application_data.c
        CD.background.a CD.button_faces.h CD.callbacks.a
        CD.config.c CD.controls.c CD.dialogs.c
        CD.game.h CD.game_state.h CD.main.c
        CD.model.h CD.pixel_tables.c CD.program.r
        CD.river.h CD.rows.a CD.strings.a
        CD.transfer.a CD.unpack.a CD.unpack_tables.h
        Disk.about.c Disk.about.r Disk.application.h
        Disk.application_data.c Disk.attract.c Disk.buy.c
        Disk.config.c Disk.config.h Disk.dialogs.c
        Disk.ending.c Disk.export.c Disk.files.c
        Disk.game.c Disk.hunt.c Disk.images.h
        Disk.init.c Disk.items.h Disk.journal.h
        Disk.journey.h Disk.main.c Disk.main.h
        Disk.management.c Disk.packets.c Disk.raft.c
        Disk.river.c
    )
    for prefix in CD Disk; do
        if [[ $prefix == CD ]]; then folder=$src; else folder=$src/../otmac12; fi
        for file in "$folder"/*.[achr]; do
            name=$prefix.${file##*/}
            [[ $name =~ ^(CD|Disk)\.[a-zA-Z0-9_]+\.[achr]$ ]] || continue
            sed 's/\r$//' "$file" | tr '\n' '\r' >"$name"
        done
    done
    {
        echo 'Set Commands ":,{ShellDirectory}"'
        echo 'Export Commands'
        echo 'Directory "{ShellDirectory}Source:"'
        echo 'Echo Starting'
        for name in "${documents[@]}"; do
            [[ -s $name ]] || { echo "Missing project source $name" >&2; exit 1; }
            echo "Open -r $name"
        done
        echo 'Echo Ready'
        echo "AddMenu Build 'Sound/Y' 'Open -r Disk.sound.c'"
    } | tr '\n' '\r' >Startup
    cp "$shell_kit"/{shell,Rez}.rsrc .
    "$shell_kit/shell" put desktop.hfs CD.* Disk.*
}

editor_disk() {
    local font
    truncate -s $(((40960-96)*512)) desktop.hfs
    hformat -l 'Macintosh HD' desktop.hfs
    hmkdir ':System Folder'
    hcopy -m "$editor_kit"/{System,Finder}.bin ':System Folder:'
    hmkdir ':System Folder:Fonts'
    for font in Chicago Courier Geneva Helvetica Monaco 'New York' Palatino Symbol Times; do
        hcopy -m "$editor_kit/fonts/$font.bin" ":System Folder:Fonts:$font"
    done
    hattrib -b ':System Folder'
    hcopy -m "$editor_kit/Editor.bin" ':PSoundApp'
    humount

    # A raw HFS catalog entry has two Finder records. For prepared media
    # with only the first record, the optional second record is empty.
    cp -p "$assets/Finder.dat" Finder.dat
    if [[ $(stat -c %s Finder.dat) == 16 ]]; then
        truncate -s 32 Finder.dat
        touch -r "$assets/Finder.dat" Finder.dat
    fi
    "$editor_kit/transfer" putcd desktop.hfs "$draft" Finder.dat
    hmount desktop.hfs
    hmkdir ':MPW'
    hmkdir ':MPW:Source'
    humount
    editor_project
    hmount desktop.hfs
    hrename ':MPW' ':Workbench'
    # Keep the game's folder closed in Finder. On the 1995 disc its
    # icon has no location yet. Opening the folder would assign one.
    hmkdir ':Applications'
    hrename ':Oregon Trail CD' ':Applications:Oregon Trail CD'
    humount

    # Use the same SCSI driver and boot blocks as the SE.
    chdman extracthd -i "$shell_kit/System.chd" -o desktop.raw -ib 49152
    head -c 1024 "$shell_kit/Startup.img" >>desktop.raw
    tail -c +1025 desktop.hfs >>desktop.raw
    chdman createhd -i desktop.raw -o System.chd -chs 640,4,16 -c none
}

run_editor() (
    local home=$PWD/guest
    prepare_se "$home" "$shell_kit" "$tools/se/editor.lua"
    install -m444 "$editor_kit/maciici.zip" "$home/roms/"
    install -m600 -o 65534 -g 65534 System.chd "$home/work/"
    install -d -m700 -o 65534 -g 65534 "$home/work/nvram/maciici"
    install -m600 -o 65534 -g 65534 "$editor_kit/rtc" "$home/work/nvram/maciici/"
    ulimit -c 0 -t 540 -f 65536
    timeout -k 3s 555s env -i SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        HOME=/work XDG_CONFIG_HOME=/work QT_QPA_PLATFORM=offscreen LD_LIBRARY_PATH=/lib \
        /usr/bin/setpriv --no-new-privs --clear-groups \
        /usr/bin/unshare -R "$home" -w /work -S 65534 -G 65534 \
        /mame maciici -ram 16M -rompath /roms -noreadconfig -video none -sound none \
        -nothrottle -skip_gameinfo -seconds_to_run 455 -window -hard System.chd \
        -plugins -pluginspath /plugins -plugin registration </dev/null
)

edit_on_iici() (
    local draft="$PWD/work/RESOURCE.FRK/$application"
    source "$tools/se/boot.sh"
    mkdir /tmp/editor
    mount -t tmpfs -o size=160m,mode=700,nosuid,nodev tmpfs /tmp/editor
    cd /tmp/editor
    export HOME=$PWD TZ=UTC
    editor_disk
    echo 'Opening the CD draft in PSoundApp on a Macintosh IIci'
    run_editor >"$out/Editor.log" 2>&1
    if ! grep -Fxq 'Closed PSoundApp' "$out/Editor.log"; then
        echo 'Could not finish the sound edit. See Editor.log.' >&2
        exit 1
    fi
    chdman extracthd -i guest/work/System.chd -o saved.raw
    dd if=saved.raw of=saved.hfs bs=512 skip=96 status=none
    "$editor_kit/shell" getedited saved.hfs "$out/Trail.rsrc" "$out/Trail.data"
    if [[ $(stat -c %s "$out/Trail.rsrc") -ge $(stat -c %s "$draft") ]]; then
        echo 'PSoundApp did not remove the temporary sounds.' >&2
        exit 1
    fi
)
