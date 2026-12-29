# Record the build for a Macintosh emulator.
#
# The ordinary build runs as usual. Each command it gives to one of Apple's
# tools is also written to a script, and each file a tool reads is copied to
# a folder. The folder becomes a disk image. On a Mac, ToolServer on that
# disk runs the script, so the same tools build the game again on Apple's own
# system software.

recording=1
record_command=
record_extra=()
# Checksums of the files on the disk and of the files the tools wrote.
declare -A disk_has=() disk_placed=() tool_made=() tool_touched=() record_skip=()

start_recording() {
    trail=$scratch/disk
    commands=$scratch/Build
    step_number=0
    mkdir -p "$trail"
    {
        echo '# Build The Oregon Trail. These are the commands of the Windows build.'
        echo 'Set Exit 1'
        echo 'Directory "{Trail}work:"'
    } >"$commands"
}

# Write one word of a command the way MPW reads it, into REPLY.
mac_word() {
    local word=$1
    if [[ $word == FS:MPW:* ]]; then
        REPLY="\"{Trail}MPW:${word#FS:MPW:}\""
    elif [[ $word =~ ^[A-Za-z0-9_.:=,%-]+$ ]]; then
        REPLY=$word
    elif [[ $word == *\'* ]]; then
        echo "Cannot record the word $word" >&2
        exit 1
    else
        REPLY="'$word'"
    fi
}

# The build works in the folder of the simulated Mac's disk.
checksums() { find MPW work -type f -exec sha256sum {} +; }

# A Mac file is up to three files here: its contents, a second fork in
# RESOURCE.FRK and its type in FINDER.DAT.
whole_file() {
    REPLY=${1/\/RESOURCE.FRK\//\/}
    REPLY=${REPLY/\/FINDER.DAT\//\/}
}

# Copy the files that this build supplied or changed since the last step.
# A file a tool wrote stays out: the Mac makes its own. The first version of
# a file goes straight to its place on the disk. A later version waits in the
# Stage folder, and the script copies it into place before the step.
sync_inputs() {
    local sum file whole folder name mac replaces_tool=
    local -A now=() changed=() contents=()
    local direct=() staged=() copies=()
    while read -r sum file; do
        file=${file#\*}
        now[$file]=$sum
        # The simulated Mac keeps a tool's second fork and file type in these.
        if [[ $file == *.rdump || $file == *.idump ]]; then continue; fi
        if [[ ${tool_made[$file]:-} == "$sum" || ${disk_has[$file]:-} == "$sum" ]]; then continue; fi
        whole_file "$file"
        changed[$REPLY]=1
        if [[ $file != */FINDER.DAT/* ]]; then contents[$REPLY]=1; fi
    done < <(checksums)
    for whole in "${!changed[@]}"; do
        if [[ ! -f $whole || -n ${record_skip[$whole]:-} ]]; then continue; fi
        # A new type for a file that a tool writes. The tool sets it on a Mac.
        if [[ -z ${contents[$whole]:-} && -n ${tool_touched[$whole]:-} ]]; then continue; fi
        folder=${whole%/*}
        name=${whole##*/}
        for file in "$whole" "$folder/RESOURCE.FRK/$name" "$folder/FINDER.DAT/$name"; do
            if [[ ! -f $file ]]; then continue; fi
            disk_has[$file]=${now[$file]}
            if [[ -z ${disk_placed[$whole]:-} && -z ${tool_touched[$whole]:-} ]]; then
                direct+=("$file")
            else
                staged+=("$file")
            fi
        done
        if [[ -n ${disk_placed[$whole]:-} || -n ${tool_touched[$whole]:-} ]]; then
            mac=${whole//\//:}
            copies+=("Duplicate -y \"{Trail}Stage:$step_number:$mac\" \"{Trail}$mac\"")
            if [[ $folder == MPW ]]; then replaces_tool=1; fi
        fi
        disk_placed[$whole]=1
    done
    # ToolServer keeps the tools it ran open. Flush closes them, so that the
    # second C compiler can take the place of the first.
    if [[ -n $replaces_tool ]]; then echo Flush >>"$commands"; fi
    if (( ${#copies[@]} )); then printf '%s\n' "${copies[@]}" >>"$commands"; fi
    # One copy for each group. Starting a program for every file is slow.
    if (( ${#direct[@]} )); then cp --parents -t "$trail" -- "${direct[@]}"; fi
    if (( ${#staged[@]} )); then
        mkdir -p "$trail/Stage/$step_number"
        cp --parents -t "$trail/Stage/$step_number" -- "${staged[@]}"
    fi
}

record_step() {
    local command=$1 word line
    shift
    step_number=$((step_number + 1))
    sync_inputs
    line=${record_command:-"\"{Trail}MPW:$command\""}
    for word in "${record_extra[@]}" "$@"; do
        mac_word "$word"
        line+=" $REPLY"
    done
    # Link prints a long map of the program. Keep it out of the log.
    if [[ " $* " == *' -map '* ]]; then line+=' > Dev:Null'; fi
    printf 'Echo %s %s\n%s\n' "$step_number" "$command" "$line" >>"$commands"
    record_command=
    record_extra=()
}

record_products() {
    local sum file
    while read -r sum file; do
        file=${file#\*}
        if [[ ${disk_has[$file]:-} == "$sum" || ${tool_made[$file]:-} == "$sum" ]]; then continue; fi
        tool_made[$file]=$sum
        file=${file%.rdump}
        whole_file "${file%.idump}"
        tool_touched[$REPLY]=1
    done < <(checksums)
}

# The build links two small tools of its own and runs them. Windows moves
# each one into the MPW folder first. The Mac runs it where Link wrote it.
record_tool() {
    record_skip[MPW/$1]=1
    record_command="\"{Trail}work:$1\""
}

# Windows sets the type of a file before Rez writes it. Rez sets it on a Mac.
record_type() { record_extra=(-t "${1:0:4}" -c "${1:4:4}"); }

finish_recording() {
    local part image
    # ToolServer runs the StartupTS file beside it as soon as it starts.
    for part in '' RESOURCE.FRK/ FINDER.DAT/; do
        if [[ -f $trail/MPW/${part}ToolServer ]]; then
            mkdir -p "$trail/$part"
            mv "$trail/MPW/${part}ToolServer" "$trail/${part}ToolServer"
        fi
    done
    mkdir -p "$trail/FINDER.DAT" "$trail/Results"
    {
        echo 'Duplicate -y Trail "{Trail}Results:Trail"'
        echo 'Echo Finished'
    } >>"$commands"
    cp "$commands" "$trail/Build"
    cp "$tools/StartupTS" "$trail/StartupTS"
    printf 'TEXTMPS \0\0\0\0\0\0\0\0' >"$trail/FINDER.DAT/Build"
    printf 'TEXTMPS \0\0\0\0\0\0\0\0' >"$trail/FINDER.DAT/StartupTS"
    image=$output/Trail.dsk
    "$simulator" --write-disk "$(cygpath -aw "$trail")" "$(cygpath -aw "$image")" Trail 20
    cp "$commands" "$out/Build.txt"
    echo "Wrote $image with $step_number steps for a Macintosh emulator."
}
