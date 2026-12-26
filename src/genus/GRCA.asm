; Fill a rectangle with the background color on the screen or in an offscreen image.
;
; grClearArea converts and clips the corners, then jumps to the routine for the target.

	.model large, pascal
	include genus.inc
	extrn grClipR:far
	extrn grDrawLine:far
	extrn grWorldLocalX:far
	extrn grWorldLocalY:far
	extrn gxBumpVirtual:far
	extrn gxBumpXGA:far
	extrn gxMapVirtual:far
	extrn gxPixelAddr04:far
	extrn gxPixelAddr06:far
	extrn gxPixelAddr13:far
	extrn gxPixelAddrHGC:far
	extrn gxResetXGA:far
	extrn gxSetXGA:far
	.data
	extrn grCaInit:word
	extrn grDisps:word
	extrn grStatus:word
	extrn grVirts:word
	extrn gxKDisp:word

; Color number to a byte full of that color. The routines for 1 and 2 bits per pixel fill in
; the entries they need.
fillBytes	db	4 dup (0)

	.code
	public grClearArea

; Fill a rectangle with the background color. The corners are included and can be in any order.
; Returns zero or a negative error. An area that is clipped away completely counts as success.
grClearArea proc far uses ds es si di, x1:word, y1:word, x2:word, y2:word
	local	result:word
	local	driverLocals[4]:byte
	local	targetRowBytes:word
	local	rowCount:word
	local	driverLocals2[4]:byte
	local	clearColor:word
	local	driverLocals3[24]:byte
	LoadData
	cmp	byte ptr grCaInit, 1
	je	ConvertWorld
	call	InstallDrivers
ConvertWorld:
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	AddOrigin
	push	x1
	call	grWorldLocalX
	mov	x1, ax
	push	y1
	call	grWorldLocalY
	mov	y1, ax
	push	x2
	call	grWorldLocalX
	mov	x2, ax
	push	y2
	call	grWorldLocalY
	mov	y2, ax
AddOrigin:
	mov	ax, [si+grsScreenX]
	mov	bx, ax
	or	bx, [si+grsScreenY]
	je	ClipArea
	mov	bx, [si+grsScreenY]
	add	x1, ax
	add	y1, bx
	add	x2, ax
	add	y2, bx
ClipArea:
	cmp	word ptr [si+grsClipping], 1
	jne	OrderRows
	push	x1
	push	y1
	push	x2
	push	y2
	call	grClipR
	jae	ClippedCorners
	mov	result, 0
	jmp	short ClearAreaExit
ClippedCorners:
	mov	x1, ax
	mov	y1, bx
	mov	x2, cx
	mov	y2, dx
OrderRows:
	mov	ax, [si+grsBackColor]
	mov	clearColor, ax
	mov	cx, y2
	sub	cx, y1
	jns	FindRoutine
	neg	cx
	mov	ax, y2
	xchg	y1, ax
	mov	y2, ax
FindRoutine:
	inc	cx
	mov	rowCount, cx
	cmp	word ptr [si+grsTarget], 1
	jne	UseDisplay
	mov	dx, [si+grsKind]
	mov	si, offset grVirts
	jmp	short Dispatch
UseDisplay:
	mov	si, offset grDisps
	mov	dx, gxKDisp
	cmp	dx, 0
	jb	UnknownDisplay
	cmp	dx, 10h
	jbe	Dispatch
UnknownDisplay:
	mov	result, -6
	jmp	short ClearAreaExit
Dispatch:
	mov	ax, DEVICE_SIZE
	mul	dx
	add	si, ax
	mov	ax, [si+devRowBytes]
	mov	targetRowBytes, ax
	jmp	dword ptr [si+devClearArea]
	mov	result, ax
ClearAreaExit:
	mov	ax, result
	ret
grClearArea endp

