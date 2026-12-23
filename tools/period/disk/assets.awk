# MPW 3.1 stores A5 data in CODE 21. Decode only literal records, leaving
# the three pointer fixups to the linker. The diskette has no separate CD
# data files. The four-bit display palette and prompts are part of the game.
function diskGlobals(    base, limit, start, world, count, cursor, i, tag, n, off, j) {
    base = data["CODE",21]
    limit = base + size["CODE",21] - 8
    start = base + longword(limit)
    world = longword(start)
    count = word(start+8)
    cursor = start + 12
    for (i=0; i<count; i++) {
        tag = b[cursor++]
        n = tag == 16 ? b[cursor++] : tag
        off = word(cursor)
        cursor += 2
        if (tag == 0x60) continue
        if (tag > 16 || !n || off+n > world || cursor+n > limit)
            fail("Unexpected MPW initializer")
        for (j=0; j<n; j++) a5[off-world+j] = b[cursor++]
    }
    # Alignment is relative to the CODE payload. The demo's copy is odd.
    if (cursor + (cursor-base)%2 != limit) fail("Unexpected MPW stream size")
}

# Most prompts start with a Pascal length. The early version error ends in NUL.
function message(name, early, late,    p, n, cstring, i, value, c) {
    p = -(later ? late : early)
    if (!p) return
    cstring = name == "releaseVersionError"
    n = cstring ? 34 : a5[p++]
    for (i=0; i<n; i++) {
        c = a5[p+i]
        if (cstring && !c) break
        if (c < 32 || c > 126 || c == 34 || c == 92)
            fail("Invalid diskette prompt " name)
        value = value sprintf("%c",c)
    }
    if (!i) fail("Missing diskette prompt " name)
    replace["DISK_MESSAGE(" name ")"] = (cstring ? "\"" : "\"\\p") value "\""
}
function button(name, offset,    p, i, value) {
    for (i=0; i<46; i++) {
        p = data["CDEF",10] + offset + i*6
        value = value (i?"\n":"") sprintf("    {0x%04x, 0x%04x, 0x%04x},",word(p),word(p+2),word(p+4))
    }
    replace["    CD_BITMAP(" name ")"] = value
}

# Read just the displayed strings. The item types, positions and picture
# references are defined in about.r. DITL item numbers start at one.
function caption(id,item,name,    p,end,i,n,c,value) {
    p = data["DITL",id]
    end = p + size["DITL",id]
    if (!p || item > word(p)+1) fail("Missing item for " name)
    # The count is one less than the number of items. Each item has a
    # handle, a rectangle, a type and a Pascal string aligned to a word.
    p += 2
    for (i=1; i<item; i++) {
        if (p+14 > end) fail("Truncated dialog item before " name)
        n = b[p+13]
        p += 14 + n + n%2
    }
    if (p+14 > end) fail("Truncated dialog item for " name)
    n = b[p+13]
    if (!n || p+14+n > end || (b[p+12]!=4 && b[p+12]!=136))
        fail("Invalid dialog label " name)
    for (i=0; i<n; i++) {
        c = b[p+14+i]
        if (c<32 || c>126 || c==34 || c==92) fail("Invalid character in " name)
        value = value sprintf("%c",c)
    }
    printf "#define %s \"%s\"\n", name, value > "captions.r"
}

# Each dialog uses the same ID for its list, colors and editor record.
function dialog(id) {
    compiled["DITL",id] = compiled["DLGX",id] = "AboutItems"
    compiled["dctb",id] = compiled["ictb",id] = "AboutItems"
}

END {
    resources()
    if (later) {
        dialog(2001)
        dialog(2006)
        dialog(2101)
        caption(2001,1,"okText")
        caption(2001,3,"titleText")
        caption(2001,4,"versionText")
        caption(2001,5,"copyrightText")
        caption(2001,12,"panelText")
        caption(2006,7,"quitText")
        caption(2006,8,"namePrompt")
        caption(2006,9,"nameLabel")
        close("captions.r")
    }
    artwork(later ? 389 : 369)
    diskGlobals()
    # A5 displacements for diskette 1.0 and the shared 1.2/1.3 program.
    message("registrationCaption",0x3158,0x34f8)
    message("releaseUserError",0x313a,0x3478)
    message("releaseVersionError",0x310c,0)
    message("changeKeyError",0x30e6,0x34c8)
    message("updateKeyError",0x30c4,0x34a6)
    message("pageTotalSuffix",0x2d40,0x30a8)
    message("savedGameName",0x2b52,0x2eb6)
    message("savePrompt",0x2b14,0x2e30)
    message("confirmSavePrompt",0x2aec,0x2e18)
    message("exportPrompt",0x27e8,0x2b16)
    message("logName",0x27d8,0x2b06)
    message("setupGetError",0,0x3458)
    message("setupReleaseError",0,0x343e)
    message("personalizeCaption",0,0x34e4)
    message("unlockCaption",0,0x34d6)
    message("wrongVersionMessage",0,0x2e9a)
    message("editGetError",0,0x203a)
    message("editReleaseError",0,0x2022)
    for (i=0; i<256; i++) {
        if (i) palette = palette (i%16 ? ", " : ",\n")
        pixel = a5[i-(later ? 0x228a : 0x1f6e)]
        if (pixel > 15) fail("Invalid four-bit palette")
        palette = palette (i%16 ? "" : "    ") sprintf("%2d",pixel)
    }
    replace["    DISK_PALETTE(paletteToNibble)"] = palette
    button("buttonUp",1256)
    button("buttonDown",1532)
    save_fields()
}
