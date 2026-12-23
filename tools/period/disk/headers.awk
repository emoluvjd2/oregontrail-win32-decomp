# Build private CIncludes for MPW C 3.1. The game used a mix of older
# Toolbox interfaces and System 7 calls. Read the declarations from the
# supplied SDKs, keeping the original carriage returns.
function readfile(path,    data) {
    if ((getline data < path) != 1) fail("Cannot read " path)
    close(path)
    return data
}
function extract(s, pattern) {
    if (!match(s,pattern)) fail("Missing SDK declaration " pattern)
    return substr(s,RSTART,RLENGTH)
}
function change(header, pattern, value,    s) {
    s = headers[header]
    if (!match(s,pattern)) fail("Missing " pattern " in " header)
    headers[header] = substr(s,1,RSTART-1) value substr(s,RSTART+RLENGTH)
}
function fail(s) { print s > "/dev/stderr"; exit 1 }
function newer(name) { return readfile(kit "/" name "323.h") }
function upgrade(names,    indexList, n, i, name) {
    n = split(names, indexList)
    for (i=1; i<=n; i++) {
        name = indexList[i]
        headers[name] = newer(name)
        headers[name] = gensub(/\<__([AD][0-7])\>/, "\\1", "g", headers[name])
    }
}
# Apple supplied these Toolbox inlines in the Pascal interfaces. Adapt
# each declaration to the C syntax recognized by the older compiler.
function inlines(header, names,    unit, list, n, i, name, entry, trap, c) {
    unit = readfile(kit "/" header "323.p")
    n = split(names, list)
    for (i=1; i<=n; i++) {
        name = list[i]
        entry = extract(unit, "(PROCEDURE|FUNCTION) " name "[^;]*;[[:space:]]+INLINE [^;]+;")
        trap = extract(entry, "[$][0-9A-F,$]+")
        gsub(/[$]/, "0x", trap)
        c = extract(headers[header], "pascal (void|OSErr) " name "[(][^;]*[)]")
        change(header, "pascal (void|OSErr) " name "[(][^;]*[)];", c " = {" trap "};")
    }
}
BEGIN {
    RS = "\0"
    for (i=1; i<ARGC; i++) {
        name = ARGV[i]
        sub(/^.*\//, "", name)
        if (name ~ /323\.h$/) continue
        sub(/\.h$/, "", name)
        headers[name] = readfile(ARGV[i])
    }
    display = profile == "display"
    main = profile == "main"
    init = profile == "init" || main
    files = profile == "files" || init
    if (profile != "base")
        inlines("Memory", "HPurge HNoPurge HLock HUnlock MoveHHi DisposPtr DisposHandle" (display ? " ResrvMem EmptyHandle" : ""))
    if (profile != "base" && profile != "memory") {
        upgrade("Types AppleTalk")
        change("OSUtils", "pascal long SetCurrentA5[(]void[)][^;]*;", extract(newer("OSUtils"), "long SetCurrentA5[(]void[)][^;]*;"))
        change("Memory", "pascal OSErr MemError[(]void[)][^;]*;", extract(newer("Memory"), "#define MemError[(][)][^\r]*"))
    }
    if (files)
        upgrade("StandardFile AppleEvents Notification EPPC PPCToolBox Processes Aliases Desk")
    # Config, Files and Init share the same System 7 file specification.
    if (files || profile == "config") {
        block = extract(newer("Files"), "struct FSSpec [{].*typedef FSSpecPtr FSSpecArrayPtr;")
        headers["Files"] = gensub(/^(.*)#endif/, "\\1" block "\r#endif", 1, headers["Files"])
    }
    if (init) {
        upgrade("Traps GestaltEqu")
        headers["Memory"] = headers["Memory"] "\r" extract(newer("Memory"), "#define ApplicationZone[(][)][^\r]*") "\r"
        inlines("Memory", "MoreMasters MaxApplZone SetGrowZone")
        inlines("Retrace", "VInstall VRemove")
    }
    if (main) {
        change("Memory", "pascal Handle GZSaveHnd[(]void[)][^;]*;", extract(newer("Memory"), "#define GZSaveHnd[(][)][^\r]*"))
        change("OSUtils", "pascal long SetA5[(]long newA5[)]", "long SetA5(long newA5)")
        if (later) {
            headers["DiskInit"] = headers["DiskInit"] "\r" extract(newer("Power"), "pascal void EnableIdle[(]void[)][^;]*;") "\r" extract(newer("Power"), "pascal void DisableIdle[(]void[)][^;]*;") "\r"
        }
    }
    if (display) {
        headers["Lists"] = newer("Lists")
        if (later) headers["QDOffscreen"] = newer("QDOffscreen")
    }
    for (name in headers) printf "%s", headers[name] > (dest "/" name ".h")
    exit
}
