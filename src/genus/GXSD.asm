; Display setup, version number and the data shared by the whole Kernel.
;
; A display number names a resolution. Numbers 0 to 9 are standard modes, 10 to 35
; belong to particular cards and 36 to 40 are VESA. Several of them can use the same
; entry in modeRecords.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxPixelAddr04:far
	extrn gxPixelAddr06:far
	extrn gxPixelAddr0d:far
	extrn gxPixelAddr10:far
	extrn gxPixelAddr13:far
	extrn gxPixelAddr29:far
	extrn gxPixelAddr2d:far
	extrn gxPixelAddr30:far
	extrn gxPixelAddr38:far
	extrn gxPixelAddrHgc:far
	extrn gxQueryChipSet:far
	.data
	public gxDisp
	public gxKDisp
	public gxMode
	public gxPage
	public gxChipSet
	public gxWinGran
	public gxRowBytes
	public gxHBuff
	public gxBuffer
	public gxBufMax
	public gxBufPtr
	public gxBufLock
	public gxHandle
	public gxFile_H
	public gxFile_L
	public gxTTicks
	public gx1000th
	public gxTMode
	public gxMCheck
	public gxRCheck
	public gxKCheck
	public gxEMMDev
	public gxXMMDev
	public gxDMMDev
	public gxDosLib
	public gxFMPtr
	public gxFFPtr
	public gxFAPtr
	public gxPIInit
	public gxGIInit
	public gxVDInit
	public gxDVInit
	public gxCDInit
	public gxDDInit
	public gxCSInit
	public gxOverscan

	db	' GX Kernel  2.02 GX Development Series Copyright (c) Genus Microprogramming, Inc. 1988-92 '
	db	'All Rights Reserved. Christopher A. Howard', 0

; The current display. gxDisp is the caller's display number and gxKDisp the
; matching entry in modeRecords. Both start at -1, meaning none selected.
gxDisp		dw	-1
gxKDisp		dw	-1
gxMode		dw	-1
gxPage		dw	0
gxChipSet	dw	0
gxWinGran	dw	1
gxRowBytes	dw	0			; new in 2.02

; Scratch space for BIOS and file headers.
gxHBuff		db	256 dup (0)

; The built-in file buffer and its state. See gxSB.
gxBuffer	db	4096 dup (0)
gxBufMax	dw	4096
gxBufPtr	dd	gxBuffer
gxBufLock	db	0			; new in 2.02
gxHandle	dw	-1
gxFile_H	dw	0
gxFile_L	dw	0

; Timer and settings.
gxTTicks	dd	0
gx1000th	dw	1024
gxTMode		dw	-1
gxMCheck	dw	1
gxRCheck	dw	0
gxKCheck	dw	0
gxEMMDev	db	'EMMXXXX0'
gxXMMDev	db	0
gxDMMDev	db	0
gxDosLib	db	256 dup (0)

; Replacement memory routines supplied by the program.
gxFMPtr		dd	0
gxFFPtr		dd	0
gxFAPtr		dd	0

; Each large module fills its jump offsets into modeRecords once, then sets
; its flag here.
gxPIInit	db	0
gxGIInit	db	0
gxVDInit	db	0
gxDVInit	db	0
gxCDInit	db	0
gxDDInit	db	0
gxCSInit	db	0
gxOverscan	db	0			; new in 2.02

; One record for each kind of display memory. The six words at the end hold
; the jump offsets for PI, GI, VD, DV, CD and DD in that order.
ModeRecord macro number, title, kind, biosMode, bits, wide, high, rowBytes, planes, pages, segAddr, pageSize, palette, pixelAddr
	local	first
first	=	$
	db	number, '&title'
	db	first + 20 - $ dup (' ')
	db	0, kind, biosMode, bits
	dw	wide, high, rowBytes
	db	planes, pages
	dw	segAddr, pageSize, palette
	dd	pixelAddr
	dw	6 dup (0)
	endm
