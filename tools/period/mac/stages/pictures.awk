# The CD uses picture 256 alone on a monochrome screen. Install that
# picture with the diskette flags in the first pass. The second pass
# supplies both CD pictures and their final attributes.
BEGINFILE { group = ARGIND == 1 ? "messages" : "scene" }
ARGIND == 1 && /^data / {
    monochrome = /^data 'PICT' \(256,/
    if (monochrome) group = "newart"
}
ARGIND == 2 && /^data 'cctb'/ { group = "colors" }
ARGIND == 2 && /^data 'Scpt'/ { group = "script" }
{ print > ("work/" group ".r") }
ARGIND == 1 && monochrome {
    sub(/, purgeable\)/, ")")
    print > "work/mono.r"
}