; Store the routine for each entry in grDisps and grVirts. Runs once. The name is ours.
; The clearing routines follow it. They use the variables of grClearArea through these names.
left	equ	<[bp+0Ch]>
top	equ	<[bp+0Ah]>
right	equ	<[bp+8]>
bottom	equ	<[bp+6]>
clearResult	equ	<[bp-2]>
otherStep	equ	<[bp-4]>
bank	equ	<[bp-6]>
rowBytes	equ	<[bp-8]>
rowsLeft	equ	<[bp-0Ah]>
pageStart	equ	<[bp-0Ch]>
fillColor	equ	<[bp-10h]>
savedColor	equ	<[bp-12h]>
savedPattern	equ	<[bp-14h]>
savedWidth	equ	<[bp-16h]>
areaBytes	equ	<[bp-18h]>
planes	equ	<[bp-1Ah]>
lastFastStart	equ	<[bp-1Ch]>
areaWidth	equ	<[bp-1Eh]>
imageSeg	equ	<[bp-20h]>
imageOff	equ	<[bp-22h]>
edgeMasks	equ	<[bp-24h]>
planeFill	equ	<[bp-28h]>
InstallDrivers proc far
	mov	bx, offset grDisps
	mov	word ptr [bx+devClearArea], offset ClearCga4
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearCga2
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearPlanar
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearPlanar
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearMono
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearPlanar
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearMono
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearPlanar
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearVga256
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearHercules
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearBanked
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearPlanar
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearBanked
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearBanked
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearPlanar
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearBanked
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearBanked
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	bx, offset grVirts
	mov	word ptr [bx+devClearArea], offset ClearImage
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearImage
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearImage
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devClearArea], offset ClearImage
	mov	word ptr [bx+devClearArea+2], @code
	add	bx, DEVICE_SIZE
	mov	byte ptr grCaInit, 1
	retf
	; Nothing reaches this code. It cleared the area by drawing one line for each row.
	mov	si, offset grStatus
	mov	bx, [si+grsColor]
	mov	savedColor, bx
	mov	bx, [si+grsBackColor]
	mov	[si+grsColor], bx
	mov	bx, [si+grsLinePattern]
	mov	savedPattern, bx
	mov	bx, [si+grsLineWidth]
	mov	savedWidth, bx
	mov	word ptr [si+grsLineWidth], 1
	mov	di, top
ClearLine:
	push	word ptr left
	push	di
	push	word ptr right
	push	di
	call	grDrawLine
	inc	di
	cmp	di, bottom
	jle	ClearLine
	mov	ax, savedColor
	mov	[si+grsColor], ax
	mov	ax, savedPattern
	mov	[si+grsLinePattern], ax
	mov	ax, savedWidth
	mov	[si+grsLineWidth], ax
	mov	word ptr clearResult, 0
	mov	ax, clearResult
	LeaveDriver 8
	; CGA with 4 colors. Even rows are in the first 8 KB of screen memory and odd rows in the
	; second, so SI and otherStep hold the steps 2000h and -1FB0h and swap after every row.
ClearCga4:
	mov	byte ptr fillBytes, 0
	mov	byte ptr fillBytes+1, 55h
	mov	byte ptr fillBytes+2, 0AAh
	mov	byte ptr fillBytes+3, 0FFh
	mov	si, 2000h
	mov	word ptr otherStep, 0E050h
	mov	cx, right
	sub	cx, left
	jns	Cga4Start
	neg	cx
	mov	bx, right
	xchg	left, bx
	mov	right, bx
Cga4Start:
	mov	ax, top
	mov	bx, left
	call	gxPixelAddr04
	mov	di, bx
	mov	dh, ah
	not	dh
	mov	dl, 0FFh
	shl	dh, cl
	not	dh
	mov	cx, right
	and	cl, 3
	xor	cl, 3
	shl	cl, 1
	shl	dl, cl
	mov	ax, right
	mov	bx, left
	mov	cl, 2
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, offset fillBytes
	mov	al, fillColor
	and	al, 3
	xlat
	mov	bx, rowsLeft
	test	di, si
	je	Cga4Row
	xchg	otherStep, si
	; DH is the mask for the first byte and DL for the last. CX is the distance between them.
	; A first byte that is filled completely goes with the middle ones.