modeRecords label byte
	ModeRecord 0, <CGA 320x200x4>, 1, 4h, 2, 320, 200, 80, 1, 1, 0B800h, 0h, 1, gxPixelAddr04
	ModeRecord 1, <CGA 640x200x2>, 0, 6h, 1, 640, 200, 80, 1, 1, 0B800h, 0h, 2, gxPixelAddr06
	ModeRecord 2, <EGA 320x200x16>, 2, 0Dh, 1, 320, 200, 40, 4, 8, 0A000h, 2000h, 3, gxPixelAddr0D
	ModeRecord 3, <EGA 640x200x16>, 2, 0Eh, 1, 640, 200, 80, 4, 4, 0A000h, 4000h, 3, gxPixelAddr10
	ModeRecord 4, <EGA 640x350x2>, 0, 0Fh, 1, 640, 350, 80, 1, 2, 0A000h, 8000h, 0, gxPixelAddr10
	ModeRecord 5, <EGA 640x350x16>, 2, 10h, 1, 640, 350, 80, 4, 2, 0A000h, 8000h, 3, gxPixelAddr10
	ModeRecord 6, <VGA 640x480x2>, 0, 11h, 1, 640, 480, 80, 1, 1, 0A000h, 0h, 0, gxPixelAddr10
	ModeRecord 7, <VGA 640x480x16>, 2, 12h, 1, 640, 480, 80, 4, 1, 0A000h, 0h, 4, gxPixelAddr10
	ModeRecord 8, <VGA 320x200x256>, 3, 13h, 8, 320, 200, 320, 1, 1, 0A000h, 0h, 5, gxPixelAddr13
	ModeRecord 9, <Hercules 720x348x2>, 0, 0h, 1, 720, 348, 90, 1, 2, 0B000h, 8000h, 0, gxPixelAddrHGC
	ModeRecord 11, <Tseng 640x350x256>, 3, 2Dh, 8, 640, 350, 640, 1, 1, 0A000h, 0h, 5, gxPixelAddr2D
	ModeRecord 15, <Paradise 800x600x2>, 0, 59h, 1, 800, 600, 100, 1, 1, 0A000h, 0h, 0, gxPixelAddr29
	ModeRecord 36, <VESA 640x400x256>, 3, 0h, 8, 640, 400, 640, 1, 1, 0A000h, 0h, 5, gxPixelAddr2D
	ModeRecord 37, <VESA 640x480x256>, 3, 1h, 8, 640, 480, 640, 1, 1, 0A000h, 0h, 5, gxPixelAddr2D
	ModeRecord 38, <VESA 800x600x16>, 2, 2h, 1, 800, 600, 100, 4, 1, 0A000h, 0h, 4, gxPixelAddr29
	ModeRecord 39, <VESA 800x600x256>, 3, 3h, 8, 800, 600, 800, 1, 1, 0A000h, 0h, 5, gxPixelAddr30
	ModeRecord 40, <VESA 1024x768x256>, 3, 5h, 8, 1024, 768, 1024, 1, 1, 0A000h, 0h, 5, gxPixelAddr38

; The same resolution has a different BIOS mode on each make of card. The last
; five display numbers are the VESA ones. gxMapToOEM looks up the chipset and
; VESA number to find the card's own display number.
TSENG3000	equ	1
PARADISE	equ	2
VIDEO7		equ	3
ATI		equ	4
TSENG4000	equ	5
TRIDENT		equ	6
VESA		equ	7
DisplayMap macro display, chipset, vesaDisplay, modeRecord, biosMode
	db	display, chipset, vesaDisplay, modeRecord
	dw	biosMode
	endm
