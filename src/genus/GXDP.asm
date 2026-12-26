; Read and set the colors of the screen.
;
; The palette type is 1 for CGA colors, 2 for CGA one-color modes, 3 for EGA color
; numbers, 4 for 16 colors in red, green and blue levels, and 5 for 256 colors.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxGetDisplay:far
	extrn gxGetDispStruc:far
	.data
	extrn gxOverscan:word

	.code
	public gxGetDisplayPalette
	public gxGetPalette
	public gxGetPaletteColor
	public gxGetPaletteRGB
	public gxGetPaletteType
	public gxSetDisplayPalette
	public gxSetPalette
	public gxSetPaletteColor
	public gxSetPaletteRGB

gxGetPaletteType proc far uses ds es si di, display:word
	local	result:word
	LoadData
	push	display
	call	gxGetDispStruc
	jae	Found
	mov	result, ax
	jmp	short Finish
Found:
	mov	di, ax
	mov	es, dx
	mov	ax, es:[di+dispPaletteType]
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxGetPaletteType endp

; Set every color of the selected display.
gxSetDisplayPalette proc far uses ds es si di, paletteSeg:word, paletteOff:word
	local	result:word
	local	count5:word
	local	count4:word
	local	count3:word
	local	count2:word
	local	count1:word
	local	colorCounts:word
	LoadData
	mov	colorCounts, 0
	mov	count1, 4
	mov	count2, 4
	mov	count3, 10h
	mov	count4, 10h
	mov	count5, 100h
	call	gxGetDisplay
	or	ax, ax
	jl	SetAllExit
	push	ax
	call	gxGetPaletteType
	or	ax, ax
	jl	SetAllExit
	mov	si, ax
	shl	si, 1
	push	ax
	xor	ax, ax
	push	ax
	push	colorCounts[si]
	push	paletteSeg
	push	paletteOff
	call	gxSetPalette
SetAllExit:
	mov	result, ax
	mov	ax, result
	ret
gxSetDisplayPalette endp

; Read every color of the selected display.
gxGetDisplayPalette proc far uses ds es si di, paletteSeg:word, paletteOff:word
	local	result:word
	local	count5:word
	local	count4:word
	local	count3:word
	local	count2:word
	local	count1:word
	local	colorCounts:word
	LoadData
	mov	colorCounts, 0
	mov	count1, 4
	mov	count2, 4
	mov	count3, 10h
	mov	count4, 10h
	mov	count5, 100h
	call	gxGetDisplay
	or	ax, ax
	jl	GetAllExit
	push	ax
	call	gxGetPaletteType
	or	ax, ax
	jl	GetAllExit
	mov	si, ax
	shl	si, 1
	push	ax
	xor	ax, ax
	push	ax
	push	colorCounts[si]
	push	paletteSeg
	push	paletteOff
	call	gxGetPalette
GetAllExit:
	mov	result, ax
	mov	ax, result
	ret
gxGetDisplayPalette endp

; Set one entry of an EGA palette.
gxSetPaletteColor proc far uses ds es si di, index_:word, egaColor:word
	local	result:word
	LoadData
	call	gxGetDisplay
	or	ax, ax
	jge	CheckType
	mov	result, ax
	jmp	short Finish
CheckType:
	push	ax
	call	gxGetPaletteType
	or	ax, ax
	jge	NeedEga
	mov	result, ax
	jmp	short Finish
NeedEga:
	cmp	ax, 3
	je	SetIt
	mov	result, -9
	jmp	short Finish
SetIt:
	push	ax
	push	index_
	mov	ax, 1
	push	ax
	push	ss
	lea	ax, egaColor
	push	ax
	call	gxSetPalette
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxSetPaletteColor endp

; Read one entry of an EGA palette.
gxGetPaletteColor proc far uses ds es si di, index_:word
	local	result:word
	local	egaColor:word
	LoadData
	call	gxGetDisplay
	or	ax, ax
	jge	CheckType
	mov	result, ax
	jmp	short Finish
CheckType:
	push	ax
	call	gxGetPaletteType
	or	ax, ax
	jge	NeedEga
	mov	result, ax
	jmp	short Finish
NeedEga:
	cmp	ax, 3
	je	GetIt
	mov	result, -9
	jmp	short Finish
