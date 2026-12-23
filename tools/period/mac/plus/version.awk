# Recreate the earlier version label in the diskette draft. The revision
# number and both visible labels will be updated together by SetVersion.
# Keep the attribution from the owner's own release in both versions.
/^data 'vers' \(1, purgeable\) \{/ {
    reading = 1
    next
}
reading && /\$"/ {
    split($0, line, "\"")
    for (i = 1; i <= length(line[2]); i += 2)
        vers = vers sprintf("%c", strtonum("0x" substr(line[2], i, 2)))
    next
}
reading && /^}/ {
    reading = 0
    # Six bytes of version, stage and region precede two Pascal strings.
    shortLabel = substr(vers, 8, 3)
    longLabel = substr(vers, 12)
    if (substr(vers, 7, 1) != sprintf("%c", 3) || shortLabel != "1.2" ||
        substr(vers, 11, 1) != sprintf("%c", length(longLabel)) ||
        substr(longLabel, 1, 3) != shortLabel)
        exit 1
    suffix = substr(longLabel, 4)
    if (suffix !~ /^, / || suffix ~ /["\\[:cntrl:]]/)
        exit 1
    print "type 'vers' { byte; byte; byte; byte; integer; pstring; pstring; };"
    print "resource 'vers' (1, purgeable) {"
    print "    1, 0x10, 0x80, 0, 0, \"1.1\", \"1.1" suffix "\""
    print "};"
    count++
    next
}
!reading {print}
END { if (reading || count != 1) exit 1 }
