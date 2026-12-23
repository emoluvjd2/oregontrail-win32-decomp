# The disk catalog describes the application after its first run. A shared
# application opens read-only on System 6. Start the blank copy with that
# flag clear. AddKeyResource sets it after saving the registration.
first_use_info() {
    local saved=$1 initial=$2
    od -An -tu1 -v "$saved" | gawk '
        { for (i=1; i<=NF; i++) info[n++]=$i }
        END {
            if ((n!=16 && n!=32) || !and(info[9], 64)) exit 1
            info[9]=and(info[9], 255-64)
            for (i=0; i<n; i++) printf "%c", info[i]
        }
    ' >"$initial" || { echo 'Invalid Finder information for first use' >&2; exit 1; }
    touch -r "$saved" "$initial"
    chown 65534:65534 "$initial"
    chmod 644 "$initial"
}

# Run the freshly linked 1.0 application in a second, private guest.
# The game writes its registration. Keep the original Rez file for a first
# launch under System 6 and the registered copy for the whole-file check.
personalize() {
    local home=/tmp/first disk_header=84 allocation_start=2048 block_size=512
    local start=$((disk_header + allocation_start))
    local blank="$out/FirstUse"
    mkdir "$blank"
    cp "work/$application" "$blank/Trail.data"
    cp "work/RESOURCE.FRK/$application" "$blank/Trail.rsrc"
    cp --preserve=timestamps "$finder_file" "$blank/Finder.dat"

    install -d -m 755 "$home"
    # Read the private owner name as keystrokes for the startup dialog.
    # Reject unknown formats without echoing the field to the build log.
    gawk '
        /^data .MECC. \(4\)/ { owner=1; next }
        owner && /^[ \t]+\$"/ {
            quote=index($0, "\"")
            data=data substr($0,quote+1,length($0)-quote-1)
        }
        END {
            if (length(data)!=200 || data !~ /^[[:xdigit:]]+$/ || toupper(substr(data,193))!="000000E3") exit 1
            n=strtonum("0x" substr(data,1,2))
            if (n<1 || n>31 || substr(data,3+n*2,190-n*2)!~/^0+$/) exit 1
            for (i=0; i<n; i++) {
                key=xor(235,strtonum("0x" substr(data,3+i*2,2)))
                if (key<32 || key>126) exit 1
                printf "%c",key
            }
            print ""
        }
    ' work/text.r >"$home/keys" || { echo 'Unsupported 1.0 registration' >&2; exit 1; }
    chmod 444 "$home/keys"
    if [[ -n $se ]]; then
        source "$tools/se/register.sh"
        register_se
        return
    fi

    install -m 555 "$plus/mps-first" "$home"
    install -m 444 rom.bin "$home"
    install -d -o 65534 -g 65534 -m 755 "$home"/{tmp,work,work/RESOURCE.FRK,work/FINDER.DAT}
    install -p -o 65534 -g 65534 -m 644 "work/$application" "$home/work/"
    install -p -o 65534 -g 65534 -m 644 "work/RESOURCE.FRK/$application" "$home/work/RESOURCE.FRK/"
    install -p -o 65534 -g 65534 -m 644 "$finder_file" "$home/work/FINDER.DAT/$application"

    # The checked Disk Copy image stores System and Installer Script in
    # single HFS extents. Read those resource forks and the two boot blocks.
    local part=(if="$startup_disk" bs=65536 iflag=skip_bytes,count_bytes status=none)
    dd "${part[@]}" skip="$disk_header" count=1024 of="$home/boot"
    dd "${part[@]}" skip=$((start + 1403 * block_size)) count=500309 of="$home/font.rsrc"
    dd "${part[@]}" skip=$((start + 2419 * block_size)) count=45141 of="$home/installer.rsrc"

    chmod 444 "$home"/{boot,font.rsrc,installer.rsrc}

    echo 'Starting the 1.0 application for registration' >&2
    if ! (
        ulimit -c 0 -t 12 -f 4096
        timeout -k 2s 14s env -i HOME=/work MPW=/work TMPDIR=/tmp GOMAXPROCS=2 LANG=C \
            MPS_TIME="$mac_time" MPS_APP="$application" \
            /usr/bin/setpriv --no-new-privs --clear-groups \
            /usr/bin/unshare -R "$home" -w /work -S 65534 -G 65534 /mps-first </dev/null
    ) >/tmp/first.log 2>&1 || ! grep -Fxq 'Stopped after form disposal, application closed' /tmp/first.log; then
        echo 'The application did not finish registration' >&2
        exit 1
    fi
    product_dir=$home/work
    if ! cmp -s "$assets/Finder.dat" "$product_dir/FINDER.DAT/$application"; then
        echo 'The game did not restore the registered Finder information' >&2
        exit 1
    fi
    local fork="$product_dir/RESOURCE.FRK/$application"
    [[ -f $fork && -s $fork && ! -L $fork && -f $product_dir/$application && ! -L $product_dir/$application ]]
    cp "$fork" "$out/Trail.rsrc"
}