GetIt:
	push	ax
	push	index_
	mov	ax, 1
	push	ax
	push	ss
	lea	ax, egaColor
	push	ax
	call	gxGetPalette
	or	ax, ax
	je	GotIt
	jmp	short StoreResult
GotIt:
	mov	al, byte ptr egaColor
	xor	ah, ah
StoreResult:
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxGetPaletteColor endp

; Set one entry by its red, green and blue levels.
gxSetPaletteRGB proc far uses ds es si di, index_:word, red:word, green:word, blue:word
	local	result:word
	local	blueLevel:word
	local	greenLevel:byte
	local	redLevel:byte
	LoadData
	call	gxGetDisplay
	or	ax, ax
	jge	CheckType
	mov	result, ax
	jmp	short Finish
CheckType:
	push	ax
	call	gxGetPaletteType
	or	ax, ax
	jge	NeedLevels
	mov	result, ax
	jmp	short Finish
NeedLevels:
	cmp	ax, 4
	je	SetIt
	cmp	ax, 5
	je	SetIt
	mov	result, -9
	jmp	short Finish
SetIt:
	mov	bx, red
	mov	redLevel, bl
	mov	bx, green
	mov	greenLevel, bl
	mov	bx, blue
	mov	byte ptr blueLevel, bl
	push	ax
	push	index_
	mov	ax, 1
	push	ax
	push	ss
	lea	ax, redLevel
	push	ax
	call	gxSetPalette
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxSetPaletteRGB endp

; Read one entry as red, green and blue levels.
gxGetPaletteRGB proc far uses ds es si di, index_:word, red:dword, green:dword, blue:dword
	local	result:word
	local	blueLevel:word
	local	greenLevel:byte
	local	redLevel:byte
	LoadData
	call	gxGetDisplay
	or	ax, ax
	jge	CheckType
	mov	result, ax
	jmp	short Finish
CheckType:
	push	ax
	call	gxGetPaletteType
	or	ax, ax
	jge	NeedLevels
	mov	result, ax
	jmp	short Finish
NeedLevels:
	cmp	ax, 4
	je	GetIt
	cmp	ax, 5
	je	GetIt
	mov	result, -9
	jmp	short Finish
GetIt:
	push	ax
	push	index_
	mov	ax, 1
	push	ax
	push	ss
	lea	ax, redLevel
	push	ax
	call	gxGetPalette
	or	ax, ax
	je	StoreLevels
	mov	result, ax
	jmp	short Finish
StoreLevels:
	xor	ax, ax
	les	di, red
	mov	al, redLevel
	stosw
	les	di, green
	mov	al, greenLevel
	stosw
	les	di, blue
	mov	al, byte ptr blueLevel
	stosw
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxGetPaletteRGB endp

; Set a range of palette entries.
gxSetPalette proc far uses ds es si di, paletteType:word, first_:word, count_:word, palette:dword
	local	result:word
	local	statusPort:word
	LoadData
	lds	si, palette
	push	dx
	mov	dx, 40h
	mov	es, dx
	pop	dx
	mov	dx, es:[63h]
	add	dx, 6
	mov	statusPort, dx
	cmp	count_, 0
	jne	CheckType
	jmp	Success
CheckType:
	cmp	paletteType, 0
	jne	TryCga
	jmp	BadPalette
TryCga:
	cmp	paletteType, 1
	jne	TryCgaMono
	mov	dh, [si]
	mov	al, [si+1]
	cmp	al, 4
	jl	CgaPalette0
	sub	al, 4
CgaPalette0:
	or	al, al
	jne	CgaPalette1
	xor	dl, dl
	jmp	short SendCga
CgaPalette1:
	cmp	al, 1
	jne	CgaPalette2
	xor	dl, dl
	or	dh, 10h
	jmp	short SendCga
CgaPalette2:
	cmp	al, 2
	jne	CgaPalette3
	mov	dl, 1
	jmp	short SendCga
CgaPalette3:
	mov	dl, 1
	or	dh, 10h
SendCga:
	mov	bh, 1
	mov	bl, dl
	push	bp
	mov	ah, 0Bh
	int	10h
	pop	bp
	xor	bh, bh
	mov	bl, dh
	push	bp
	mov	ah, 0Bh
	int	10h
	pop	bp
	jmp	Success