displayMaps label byte
	DisplayMap 0, 0, 0, 0, 4h
	DisplayMap 1, 0, 1, 1, 6h
	DisplayMap 2, 0, 2, 2, 0Dh
	DisplayMap 3, 0, 3, 3, 0Eh
	DisplayMap 4, 0, 4, 4, 0Fh
	DisplayMap 5, 0, 5, 5, 10h
	DisplayMap 6, 0, 6, 6, 11h
	DisplayMap 7, 0, 7, 7, 12h
	DisplayMap 8, 0, 8, 8, 13h
	DisplayMap 9, 0, 9, 9, 0h
	DisplayMap 10, TSENG3000, 38, 14, 29h
	DisplayMap 11, TSENG3000, 11, 10, 2Dh
	DisplayMap 12, TSENG3000, 37, 13, 2Eh
	DisplayMap 13, TSENG3000, 39, 15, 30h
	DisplayMap 10, TSENG4000, 38, 14, 29h
	DisplayMap 12, TSENG4000, 37, 13, 2Eh
	DisplayMap 13, TSENG4000, 39, 15, 30h
	DisplayMap 26, TSENG4000, 40, 16, 38h
	DisplayMap 14, PARADISE, 38, 14, 58h
	DisplayMap 15, PARADISE, 15, 11, 59h
	DisplayMap 16, PARADISE, 36, 12, 5Eh
	DisplayMap 17, PARADISE, 37, 13, 5Fh
	DisplayMap 27, PARADISE, 39, 15, 5Ch
	DisplayMap 28, PARADISE, 40, 16, 60h
	DisplayMap 18, VIDEO7, 38, 14, 16h
	DisplayMap 19, VIDEO7, 36, 12, 1Ah
	DisplayMap 20, VIDEO7, 37, 13, 1Bh
	DisplayMap 21, VIDEO7, 39, 15, 1Dh
	DisplayMap 29, VIDEO7, 40, 16, 1Eh
	DisplayMap 22, ATI, 38, 14, 54h
	DisplayMap 23, ATI, 36, 12, 61h
	DisplayMap 24, ATI, 37, 13, 62h
	DisplayMap 25, ATI, 39, 15, 63h
	DisplayMap 30, ATI, 40, 16, 64h
	DisplayMap 31, TRIDENT, 38, 14, 5Bh
	DisplayMap 32, TRIDENT, 36, 12, 5Ch
	DisplayMap 33, TRIDENT, 37, 13, 5Dh
	DisplayMap 34, TRIDENT, 39, 15, 5Eh
	DisplayMap 35, TRIDENT, 40, 16, 62h
	DisplayMap 36, VESA, 36, 12, 100h
	DisplayMap 37, VESA, 37, 13, 101h
	DisplayMap 38, VESA, 38, 14, 102h
	DisplayMap 39, VESA, 39, 15, 103h
	DisplayMap 40, VESA, 40, 16, 105h

; Timing values for the 12 registers of the Hercules display controller.
hercGraphics	db	35h, 2Dh, 2Eh, 7h, 5Bh, 2h, 57h, 57h, 2h, 3h, 0h, 0h
hercText	db	61h, 50h, 52h, 0Fh, 19h, 6h, 19h, 19h, 2h, 0Dh, 0Bh, 0Ch


	.code
	public gxGetBIOSMode
	public gxGetDisplay
	public gxGetDisplayInfo
	public gxGetDispStruc
	public gxGetMode
	public gxGetModeStruc
	public gxGetVersion
	public gxMapToKernel
	public gxMapToOEM
	public gxMapToVESA
	public gxModeCheck
	public gxRetraceCheck
	public gxSetBIOSMode
	public gxSetDisplay
	public gxSetHerc
	public gxSetMode

; Find the card's own number for a VESA display.
gxMapToOEM proc far uses ds es si di, vesaDisplay:word, chipset:word
	local	result:word
	LoadData
	mov	ax, vesaDisplay
	cmp	ax, 24h
	jb	BadDisplay
CheckUpper::
	cmp	ax, 28h
	jbe	Search
BadDisplay:
	mov	result, -6
	jmp	short Finish
Search:
	mov	si, offset displayMaps
	mov	bx, chipset
	mov	cx, 2Ch
TryEntry:
	cmp	bl, [si+1]
	jne	NextEntry
	cmp	al, [si+2]
	jne	NextEntry
	mov	al, [si]
	xor	ah, ah
	mov	result, ax
	jmp	short Finish
NextEntry:
	add	si, 6
	loop	TryEntry
	mov	result, -6
Finish:
	mov	ax, result
	ret
gxMapToOEM endp