Cga4Row:
	push	di
	push	dx
	push	cx
	or	dh, dh
	js	Cga4Middle
	or	cx, cx
	jne	Cga4FirstByte
	and	dl, dh
	jmp	short Cga4LastByte
Cga4FirstByte:
	mov	ah, al
	and	ah, dh
	not	dh
	and	es:[di], dh
	or	es:[di], ah
	inc	di
	dec	cx
Cga4Middle:
	rep stosb
Cga4LastByte:
	mov	ah, al
	and	ah, dl
	not	dl
	and	es:[di], dl
	or	es:[di], ah
	pop	cx
	pop	dx
	pop	di
	dec	bx
	je	Cga4Done
	add	di, si
	xchg	otherStep, si
	jmp	short Cga4Row
Cga4Done:
	mov	word ptr clearResult, 0
	mov	ax, clearResult
	LeaveDriver 8
	; CGA with 2 colors. The same with one bit for each pixel.
ClearCga2:
	mov	byte ptr fillBytes, 0
	mov	byte ptr fillBytes+1, 0FFh
	mov	si, 2000h
	mov	word ptr otherStep, 0E050h
	mov	cx, right
	sub	cx, left
	jns	Cga2Start
	neg	cx
	mov	bx, right
	xchg	left, bx
	mov	right, bx
Cga2Start:
	mov	ax, top
	mov	bx, left
	call	gxPixelAddr06
	mov	di, bx
	mov	dh, ah
	not	dh
	mov	dl, 0FFh
	shl	dh, cl
	not	dh
	mov	cx, right
	and	cl, 7
	xor	cl, 7
	shl	dl, cl
	mov	ax, right
	mov	bx, left
	mov	cl, 3
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, offset fillBytes
	mov	al, fillColor
	and	al, 1
	xlat
	mov	bx, rowsLeft
	test	di, si
	je	Cga2Row
	xchg	otherStep, si
Cga2Row:
	push	di
	push	dx
	push	cx
	or	dh, dh
	js	Cga2Middle
	or	cx, cx
	jne	Cga2FirstByte
	and	dl, dh
	jmp	short Cga2LastByte
Cga2FirstByte:
	mov	ah, al
	and	ah, dh
	not	dh
	and	es:[di], dh
	or	es:[di], ah
	inc	di
	dec	cx
Cga2Middle:
	rep stosb
Cga2LastByte:
	mov	ah, al
	and	ah, dl
	not	dl
	and	es:[di], dl
	or	es:[di], ah
	pop	cx
	pop	dx
	pop	di
	dec	bx
	je	Cga2Done
	add	di, si
	xchg	otherStep, si
	jmp	short Cga2Row
Cga2Done:
	mov	word ptr clearResult, 0
	mov	ax, clearResult
	LeaveDriver 8
	; Hercules. Rows are spread over four 8 KB banks. Going past the last one sets the sign
	; bit, which also happens on every row of the second page. There, only the first row is
	; cleared on that page and the others land on the first page. We keep the bug.
ClearHercules:
	mov	byte ptr fillBytes, 0
	mov	byte ptr fillBytes+1, 0FFh
	mov	si, offset grStatus
	mov	ax, [si+grsPageStart]
	mov	pageStart, ax
	mov	si, 2000h
	mov	word ptr otherStep, 805Ah
	mov	cx, right
	sub	cx, left
	jns	HercStart
	neg	cx
	mov	bx, right
	xchg	left, bx
	mov	right, bx
HercStart:
	mov	ax, top
	mov	bx, left
	call	gxPixelAddrHGC
	add	bx, pageStart
	mov	di, bx
	mov	dh, ah
	not	dh
	mov	dl, 0FFh
	shl	dh, cl
	not	dh
	mov	cx, right
	and	cl, 7
	xor	cl, 7
	shl	dl, cl
	mov	ax, right
	mov	bx, left
	mov	cl, 3
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, offset fillBytes
	mov	al, fillColor
	and	al, 1
	xlat
	mov	bx, rowsLeft