TryCgaMono:
	cmp	paletteType, 2
	jne	TryEga
	mov	bl, [si]
	xor	bh, bh
	push	bp
	mov	ah, 0Bh
	int	10h
	pop	bp
	jmp	Success
TryEga:
	cmp	paletteType, 3
	jne	TryLevels16
	mov	bx, first_
	mov	cx, count_
	mov	ax, bx
	add	ax, cx
	cmp	ax, 10h
	jbe	SendEga
	jmp	BadPalette
SendEga:
	cmp	cx, 10h
	jb	SendEgaEntry
	push	dx
	mov	dx, ds
	mov	es, dx
	pop	dx
	mov	dx, si
	mov	al, 2
	push	bp
	mov	ah, 10h
	int	10h
	pop	bp
	jmp	Success
SendEgaEntry:
	push	bx
	push	cx
	mov	bh, [si]
	xor	al, al
	push	bp
	mov	ah, 10h
	int	10h
	pop	bp
	pop	cx
	pop	bx
	inc	bx
	loop	SendEgaEntry
	jmp	Success
TryLevels16:
	cmp	paletteType, 4
	jne	TryLevels256
	mov	bx, first_
	mov	cx, count_
	mov	ax, bx
	add	ax, cx
	cmp	ax, 10h
	jbe	SendEntry16
	jmp	BadPalette
SendEntry16:
	mov	dx, statusPort
	; Change colors only while the screen is being redrawn, to avoid snow.
WaitRetrace16:
	in	al, dx
	test	al, 8
	je	WaitRetrace16
	push	bx
	push	cx
	mov	dx, 3C0h
	mov	ax, bx
	out	dx, al
	inc	dx
	in	al, dx
	mov	dx, 3C8h
	out	dx, al
	inc	dx
	mov	al, [si]
	out	dx, al
	mov	al, [si+1]
	out	dx, al
	mov	al, [si+2]
	out	dx, al
	add	si, 3
	mov	dx, statusPort
	in	al, dx
	mov	al, 20h
	mov	dx, 3C0h
	out	dx, al
	pop	cx
	pop	bx
	inc	bx
	loop	SendEntry16
	LoadData
	mov	bh, byte ptr gxOverscan
	mov	al, 1
	push	bp
	mov	ah, 10h
	int	10h
	pop	bp
	jmp	short Success
TryLevels256:
	cmp	paletteType, 5
	jne	BadPalette
	mov	bx, first_
	add	bx, count_
	cmp	bx, 100h
	jbe	Send256
	jmp	short BadPalette
Send256:
	mov	al, byte ptr first_
	mov	dx, 3C8h
	out	dx, al
	inc	dx
	; Send at most 64 colors during each redraw.
SendGroup:
	mov	ax, 40h
	cmp	count_, ax
	jae	GroupReady
	mov	ax, count_
GroupReady:
	sub	count_, ax
	mov	cx, ax
	shl	cx, 1
	add	cx, ax
	push	dx
	mov	dx, statusPort
WaitRetrace256:
	in	al, dx
	test	al, 8
	je	WaitRetrace256
	pop	dx
SendLevel:
	mov	al, [si]
	out	dx, al
	inc	si
	loop	SendLevel
	cmp	count_, 0
	jg	SendGroup
	LoadData
	mov	bh, byte ptr gxOverscan
	mov	al, 1
	push	bp
	mov	ah, 10h
	int	10h
	pop	bp
Success:
	mov	result, 0
	jmp	short Finish
BadPalette:
	mov	result, -9
Finish:
	mov	ax, result
	ret
gxSetPalette endp

; Read a range of palette entries.
gxGetPalette proc far uses ds es si di, paletteType:word, first_:word, count_:word, palette:dword
	local	result:word
	local	pageShift:word
	local	display:word
	local	unusedFlag:word
	local	defaults[16]:byte
	LoadData
	les	di, palette
	cmp	paletteType, 0
	jne	CheckType
	jmp	BadPalette
CheckType:
	cmp	paletteType, 1
	je	ReadCga
	cmp	paletteType, 2
	je	ReadCga
	jmp	short TryEga