; Find the VESA number for one of a card's own displays.
gxMapToVESA proc far uses ds es si di, unused:word, display:word
	local	result:word
	LoadData
	mov	ax, display
	cmp	ax, 24h
	jb	LookUp
	mov	result, -6
	jmp	short Finish
LookUp:
	push	ax
	call	gxGetModeStruc
	jae	Found
	mov	result, ax
	jmp	short Finish
Found:
	mov	es, dx
	mov	di, ax
	mov	al, es:[di+2]
	xor	ah, ah
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxMapToVESA endp

; Find the entry in modeRecords for a display.
gxMapToKernel proc far uses ds es si di, display:word
	local	result:word
	LoadData
	push	display
	call	gxGetModeStruc
	jae	Found
	mov	result, -999
	jmp	short Finish
Found:
	mov	es, dx
	mov	di, ax
	mov	al, es:[di+3]
	xor	ah, ah
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxMapToKernel endp

; Return the address of a displayMaps entry in DX:AX. Carry marks an error.
gxGetModeStruc proc far uses ds es si di, display:word
	local	result:word
	LoadData
	mov	ax, display
	cmp	ax, 28h
	jbe	Search
	mov	result, -6
	stc
	jmp	short Finish
Search:
	mov	si, offset displayMaps
	mov	cx, 2Ch
TryEntry:
	cmp	al, [si]
	je	Found
	add	si, 6
	loop	TryEntry
	mov	result, -999
	stc
	jmp	short Finish
Found:
	mov	dx, ds
	mov	ax, si
	mov	result, ax
	clc
Finish:
	mov	ax, result
	ret
gxGetModeStruc endp

; Return the address of a modeRecords entry in DX:AX. Carry marks an error.
gxGetDispStruc proc far uses ds es si di, display:word
	local	result:word
	LoadData
	mov	ax, display
	cmp	ax, 28h
	jbe	LookUp
	mov	result, -6
	stc
	jmp	short Finish
LookUp:
	push	ax
	call	gxGetModeStruc
	jae	FindRecord
	mov	result, ax
	stc
	jmp	short Finish
FindRecord:
	mov	es, dx
	mov	di, ax
	mov	si, offset modeRecords
	mov	al, 36h
	mul	byte ptr es:[di+3]
	add	si, ax
	mov	al, es:[di+2]
	cmp	al, [si+dispNumber]
	je	RecordFound
	mov	result, -999
	stc
	jmp	short Finish
RecordFound:
	mov	dx, ds
	mov	ax, si
	mov	result, ax
	clc
Finish:
	mov	ax, result
	ret
gxGetDispStruc endp

gxGetBIOSMode proc far uses ds es si di
	local	result:word
	LoadData
	cmp	word ptr gxChipSet, 7
	jne	StandardBIOS
	mov	ah, 4Fh
	mov	al, 3
	int	10h
	xchg	ax, bx
	cmp	bx, 4Fh
	je	StoreMode
	mov	ax, 0FFD8h
	jmp	short Finish
StandardBIOS:
	push	bp
	mov	ah, 0Fh
	int	10h
	pop	bp
	and	ax, 7Fh
StoreMode:
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxGetBIOSMode endp

; Modes above 0FFh need a VESA BIOS.
gxSetBIOSMode proc far uses ds es si di, biosMode:word
	local	result:word
	LoadData
	mov	ax, biosMode
	or	ah, ah
	je	StandardMode
	cmp	word ptr gxChipSet, 7
	je	VesaMode
	mov	result, -6
	jmp	short Finish
VesaMode:
	mov	bx, ax
	mov	ah, 4Fh
	mov	al, 2
	int	10h
	cmp	ax, 4Fh
	je	Success
	mov	result, -40
	jmp	short Finish
StandardMode:
	push	bp
	mov	ah, 0
	int	10h
	pop	bp
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxSetBIOSMode endp

; Report version 2.02.
gxGetVersion proc far uses ds es si di, major:dword, minor:dword
	local	result:word
	LoadData
	les	di, major
	mov	word ptr es:[di], 2
	les	di, minor
	mov	word ptr es:[di], 2
	mov	result, 0
	mov	ax, result
	ret
