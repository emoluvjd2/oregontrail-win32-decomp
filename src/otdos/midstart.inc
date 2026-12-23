; The driver and instrument bank are far pointers.  MIDPAK function
; 710h takes the driver in BX:CX and the bank in DX:SI.  Leave the
; result in AX for LoadMusicDriver.  Zero means the driver started.
CPROC   BootstrapMidPak
        ARG     driverOff:WORD, driverSeg:WORD, bankOff:WORD, bankSeg:WORD
        PENTER  0
        PushCREGS

        mov     bx,[driverSeg]
        mov     cx,[driverOff]
        mov     dx,[bankSeg]
        mov     si,[bankOff]
        mov     ax,710h
        int     66h

        PopCREGS
        PLEAVE
        ret
        endp