ReadCga:
	push	dx
	mov	dx, 40h
	mov	ds, dx
	pop	dx
	mov	si, 66h
	mov	bl, [si]
	mov	bh, bl
	and	bl, 0Fh
	mov	es:[di], bl
	mov	bl, bh
	and	bl, 20h
	mov	cl, 4
	shr	bl, cl
	mov	dl, bl
	mov	bl, bh
	and	bl, 10h
	mov	cl, 4
	shr	bl, cl
	add	bl, dl
	mov	es:[di+1], bl
	jmp	Success
TryEga:
	cmp	paletteType, 3
	jne	TryLevels16
	call	gxGetDisplay
	mov	display, ax
	mov	bx, first_
	add	bx, count_
	cmp	bx, 10h
	jbe	FindSaved
	jmp	BadPalette
	; The BIOS keeps a copy of the palette if the program gave it a place to.
	; Otherwise use the standard colors.
FindSaved:
	push	dx
	mov	dx, 40h
	mov	ds, dx
	pop	dx
	lds	si, dword ptr ds:[0A8h]
	lds	si, dword ptr [si+4]
	mov	ax, ds
	or	ax, si
	jne	CopyEga
	push	dx
	mov	dx, ss
	mov	ds, dx
	pop	dx
	lea	si, defaults
	xor	bx, bx
DefaultEntry:
	mov	al, bl
	cmp	al, 8
	jl	StoreDefault
	add	al, 30h
StoreDefault:
	mov	[bx+si], al
	cmp	bx, 6
	jne	NextDefault
	cmp	display, 2
	je	NextDefault
	add	byte ptr [bx+si], 0Eh
NextDefault:
	inc	bx
	cmp	bx, 10h
	jl	DefaultEntry
	mov	byte ptr unusedFlag, 0
CopyEga:
	mov	cx, count_
	add	si, first_
	rep movsb
	cmp	count_, 10h
	jne	EgaDone
	movsb
EgaDone:
	jmp	short Success
TryLevels16:
	cmp	paletteType, 4
	jne	TryLevels256
	mov	al, 1Ah
	push	bp
	mov	ah, 10h
	int	10h
	pop	bp
	mov	cl, 6
	shl	bl, 1
	sub	cl, bl
	mov	bl, bh
	shl	bl, cl
	mov	bh, 0FFh
	shl	bh, cl
	not	bh
	mov	pageShift, bx
	mov	bx, first_
	mov	cx, count_
	mov	ax, bx
	add	ax, cx
	cmp	ax, 10h
	jbe	ReadEntry16
	jmp	short BadPalette
ReadEntry16:
	push	bx
	push	cx
	mov	al, 7
	push	bp
	mov	ah, 10h
	int	10h
	pop	bp
	mov	ax, pageShift
	and	bh, ah
	or	bh, al
	mov	bl, bh
	xor	bh, bh
	mov	dx, di
	mov	cx, 1
	mov	al, 17h
	push	bp
	mov	ah, 10h
	int	10h
	pop	bp
	add	di, 3
	pop	cx
	pop	bx
	inc	bx
	loop	ReadEntry16
	jmp	short Success
TryLevels256:
	cmp	paletteType, 5
	jne	BadPalette
	mov	bx, first_
	mov	cx, count_
	mov	ax, bx
	add	ax, cx
	cmp	ax, 100h
	jbe	Read256
	jmp	short BadPalette
Read256:
	mov	dx, di
	mov	al, 17h
	push	bp
	mov	ah, 10h
	int	10h
	pop	bp
Success:
	mov	result, 0
	jmp	short Finish
BadPalette:
	mov	result, -9
Finish:
	mov	ax, result
	ret
gxGetPalette endp

; Return the border color. New in 2.02. The name is ours.
gxGetOverscan proc far uses ds es si di
	local	result:word
	LoadData
	mov	al, byte ptr gxOverscan
	xor	ah, ah
	mov	result, ax
	mov	ax, result
	ret
gxGetOverscan endp

; Set the border color for the next palette change. New in 2.02. The name is ours.
gxSetOverscan proc far uses ds es si di, color:word
	local	result:word
	LoadData
	mov	ax, color
	mov	byte ptr gxOverscan, al
	mov	result, 0
	mov	ax, result
	ret
gxSetOverscan endp
	end
