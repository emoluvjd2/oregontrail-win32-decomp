# CD application data and controls, supplied by the owner.
function message(name, displacement,    p, value, i) {
    p = -displacement
    for (i=1; i<=a5[p]; i++) value = value sprintf("%c",a5[p+i])
    replace["CD_MESSAGE(" name ")"] = "\"\\p" value "\""
}
function bitmap(name, offset,    p, i, value) {
    for (i=0; i<46; i++) {
        p = data["CDEF",10] + offset + i*6
        value = value (i?"\n":"") sprintf("    {0x%04x, 0x%04x, 0x%04x},",word(p),word(p+2),word(p+4))
    }
    replace["    CD_BITMAP(" name ")"] = value
}
END {
    resources()
    artwork(395)
    globals(data["CODE",23])
    # The CD's message fields are addressed relative to A5.
    message("setupDialogGetError", 0x372e)
    message("setupDialogReleaseError", 0x3712)
    message("pageTotalSuffix", 0x34aa)
    message("savedGameName", 0x32a4)
    message("wrongVersionMessage", 0x3288)
    message("savePrompt", 0x321e)
    message("confirmSavePrompt", 0x3206)
    message("exportPrompt", 0x2ee2)
    message("logName", 0x2ed2)
    message("dataFilesMissing", 0x20d4)
    message("editGetError", 0x20a4)
    message("editReleaseError", 0x208c)
    message("healthyText", 0x0c48)
    for (i=0; i<256; i++) {
        if (i) palette = palette (i%16 ? ", " : ",\n")
        palette = palette (i%16 ? "" : "    ") sprintf("%2d",a5[i-0x2312])
    }
    replace["    CD_PALETTE(paletteToNibble)"] = palette
    bitmap("buttonUp",1256)
    bitmap("buttonDown",1532)
    save_fields()
}