gxGetVersion endp

; Select a display without changing the video mode yet.
gxSetDisplay proc far uses ds es si di, display:word
	local	result:word
	local	chipset:word
	local	vesaRowBytes:word
	LoadData
	mov	vesaRowBytes, 0
	mov	si, display
	cmp	si, 28h
	jbe	CheckChipset
	mov	result, -6
	jmp	Finish
CheckChipset:
	mov	ax, word ptr gxChipSet
	mov	chipset, ax
	cmp	si, 9
	ja	NeedChipset
	jmp	SaveSelection
NeedChipset:
	cmp	ax, 0
	jg	CheckVesa
	call	gxQueryChipSet
	cmp	ax, 0
	jg	CheckVesa
	mov	result, -34
	jmp	Finish
CheckVesa:
	mov	chipset, ax
	cmp	ax, 7
	jne	CardDisplay
	cmp	si, 24h
	jae	GetMap
	mov	result, -6
	jmp	Finish
CardDisplay:
	cmp	si, 24h
	jb	GetMap
	push	si
	push	ax
	call	gxMapToOEM
	mov	display, ax
	mov	si, ax
	or	ax, ax
	jge	GetMap
	mov	result, ax
	jmp	Finish
GetMap:
	push	si
	call	gxGetModeStruc
	jae	AskVesa
	mov	result, ax
	jmp	Finish
AskVesa:
	mov	ds, dx
	mov	si, ax
	cmp	chipset, 7
	jne	UpdateRecord
	mov	ax, @data
	mov	es, ax
	mov	di, offset gxHBuff
	mov	cx, [si+4]
	mov	ah, 4Fh
	mov	al, 1
	int	10h
	cmp	ax, 4Fh
	je	VesaInfo
	mov	result, -40
	jmp	short Finish
	; One 64 KB bank holds this many steps of the card's window. New in 2.02:
	; keep the length of a row, which can be longer than the visible part.
VesaInfo:
	mov	cx, es:[di+4]
	mov	ax, 40h
	div	cl
	mov	word ptr gxWinGran, ax
	mov	ax, es:[di+10h]
	mov	vesaRowBytes, ax
UpdateRecord:
	push	display
	call	gxGetDispStruc
	jae	StoreMode
	mov	result, ax
	jmp	short Finish
StoreMode:
	mov	es, dx
	mov	di, ax
	mov	ax, [si+4]
	mov	es:[di+dispBIOSMode], al
	mov	ax, vesaRowBytes
	or	ax, ax
	je	SaveSelection
	mov	es:[di+dispRowBytes], ax
SaveSelection:
	LoadData
	mov	ax, chipset
	mov	word ptr gxChipSet, ax
	mov	ax, display
	mov	word ptr gxDisp, ax
	push	ax
	call	gxMapToKernel
	mov	word ptr gxKDisp, ax
	mov	ax, es:[di+dispRowBytes]
	mov	word ptr gxRowBytes, ax
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxSetDisplay endp

gxGetDisplay proc far uses ds es si di
	local	result:word
	LoadData
	mov	result, -6
	mov	ax, word ptr gxDisp
	cmp	ax, 28h
	ja	Finish
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxGetDisplay endp

; Copy the first 38 bytes of the display's record to the caller.
gxGetDisplayInfo proc far uses ds es si di, display:word, target:dword
	local	result:word
	LoadData
	push	display
	call	gxGetDispStruc
	jae	CopyRecord
	mov	result, ax
	jmp	short Finish
CopyRecord:
	mov	ds, dx
	mov	si, ax
	les	di, target
	mov	cx, 26h
	cld
	rep movsb
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxGetDisplayInfo endp

; Switch to graphics (1) or text (0).
gxSetMode proc far uses ds es si di, graphics:word
	local	result:word
	LoadData
	mov	result, 0
	mov	ax, word ptr gxDisp
	cmp	ax, 24h
	jb	GetMap
	push	ax
	push	word ptr gxChipSet
	call	gxMapToOEM
	or	ax, ax
	jge	GetMap
	mov	result, ax
	jmp	Finish
