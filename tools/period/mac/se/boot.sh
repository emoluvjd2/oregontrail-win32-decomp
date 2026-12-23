# Boot an isolated Macintosh SE. Only the temporary disk images and
# this run's keyboard and mouse controller are visible to the emulator.
prepare_se() {
    local home=$1 se=$2 controller=$3 model=${4:-macse} file
    install -d -m 755 "$home"/{dev,lib,lib64,plugins/registration} "$home/roms/$model"
    for file in null urandom zero; do
        touch "$home/dev/$file"
        mount --bind "/dev/$file" "$home/dev/$file"
    done
    for file in lib lib64 mame; do
        if [[ $file == mame ]]; then touch "$home/$file"; fi
        mount --bind "$se/emulator/$file" "$home/$file"
        mount -o remount,bind,ro,nosuid,nodev "$home/$file"
    done
    if [[ $model == macsefd ]]; then
        install -m 444 "$se/be06e171.rom" "$home/roms/$model/"
    else
        install -m 444 "$se/macse.rom" "$home/roms/$model/"
    fi
    # Use a startup plugin. The autoboot script option in MAME 0.242
    # sometimes crashes the emulator on exit, even with a one-line script.
    install -m 444 "$se/emulator/plugins/boot.lua" "$home/plugins/"
    install -m 444 "$tools/se/"{init.lua,plugin.json} "$home/plugins/registration/"
    install -m 444 "$controller" "$home/plugins/registration/register.lua"
    install -d -o 65534 -g 65534 -m 700 "$home"/{work,tmp}
}

# The time limit in emulated seconds bounds a stalled guest independently
# of how quickly this computer runs MAME.
run_se() (
    local home=$1 seconds=$2 model=${3:-macse}
    ulimit -c 0 -t 250 -f 65536 || exit 1
    timeout -k 3s 270s env -i SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        HOME=/work XDG_CONFIG_HOME=/work QT_QPA_PLATFORM=offscreen LD_LIBRARY_PATH=/lib \
        /usr/bin/setpriv --no-new-privs --clear-groups \
        /usr/bin/unshare -R "$home" -w /work -S 65534 -G 65534 \
        /mame "$model" -rompath /roms -noreadconfig -video none -sound none \
        -nothrottle -skip_gameinfo -seconds_to_run "$seconds" -window -hard System.chd \
        -plugins -pluginspath /plugins -plugin registration </dev/null
)
