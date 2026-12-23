# Read private artwork and data from the Macintosh resource map.
{ for (i = 1; i <= NF; i++) b[total++] = $i }

function word(p) { return 256 * b[p] + b[p+1] }
function longword(p) { return 65536 * word(p) + word(p+2) }
function fail(s) { print s > "/dev/stderr"; exit 1 }

# Lengths in the MPW global initializer have a variable number of bytes.
function lengthField(    n, v) {
    n = b[cursor++]
    if (n < 128) return n
    if (n < 192) return (n-128)*256 + b[cursor++]
    if (n < 224) { cursor += 2; return (n-192)*65536 + word(cursor-2) }
    if (n < 240) { cursor += 4; return longword(cursor-4) }
    v = lengthField()
    repeat = lengthField()
    return v
}
function globals(start,    header, end, dest, tag, count, gap, i, j) {
    header = start + longword(start + size["CODE",23] - 8)
    dest = -longword(header)
    cursor = header + longword(header+8)
    end = header + longword(header+12)
    while (cursor < end) {
        tag = b[cursor++]
        repeat = 1
        count = 2 * (tag % 16)
        if (!count) count = lengthField()
        if (!count) return
        gap = 2 * int(tag / 16)
        if (!gap) gap = lengthField()
        if (cursor+count*repeat > end || dest+(gap+count)*repeat > 0)
            fail("Invalid MPW initializer")
        for (i=0; i<repeat; i++) {
            dest += gap
            for (j=0; j<count; j++) a5[dest++] = b[cursor++]
        }
    }
    fail("Missing end of MPW initializer")
}
function resources(    map, types, i, p, kind, j, ref, id, pos) {
    map = longword(4)
    types = map + word(map+24)
    for (i=0; i<=word(types); i++) {
        p = types+2+8*i
        kind = sprintf("%c%c%c%c",b[p],b[p+1],b[p+2],b[p+3])
        for (j=0; j<=word(p+4); j++) {
            ref = types+word(p+6)+12*j
            id = word(ref)
            pos = longword(0) + longword(ref+4)%16777216
            data[kind,id] = pos+4
            size[kind,id] = longword(pos)
        }
    }
}

# A resource map groups entries by type. The asset stream itself interleaves
# dialogs, pictures and other artwork. Keep each contiguous run together so
# Rez can combine it with the newly linked programs. Source positions are
# used only to read the assets and find breaks, never as output addresses.
function artwork(expected,color,    out,map,types,names,i,p,kind,j,ref,id,refs,kinds,order,count,pos,end,previous) {
    map = longword(4)
    types = map + word(map+24)
    names = map + word(map+26)
    for (i=0; i<=word(types); i++) {
        p = types+2+8*i
        kind = sprintf("%c%c%c%c",b[p],b[p+1],b[p+2],b[p+3])
        if (kind=="CODE" || kind=="CDEF" || kind=="LDEF") continue
        for (j=0; j<=word(p+4); j++) {
            ref = types+word(p+6)+12*j
            pos = data[kind,word(ref)]
            refs[pos] = ref
            kinds[pos] = kind
        }
    }
    count = asorti(refs,order,"@ind_num_asc")
    if (count!=expected) fail("Unexpected number of assets")
    out = color ? "titles.r" : "controls.r"
    for (i=1; i<=count; i++) {
        pos = order[i]
        # Oregon Color starts with the title and legends. These are the
        # only two images with embedded palettes. The icons start the
        # other set, which also contains the shared color tables.
        if (color && kinds[pos]=="cicn" && out=="titles.r") {
            close(out)
            out = "graphics.r"
        }
        # Each resource has a four-byte length before its contents.
        if (i>1 && pos!=end+4) {
            close(out)
            if (previous=="CNTL") out = "icons.r"
            else if (previous=="icl4") out = "pictures.r"
            else if (previous=="MECC") out = "text.r"
            else if (previous=="WST#" || previous=="STR#") out = "extras.r"
            else fail("Unrecognized artwork group")
        }
        kind = kinds[pos]
        ref = refs[pos]
        id = word(ref)
        if ((kind,id) in compiled)
            printf "include \"%s\" \047%s\047 (%d);\n",compiled[kind,id],kind,id > out
        else
            asset(out,kind,id,ref,names)
        previous = kind
        end = pos + size[kind,id]
    }
    close(out)
}

function asset(out,kind,id,ref,names,    offset,name,k,flags,attrs,line) {
    offset = word(ref+2)
    if (offset!=65535) {
        for (k=1; k<=b[names+offset]; k++)
            name = name sprintf("%c",b[names+offset+k])
        attrs = ", \"" name "\""
    }
    flags = b[ref+4]
    if (and(flags,32)) attrs = attrs ", purgeable"
    if (and(flags,16)) attrs = attrs ", locked"
    if (and(flags,8)) attrs = attrs ", protected"
    if (and(flags,4)) attrs = attrs ", preload"
    # DeRez uses data statements for untyped resources. Keep the names,
    # attributes and private data together so the next build can pass a
    # few ordinary source files to Rez without reopening hundreds of files.
    printf "data \047%s\047 (%d%s) {\n", kind, id>=32768?id-65536:id, attrs > out
    for (k=0; k<size[kind,id]; k++) {
        line = line sprintf("%02X", b[data[kind,id]+k])
        if (k%16==15 || k+1==size[kind,id]) {
            printf "    $\"%s\"\n", line > out
            line = ""
        }
    }
    print "};" > out
}

# Save the named fields separately from the source templates. Sorting
# makes the extracted data stable between invocations of awk.
function save_fields(    token) {
    PROCINFO["sorted_in"] = "@ind_str_asc"
    for (token in replace)
        printf "%s\n%s%c", token, replace[token], 0 > "fields"
    close("fields")
}