GetMap:
	push	ax
	call	gxGetModeStruc
	jae	CheckRequest
	mov	result, ax
	jmp	Finish
CheckRequest:
	mov	es, dx
	mov	di, ax
	cmp	graphics, 1
	jne	CheckText
	mov	word ptr gxMode, 1
	mov	word ptr gxPage, 0
	cmp	byte ptr es:[di], 9
	je	HerculesGraphics
	call	gxGetBIOSMode
	cmp	ax, es:[di+4]
	je	Finish
	push	word ptr es:[di+4]
	call	gxSetBIOSMode
	or	ax, ax
	je	VerifyMode
	mov	result, ax
	jmp	short Finish
VerifyMode:
	cmp	word ptr gxMCheck, 1
	jne	Finish
	call	gxGetBIOSMode
	cmp	ax, es:[di+4]
	je	Finish
	mov	result, -6
	jmp	short Finish
HerculesGraphics:
	mov	ax, 2
	call	SetHercules
	jmp	short Finish
CheckText:
	cmp	graphics, 0
	jne	BadRequest
	mov	word ptr gxMode, 0
	mov	word ptr gxPage, 0
	cmp	byte ptr es:[di], 9
	je	HerculesText
	mov	ax, 3
	push	ax
	call	gxSetBIOSMode
	jmp	short Finish
HerculesText:
	mov	ax, 20h
	call	SetHercules
	jmp	short Finish
BadRequest:
	mov	result, -7
Finish:
	mov	ax, result
	ret
gxSetMode endp

gxGetMode proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, word ptr gxMode
	mov	result, ax
	mov	ax, result
	ret
gxGetMode endp

; Program the Hercules controller. AX is 2 for graphics or 20h for text.
SetHercules proc far
	push	ax
	cmp	al, 2
	je	UseGraphics
	mov	si, offset hercText
	mov	bx, 720h
	push	bx
	mov	bx, 7D0h
	push	bx
	jmp	short WriteRegisters
UseGraphics:
	mov	si, offset hercGraphics
	xor	bx, bx
	push	bx
	mov	bx, 4000h
	push	bx
WriteRegisters:
	mov	ah, al
	mov	al, ah
	mov	dx, 3B8h
	out	dx, al
	mov	cx, 0Ch
	xor	ah, ah
	cld
NextRegister:
	mov	al, ah
	mov	dx, 3B4h
	out	dx, al
	lodsb
	mov	bl, al
	mov	al, bl
	mov	dx, 3B5h
	out	dx, al
	inc	ah
	loop	NextRegister
	pop	cx
	push	dx
	mov	dx, 0B000h
	mov	es, dx
	pop	dx
	xor	di, di
	pop	ax
	rep stosw
	pop	bx
	add	bl, 8
	mov	al, bl
	mov	dx, 3B8h
	out	dx, al
	retf
SetHercules endp

; Allow one graphics page, or both with a value of 3.
gxSetHerc proc far uses ds es si di, configuration:word
	local	result:word
	LoadData
	mov	ax, configuration
	cmp	ax, 3
	je	WritePort
	mov	ax, 1
WritePort:
	mov	dx, 3BFh
	out	dx, al
	mov	result, 0
	mov	ax, result
	ret
gxSetHerc endp

; Turn the check after a mode change on or off. Returns the old setting.
gxModeCheck proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	ax, word ptr gxMCheck
	mov	result, ax
	mov	ax, enabled
	cmp	ax, 0
	je	StoreSetting
	mov	ax, 1
StoreSetting:
	mov	word ptr gxMCheck, ax
	mov	ax, result
	ret
gxModeCheck endp

; Wait for the screen refresh before CGA writes, or do not. Returns the old setting.
gxRetraceCheck proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	ax, word ptr gxRCheck
	mov	result, ax
	mov	ax, enabled
	cmp	ax, 0
	je	StoreSetting
	mov	ax, 1
StoreSetting:
	mov	word ptr gxRCheck, ax
	mov	ax, result
	ret
gxRetraceCheck endp
	end