HercRow:
	push	di
	push	dx
	push	cx
	or	dh, dh
	js	HercMiddle
	or	cx, cx
	jne	HercFirstByte
	and	dl, dh
	jmp	short HercLastByte
HercFirstByte:
	mov	ah, al
	and	ah, dh
	not	dh
	and	es:[di], dh
	or	es:[di], ah
	inc	di
	dec	cx
HercMiddle:
	rep stosb
HercLastByte:
	mov	ah, al
	and	ah, dl
	not	dl
	and	es:[di], dl
	or	es:[di], ah
	pop	cx
	pop	dx
	pop	di
	add	di, si
	jns	HercNextRow
	add	di, otherStep
HercNextRow:
	dec	bx
	je	HercDone
	jmp	short HercRow
HercDone:
	mov	word ptr clearResult, 0
	mov	ax, clearResult
	LeaveDriver 8
InstallDrivers endp

; Find the pixel at x = BX, y = AX on the active page of an EGA or VGA screen. Returns the
; address in ES:BX, a shift count in CL and a one-pixel mask in AH. The name is ours. It is
; gxPixelAddr10 for any row length and page.
PlanarAddress proc far
	push	si
	mov	cl, bl
	push	dx
	mov	dx, rowBytes
	mul	dx
	pop	dx
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	mov	si, offset grStatus
	add	bx, [si+grsPageStart]
	push	dx
	mov	dx, 0A000h
	mov	es, dx
	pop	dx
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	pop	si
	retf
	; EGA and VGA, 16 colors. The set/reset registers hold the color, so the card ignores the
	; bytes that MOVSB writes. MOVSB copies each byte onto itself only to load the old pixels,
	; which the card keeps where the bit mask is zero.
ClearPlanar:
	mov	dx, 3CEh
	mov	ah, fillColor
	xor	al, al
	out	dx, ax
	mov	ax, 0F01h
	out	dx, ax
	mov	ah, 0
	mov	al, 3
	out	dx, ax
	mov	cx, right
	sub	cx, left
	jns	PlanarStart
	neg	cx
	mov	bx, right
	xchg	left, bx
	mov	right, bx
PlanarStart:
	mov	ax, top
	mov	bx, left
	call	PlanarAddress
	mov	di, bx
	mov	dh, ah
	not	dh
	shl	dh, cl
	not	dh
	mov	cx, right
	and	cl, 7
	xor	cl, 7
	mov	dl, 0FFh
	shl	dl, cl
	mov	ax, right
	mov	bx, left
	mov	cl, 3
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, dx
	mov	dx, 3CEh
	mov	al, 8
	push	es
	pop	ds
	mov	si, di
PlanarRow:
	push	di
	push	cx
	or	bh, bh
	js	PlanarMiddle
	or	cx, cx
	jne	PlanarFirstByte
	and	bl, bh
	jmp	short PlanarLastByte
PlanarFirstByte:
	mov	ah, bh
	out	dx, ax
	movsb
	dec	cx
PlanarMiddle:
	mov	ah, 0FFh
	out	dx, ax
	rep movsb
PlanarLastByte:
	mov	ah, bl
	out	dx, ax
	movsb
	pop	cx
	pop	di
	dec	word ptr rowsLeft
	je	PlanarDone
	add	di, rowBytes
	mov	si, di
	jmp	short PlanarRow
PlanarDone:
	xor	ax, ax
	out	dx, ax
	inc	ax
	out	dx, ax
	mov	al, 3
	out	dx, ax
	mov	ax, 0FF08h
	out	dx, ax
	mov	word ptr clearResult, 0
	mov	ax, clearResult
	LeaveDriver 8
	; EGA and VGA, 2 colors. One bit for each pixel.
ClearMono:
	mov	byte ptr fillBytes, 0
	mov	byte ptr fillBytes+1, 0FFh
	mov	si, rowBytes
	mov	cx, right
	sub	cx, left
	jns	MonoStart
	neg	cx
	mov	bx, right
	xchg	left, bx
	mov	right, bx
