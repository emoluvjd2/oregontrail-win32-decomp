# Link's output lists the segment number before the first double quote
# and the segment name between quotes. Main (1) is already resident.
BEGIN { FS = "\"" }
/^data 'CODE'/ {
    if (!match($1, /\(([0-9]+),/, field)) exit 1
    id = field[1]+0
    if (id > 1) name[id] = $2
}
END {
    if (!length(name)) exit 1
    print "change 'CODE' (0) to 'CODE' (0, locked, preload);"
    for (id=length(name)+1; id>1; id--) {
        if (!(id in name) || !length(name[id])) exit 1
        printf "change 'CODE' (%d) to 'CODE' (%d, \"%s\", locked, preload);\n", id, id, name[id]
    }
}
