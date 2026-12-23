# Read the named data fields extracted for this edition. Multiline values
# (the display palette and button art) end at a NUL, just like the strings.
BEGIN {
    RS = "\0"
    while ((getline record < fields) > 0) {
        splitAt = index(record,"\n")
        if (!splitAt) exit 1
        replace[substr(record,1,splitAt-1)] = substr(record,splitAt+1)
    }
    close(fields)
    RS = "\n"
}
FNR == 1 {
    file = FILENAME
    sub(/^.*\//, "", file)
}
{
    sub(/\r$/, "")
    if ($0 ~ /(CD|DISK)_(MESSAGE|BITMAP|PALETTE)\(/) {
        for (token in replace) {
            pos = index($0,token)
            if (pos) {
                $0 = substr($0,1,pos-1) replace[token] substr($0,pos+length(token))
                delete replace[token]
            }
        }
        if ($0 ~ /(CD|DISK)_(MESSAGE|BITMAP|PALETTE)\(/) {
            print "Missing data field in " file > "/dev/stderr"
            exit 1
        }
    }
    print > ("work/" file)
}
END {
    if (length(replace)) {
        print "Unused data fields in " fields > "/dev/stderr"
        exit 1
    }
}