MonoStart:
	mov	ax, top
	mov	bx, left
	call	PlanarAddress
	mov	di, bx
	mov	dh, ah
	not	dh
	mov	dl, 0FFh
	shl	dh, cl
	not	dh
	mov	cx, right
	and	cl, 7
	xor	cl, 7
	shl	dl, cl
	mov	ax, right
	mov	bx, left
	mov	cl, 3
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, offset fillBytes
	mov	al, fillColor
	and	al, 1
	xlat
	mov	bx, rowsLeft
MonoRow:
	push	di
	push	dx
	push	cx
	or	dh, dh
	js	MonoMiddle
	or	cx, cx
	jne	MonoFirstByte
	and	dl, dh
	jmp	short MonoLastByte
MonoFirstByte:
	mov	ah, al
	and	ah, dh
	not	dh
	and	es:[di], dh
	or	es:[di], ah
	inc	di
	dec	cx
MonoMiddle:
	rep stosb
MonoLastByte:
	mov	ah, al
	and	ah, dl
	not	dl
	and	es:[di], dl
	or	es:[di], ah
	pop	cx
	pop	dx
	pop	di
	dec	bx
	je	MonoDone
	add	di, si
	jmp	short MonoRow
MonoDone:
	mov	word ptr clearResult, 0
	mov	ax, clearResult
	LeaveDriver 8
	; VGA, 256 colors. Each pixel is one byte.
ClearVga256:
	mov	si, rowBytes
	mov	cx, right
	sub	cx, left
	jns	VgaStart
	neg	cx
	mov	bx, right
	xchg	left, bx
	mov	right, bx
VgaStart:
	push	cx
	mov	ax, top
	mov	bx, left
	call	gxPixelAddr13
	mov	di, bx
	pop	cx
	inc	cx
	sub	si, cx
	mov	al, fillColor
	mov	bx, rowsLeft
VgaRow:
	push	cx
	rep stosb
	pop	cx
	dec	bx
	je	VgaDone
	add	di, si
	jmp	short VgaRow
VgaDone:
	mov	word ptr clearResult, 0
	mov	ax, clearResult
	LeaveDriver 8
PlanarAddress endp

; Find the pixel at x = BX, y = AX on a Super VGA screen. Returns the bank in DX and the
; address in ES:BX. The name is ours.
BankedAddress proc far
	mov	dx, rowBytes
	mul	dx
	add	bx, ax
	adc	dx, 0
	push	dx
	mov	dx, 0A000h
	mov	es, dx
	pop	dx
	retf
	; Super VGA, 256 colors. gxBumpXGA moves on to the next 64 KB of the screen.
ClearBanked:
	mov	si, rowBytes
	mov	cx, right
	sub	cx, left
	jns	BankedStart
	neg	cx
	mov	bx, right
	xchg	left, bx
	mov	right, bx
BankedStart:
	push	cx
	mov	ax, top
	mov	bx, left
	call	BankedAddress
	mov	di, bx
	xor	dh, dh
	mov	bank, dx
	push	dx
	push	dx
	call	gxSetXGA
	pop	cx
	inc	cx
	sub	si, cx
	mov	dl, fillColor
	mov	bx, rowsLeft
BankedRow:
	push	cx
	; A row is at most 1,024 bytes, so below this offset it cannot reach the end of the bank.
	cmp	di, 0FBFFh
	jb	BankedFast
BankedPixel:
	mov	es:[di], dl
	inc	di
	jne	BankedNextPixel
	inc	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
BankedNextPixel:
	loop	BankedPixel
	jmp	short BankedNextRow
BankedFast:
	mov	al, dl
	rep stosb
BankedNextRow:
	pop	cx
	dec	bx
	je	BankedDone
	add	di, si
	jae	BankedRow
	inc	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
	jmp	short BankedRow
BankedDone:
	push	ax
	call	gxResetXGA
	mov	word ptr clearResult, 0
	mov	ax, clearResult
	LeaveDriver 8
	; Offscreen images of every kind. Unlike the screen routines, this one does not put the
	; left and right edges in order.
ClearImage:
	mov	si, offset grStatus
	push	dx
	mov	dx, [si+grsImage+2]
	mov	es, dx
	pop	dx
	mov	di, [si+grsImage]
	mov	ax, es:[di+imgStride]
	mov	rowBytes, ax
	mov	bx, -1
	sub	bx, ax
	mov	lastFastStart, bx
	mov	al, es:[di+imgPlanes]
	xor	ah, ah
	cmp	al, 1
	je	ImageCheckLeft
	mov	al, 4
ImageCheckLeft:
	mov	planes, ax
	mov	ax, left
	cmp	ax, es:[di+imgRight]
	jbe	ImageClipRight
	mov	word ptr clearResult, -1Bh
	jmp	ImageExit
	; The width is limited to that of the whole image, not to what is left after the first
	; column. Without clipping, an area that crosses the right edge runs on into the next row.
	; The height below has the same problem.
ImageClipRight:
	mov	ax, right
	sub	ax, left
	inc	ax
	mov	bx, es:[di+imgRight]
	sub	bx, es:[di+imgLeft]
	inc	bx
	cmp	ax, bx
	jbe	ImageFindMasks
	mov	ax, bx
	; The low byte of edgeMasks is the mask for the first byte and the high byte for the last.
ImageFindMasks:
	mov	areaWidth, ax
	add	ax, left
	dec	ax
	mov	right, ax
	mov	ax, left
	mov	bl, es:[di+imgBitsPerPixel]
	xor	bh, bh
	mul	bx
	mov	bx, 8
	div	bx
	mov	cx, dx
	mov	ch, 0FFh
	shr	ch, cl
	mov	cl, ch
	xor	ch, ch
	mov	edgeMasks, cx
	push	dx
	mov	ax, areaWidth
	mov	bl, es:[di+imgBitsPerPixel]
	xor	bh, bh
	mul	bx
	pop	bx
	add	ax, bx
	adc	dx, 0
	mov	bx, 8
	div	bx
	or	dx, dx
	je	ImageLastMask
	inc	ax
ImageLastMask:
	mov	areaBytes, ax
	mov	ax, right
	mov	bl, es:[di+imgBitsPerPixel]
	xor	bh, bh
	mul	bx
	mov	bx, 8
	div	bx
	add	dl, es:[di+imgBitsPerPixel]
	and	dl, 7
	mov	cl, dl
	xor	cl, 7
	inc	cl
	and	cl, 7
	mov	ch, 0FFh
	shl	ch, cl
	xor	cl, cl
	or	edgeMasks, cx
	mov	ax, top
	cmp	ax, es:[di+imgBottom]
	jbe	ImageClipBottom
	mov	word ptr clearResult, -1Bh
	jmp	ImageExit
ImageClipBottom:
	mov	ax, bottom
	sub	ax, top
	inc	ax
	mov	bx, es:[di+imgBottom]
	sub	bx, es:[di+imgTop]
	inc	bx
	cmp	ax, bx
	jbe	ImageFindFill
	mov	ax, bx
	; planeFill gets one byte for each plane of a 16-color image. The others use its first byte.
ImageFindFill:
	mov	bx, planes
	mul	bx
	mov	rowsLeft, ax
	mov	ax, fillColor
	mov	byte ptr planeFill, 0
	mov	byte ptr planeFill+1, 55h
	mov	byte ptr planeFill+2, 0AAh
	mov	byte ptr planeFill+3, 0FFh
	cmp	word ptr planes, 1
	jne	ImagePlaneFill
	cmp	byte ptr es:[di+imgBitsPerPixel], 1
	jne	ImageCheckCga4
	test	ax, 1
	je	ImageMap
	mov	al, 0FFh
	mov	planeFill, al
	jmp	short ImageMap
ImageCheckCga4:
	cmp	byte ptr es:[di+imgBitsPerPixel], 2
	jne	ImageFill256
	and	ax, 3
	mov	si, ax
	mov	al, planeFill[si]
	mov	planeFill, al
	jmp	short ImageMap
ImageFill256:
	mov	planeFill, al
	jmp	short ImageMap
ImagePlaneFill:
	xor	si, si
ImageNextPlaneFill:
	mov	byte ptr planeFill[si], 0FFh
	rcr	ax, 1
	jb	ImagePlaneFillDone
	not	byte ptr planeFill[si]
ImagePlaneFillDone:
	inc	si
	cmp	si, planes
	jb	ImageNextPlaneFill
ImageMap:
	push	es
	push	di
	push	word ptr left
	push	word ptr top
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	ImageStart
	mov	clearResult, ax
	jmp	ImageExit
ImageStart:
	mov	es, dx
	mov	di, ax
	mov	imageSeg, dx
	mov	imageOff, ax
	xor	si, si
	mov	bx, rowBytes
	sub	bx, areaBytes
	cld
	; Planes of a 16-color image take turns, one row each. SI is the current plane.
ImageRow:
	mov	al, planeFill[si]
	mov	cx, areaBytes
	mov	dx, edgeMasks
	cmp	cx, 1
	ja	ImageFirstByte
	and	dh, dl
	jmp	short ImageLastByte
ImageFirstByte:
	push	ax
	and	al, dl
	not	dl
	mov	ah, es:[di]
	and	ah, dl
	or	al, ah
	stosb
	pop	ax
	dec	cx
	or	di, di
	jne	ImageMiddle
	push	ax
	push	si
	mov	si, offset grStatus
	mov	dx, [si+grsImage+2]
	mov	ax, [si+grsImage]
	stc
	call	gxBumpVirtual
	mov	clearResult, ax
	pop	si
	pop	ax
	jae	ImageMiddle
	jmp	ImageExit
	; Store words, unless the row could reach the end of the segment.
ImageMiddle:
	dec	cx
	je	ImageLastByte
	cmp	di, lastFastStart
	jbe	ImageFast
ImageSlowByte:
	stosb
	or	di, di
	jne	ImageSlowNext
	push	ax
	push	si
	mov	si, offset grStatus
	mov	dx, [si+grsImage+2]
	mov	ax, [si+grsImage]
	stc
	call	gxBumpVirtual
	mov	clearResult, ax
	pop	si
	pop	ax
	jb	ImageExit
ImageSlowNext:
	loop	ImageSlowByte
	jmp	short ImageLastByte
ImageFast:
	test	cx, 1
	je	ImageFastWords
	stosb
	dec	cx
	je	ImageLastByte
ImageFastWords:
	shr	cx, 1
	mov	ah, al
	rep stosw
ImageLastByte:
	and	al, dh
	not	dh
	mov	ah, es:[di]
	and	ah, dh
	or	al, ah
	stosb
	or	di, di
	jne	ImageNextPlane
	push	ax
	push	si
	mov	si, offset grStatus
	mov	dx, [si+grsImage+2]
	mov	ax, [si+grsImage]
	stc
	call	gxBumpVirtual
	mov	clearResult, ax
	pop	si
	pop	ax
	jb	ImageExit
ImageNextPlane:
	inc	si
	cmp	si, planes
	jb	ImageNextRow
	xor	si, si
ImageNextRow:
	add	di, bx
	jae	ImageRowDone
	push	ax
	push	si
	mov	si, offset grStatus
	mov	dx, [si+grsImage+2]
	mov	ax, [si+grsImage]
	stc
	call	gxBumpVirtual
	mov	clearResult, ax
	pop	si
	pop	ax
	jb	ImageExit
ImageRowDone:
	dec	word ptr rowsLeft
	je	ImageSuccess
	jmp	ImageRow
ImageSuccess:
	mov	word ptr clearResult, 0
	jmp	short ImageExit
ImageExit:
	mov	ax, clearResult
	LeaveDriver 8
BankedAddress endp
	end
