; Draw an image on the screen.
;
; Operation 0 replaces, 1 is AND, 2 is OR and 3 is XOR. Images that run past the right
; or bottom edge are cut off. gxPutImage works out the sizes and jumps to the routine
; for the display.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxBumpXGA:far
	extrn gxGetBIOSMode:far
	extrn gxGetDisplay:far
	extrn gxGetDispStruc:far
	extrn gxMapVirtual:far
	extrn gxResetXGA:far
	extrn gxSetXGA:far
	.data
	extrn gxMcheck:word
	extrn gxPiInit:word

	.code
	public gxPutImage

; The image must be in conventional memory.
gxPutImage proc far uses ds es si di, header:dword, operation:word, x:word, y:word, pageNumber:word
	local	result:word
	local	modeCheck:word
	local	rowsLeft:dword
	local	rowBytes:word
	local	screenRowBytes:word
	local	imageRowBytes:word
	local	planes:word
	local	sourceSkip[10]:byte
	local	targetSkip:word
	local	shiftAndMask:word
	local	display[8]:byte
	LoadData
	cmp	byte ptr gxPiInit, 1
	je	MapImage
	call	InstallDrivers
MapImage:
	mov	ax, gxMcheck
	mov	modeCheck, ax
	lds	si, header
	push	ds
	push	si
	xor	ax, ax
	push	ax
	push	ax
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	CheckDisplay
	mov	result, ax
	jmp	PutImageExit
CheckDisplay:
	call	gxGetDisplay
	or	ax, ax
	jge	FindRecord
	mov	result, ax
	jmp	PutImageExit
FindRecord:
	mov	word ptr display, ax
	push	ax
	call	gxGetDispStruc
	jae	CheckMode
	mov	result, -999
	jmp	PutImageExit
CheckMode:
	mov	es, dx
	mov	di, ax
	cmp	modeCheck, 1
	jne	ClipRight
	cmp	byte ptr es:[di+dispNumber], 9
	je	ClipRight
	call	gxGetBIOSMode
	cmp	al, es:[di+dispBIOSMode]
	je	ClipRight
	mov	result, -7
	jmp	PutImageExit
ClipRight:
	mov	ax, [si+imgEdgeMask]
	mov	shiftAndMask, ax
	mov	ax, [si+imgRowBytes]
	mov	rowBytes, ax
	mov	ax, es:[di+dispWidth]
	sub	ax, x
	jg	CheckWidth
	mov	result, 0
	jmp	short PutImageExit
CheckWidth:
	cmp	ax, [si+imgWidth]
	jge	ClipBottom
	xor	bx, bx
	mov	bl, es:[di+dispBits]
	mul	bx
	mov	bx, 8
	div	bx
	or	dx, dx
	je	LastByteMask
	inc	ax
LastByteMask:
	mov	rowBytes, ax
	mov	cl, dl
	xor	cl, 7
	inc	cl
	and	cl, 7
	mov	ch, 0FFh
	shl	ch, cl
	mov	cl, ch
	mov	shiftAndMask, cx
ClipBottom:
	mov	ax, [si+imgHeight]
	mov	word ptr rowsLeft, ax
	mov	ax, es:[di+dispHeight]
	sub	ax, y
	jg	CheckHeight
	mov	result, 0
	jmp	short PutImageExit
CheckHeight:
	cmp	ax, [si+imgHeight]
	jge	Dispatch
	mov	word ptr rowsLeft, ax
Dispatch:
	mov	al, [si+imgPlanes]
	mov	byte ptr planes, al
	mov	ax, [si+imgStride]
	mov	imageRowBytes, ax
	sub	ax, rowBytes
	mov	word ptr sourceSkip, ax
	mov	ax, es:[di+dispRowBytes]
	mov	screenRowBytes, ax
	sub	ax, rowBytes
	mov	targetSkip, ax
	cld
	jmp	word ptr es:[di+dispPutImage]
PutImageExit:
	mov	ax, result
	ret
gxPutImage endp

; Store the routine for each entry in modeRecords. Runs once.
operation	equ	<[bp+0Ch]>
x	equ	<[bp+0Ah]>
y	equ	<[bp+8]>
pageNumber	equ	<[bp+6]>
result	equ	<[bp-2]>
rowStep	equ	<[bp-4]>
bankRow	equ	<[bp-6]>
rowsLeft	equ	<[bp-8]>
rowBytes	equ	<[bp-0Ah]>
screenRowBytes	equ	<[bp-0Ch]>
imageRowBytes	equ	<[bp-0Eh]>
planes	equ	<[bp-10h]>
planeMask	equ	<[bp-12h]>
lastPlane	equ	<[bp-14h]>
firstPlane	equ	<[bp-16h]>
bank	equ	<[bp-18h]>
sourceSkip	equ	<[bp-1Ah]>
targetSkip	equ	<[bp-1Ch]>
shiftAndMask	equ	<[bp-1Eh]>
lastMask	equ	<[bp-20h]>
extraMask	equ	<[bp-22h]>
bankLastFit	equ	<[bp-24h]>
display	equ	<[bp-26h]>

InstallDrivers proc far
	xor	ax, ax
	push	ax
	call	gxGetDispStruc
	mov	bx, ax
	mov	word ptr [bx+dispPutImage], offset PutCga
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutCga
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutVga256
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutHercules
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispPutImage], offset PutBanked
	add	bx, DISPLAY_SIZE
	mov	byte ptr gxPiInit, 1
	retf
	; CGA. Even rows are in the first 8 KB of screen memory and odd rows in the second,
	; so rowStep switches between 2000h and -1FB0h.
PutCga::
	mov	ax, x
	cmp	byte ptr [si+imgBitsPerPixel], 1
	je	CgaShift
	shl	ax, 1
CgaShift:
	and	al, 7
	mov	ah, shiftAndMask
	mov	shiftAndMask, ax
	mov	bx, x
	mov	ax, y
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	ax, 2000h
	test	word ptr y, 1
	je	CgaStart
	mov	ax, 0E050h
CgaStart:
	mov	rowStep, ax
	mov	cx, shiftAndMask
	lds	si, dword ptr [si+imgPixels]
	mov	ax, operation
	cmp	ax, 0
	jne	CgaCheckXor
	cmp	cx, 0FF00h
	jne	CgaReplace
CgaCopyRow:
	push	di
	mov	cx, rowBytes
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	add	si, sourceSkip
	dec	word ptr rowsLeft
	jne	CgaCopyRow
	jmp	CgaDone
CgaReplace:
	mov	dx, 0FF00h
	ror	dx, cl
	mov	bx, rowBytes
	dec	bx
CgaReplaceRow:
	push	di
	test	bx, bx
	je	CgaReplaceLast
	push	bx
CgaReplaceByte:
	lodsb
	xor	ah, ah
	ror	ax, cl
	and	es:[di], dx
	or	es:[di], ax
	inc	di
	dec	bx
	jne	CgaReplaceByte
	pop	bx
CgaReplaceLast:
	mov	al, ch
	not	al
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	lodsb
	and	al, ch
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	dec	word ptr rowsLeft
	jne	CgaReplaceRow
	jmp	CgaDone
CgaCheckXor:
	cmp	ax, 3
	jne	CgaCheckAnd
	mov	bx, rowBytes
	dec	bx
CgaXorRow:
	push	di
	test	bx, bx
	je	CgaXorLast
	push	bx
CgaXorByte:
	lodsb
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	inc	di
	dec	bx
	jne	CgaXorByte
	pop	bx
CgaXorLast:
	lodsb
	and	al, ch
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	dec	word ptr rowsLeft
	jne	CgaXorRow
	jmp	short CgaDone
CgaCheckAnd:
	cmp	ax, 1
	jne	CgaOr
	not	ch
	mov	bx, rowBytes
	dec	bx
CgaAndRow:
	push	di
	test	bx, bx
	je	CgaAndLast
	push	bx
CgaAndByte:
	lodsb
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	inc	di
	dec	bx
	jne	CgaAndByte
	pop	bx
CgaAndLast:
	lodsb
	or	al, ch
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	dec	word ptr rowsLeft
	jne	CgaAndRow
	jmp	short CgaDone
CgaOr:
	mov	bx, rowBytes
	dec	bx
CgaOrRow:
	push	di
	test	bx, bx
	je	CgaOrLast
	push	bx
CgaOrByte:
	lodsb
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	inc	di
	dec	bx
	jne	CgaOrByte
	pop	bx
CgaOrLast:
	lodsb
	and	al, ch
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	dec	word ptr rowsLeft
	jne	CgaOrRow
CgaDone:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 0Ch
	; EGA and VGA, 16 colors or fewer. The card combines each byte with the screen, so the
	; operation goes in its function register. The AND instructions here only load the
	; card's copy of the old byte and store the new one.
PutPlanar::
	mov	ax, x
	xor	al, 7
	inc	al
	and	al, 7
	mov	ah, shiftAndMask
	mov	shiftAndMask, ax
	mov	al, 5
	mov	ah, 8
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 7
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	word ptr lastPlane, 1
	mov	word ptr firstPlane, 0Fh
	mov	byte ptr planeMask, 0Fh
	mov	al, 2
	mov	ah, planeMask
	mov	dx, 3C4h
	out	dx, ax
	cmp	byte ptr planes, 1
	je	PlanarAddress
	mov	word ptr firstPlane, 1
	mov	byte ptr planeMask, 1
	mov	al, 2
	mov	ah, planeMask
	mov	dx, 3C4h
	out	dx, ax
	mov	word ptr lastPlane, 8
PlanarAddress:
	mov	ax, es:[di+dispPageSize]
	mov	bx, pageNumber
	mul	bx
	push	ax
	mov	bx, x
	mov	ax, y
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	mov	bx, operation
	mov	cl, 3
	shl	bx, cl
	mov	al, 3
	mov	ah, bl
	mov	dx, 3CEh
	out	dx, ax
	mov	cx, shiftAndMask
	lds	si, dword ptr [si+imgPixels]
	cmp	cx, 0FF00h
	jne	PlanarShifted
PlanarCopyRow:
	push	di
	mov	cx, rowBytes
PlanarCopyByte:
	lodsb
	and	es:[di], al
	inc	di
	loop	PlanarCopyByte
	pop	di
	add	si, sourceSkip
	cmp	byte ptr planes, 1
	je	PlanarNextRow
	mov	dx, lastPlane
	shl	byte ptr planeMask, 1
	cmp	planeMask, dl
	jbe	PlanarSelect
	mov	dx, firstPlane
	mov	planeMask, dl
PlanarNextRow:
	add	di, screenRowBytes
	dec	word ptr rowsLeft
	jne	PlanarSelect
	jmp	PlanarDone
PlanarSelect:
	mov	al, 2
	mov	ah, planeMask
	mov	dx, 3C4h
	out	dx, ax
	jmp	short PlanarCopyRow
PlanarShifted:
	mov	bx, 0FFh
	mov	al, ch
	cbw
	cmp	word ptr rowBytes, 1
	jne	PlanarMasks
	mov	bl, ch
	mov	ah, ch
	xor	al, al
PlanarMasks:
	shl	ax, cl
	shl	bx, cl
	mov	lastMask, ah
	mov	extraMask, al
	mov	shiftAndMask, bh
	mov	bx, rowBytes
PlanarShiftRow:
	push	di
	push	si
	push	bx
	mov	al, 8
	mov	ah, shiftAndMask
	mov	dx, 3CEh
	out	dx, ax
	lodsw
	dec	si
	test	cl, cl
	jne	PlanarFirst
	dec	bx
	jne	PlanarMiddle
	jmp	short PlanarLast
PlanarFirst:
	rol	ax, cl
	and	es:[di], ah
	inc	di
	dec	bx
PlanarMiddle:
	push	ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	pop	ax
	dec	bx
	jle	PlanarLast
PlanarMiddleByte:
	and	es:[di], al
	inc	di
	lodsw
	dec	si
	rol	ax, cl
	dec	bx
	jne	PlanarMiddleByte
PlanarLast:
	mov	bx, ax
	mov	al, 8
	mov	ah, lastMask
	mov	dx, 3CEh
	out	dx, ax
	and	es:[di], bl
	mov	al, 8
	mov	ah, extraMask
	mov	dx, 3CEh
	out	dx, ax
	and	es:[di+1], bh
	pop	bx
	pop	si
	pop	di
	add	si, imageRowBytes
	mov	dx, lastPlane
	shl	byte ptr planeMask, 1
	cmp	planeMask, dl
	jbe	PlanarSelectShifted
	mov	dx, firstPlane
	mov	planeMask, dl
	add	di, screenRowBytes
	dec	word ptr rowsLeft
	je	PlanarDone
PlanarSelectShifted:
	mov	al, 2
	mov	ah, planeMask
	mov	dx, 3C4h
	out	dx, ax
	jmp	short PlanarShiftRow
PlanarDone:
	mov	al, 5
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 7
	mov	ah, 0Fh
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 2
	mov	ah, 0Fh
	mov	dx, 3C4h
	out	dx, ax
	mov	al, 3
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 0Ch
	; VGA, 256 colors. Each pixel is one byte.
PutVga256::
	mov	bx, x
	mov	ax, y
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	dx, sourceSkip
	mov	bx, targetSkip
	lds	si, dword ptr [si+imgPixels]
	mov	ax, operation
	cmp	ax, 0
	je	VgaReplaceRow
	cmp	ax, 3
	je	VgaXorRow
	cmp	ax, 1
	je	VgaAndRow
	jmp	short VgaOrRow
VgaReplaceRow:
	mov	cx, rowBytes
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
	add	si, dx
	add	di, bx
	dec	word ptr rowsLeft
	jne	VgaReplaceRow
	jmp	short VgaDone
VgaXorRow:
	mov	cx, rowBytes
VgaXorByte:
	lodsb
	xor	es:[di], al
	inc	di
	loop	VgaXorByte
	add	si, dx
	add	di, bx
	dec	word ptr rowsLeft
	jne	VgaXorRow
	jmp	short VgaDone
VgaAndRow:
	mov	cx, rowBytes
VgaAndByte:
	lodsb
	and	es:[di], al
	inc	di
	loop	VgaAndByte
	add	si, dx
	add	di, bx
	dec	word ptr rowsLeft
	jne	VgaAndRow
	jmp	short VgaDone
VgaOrRow:
	mov	cx, rowBytes
VgaOrByte:
	lodsb
	or	es:[di], al
	inc	di
	loop	VgaOrByte
	add	si, dx
	add	di, bx
	dec	word ptr rowsLeft
	jne	VgaOrRow
VgaDone:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 0Ch
	; Hercules. Rows are spread over four 8 KB banks.
PutHercules::
	mov	ax, x
	xor	ah, ah
	and	al, 7
	mov	ah, shiftAndMask
	mov	shiftAndMask, ax
	mov	ax, es:[di+dispPageSize]
	mov	bx, pageNumber
	mul	bx
	push	ax
	mov	bx, x
	mov	ax, y
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	mov	ax, y
	xor	ah, ah
	and	al, 3
	mov	byte ptr bankRow, 4
	sub	bankRow, al
	mov	cx, shiftAndMask
	lds	si, dword ptr [si+imgPixels]
	mov	ax, operation
	cmp	ax, 0
	je	HercReplace
	jmp	HercCheckXor
HercReplace:
	cmp	cx, 0FF00h
	jne	HercShifted
HercCopyRow:
	push	di
	mov	cx, rowBytes
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
	pop	di
	add	si, sourceSkip
	add	di, 2000h
	dec	byte ptr bankRow
	jne	HercCopyNext
	sub	di, 7FA6h
	mov	byte ptr bankRow, 4
HercCopyNext:
	dec	word ptr rowsLeft
	jne	HercCopyRow
	jmp	HercDone
HercShifted:
	mov	dx, 0FF00h
	ror	dx, cl
	mov	bx, rowBytes
	dec	bx
HercReplaceRow:
	push	di
	test	bx, bx
	je	HercReplaceLast
	push	bx
HercReplaceByte:
	and	es:[di], dx
	lodsb
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	inc	di
	dec	bx
	jne	HercReplaceByte
	pop	bx
HercReplaceLast:
	mov	al, ch
	not	al
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	lodsb
	and	al, ch
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	add	si, sourceSkip
	pop	di
	add	di, 2000h
	dec	byte ptr bankRow
	jne	HercReplaceNext
	sub	di, 7FA6h
	mov	byte ptr bankRow, 4
HercReplaceNext:
	dec	word ptr rowsLeft
	jne	HercReplaceRow
	jmp	HercDone
HercCheckXor:
	cmp	ax, 3
	jne	HercCheckAnd
	mov	bx, rowBytes
	dec	bx
HercXorRow:
	push	di
	test	bx, bx
	je	HercXorLast
	push	bx
HercXorByte:
	lodsb
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	inc	di
	dec	bx
	jne	HercXorByte
	pop	bx
HercXorLast:
	lodsb
	and	al, ch
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	add	si, sourceSkip
	pop	di
	add	di, 2000h
	dec	byte ptr bankRow
	jne	HercXorNext
	sub	di, 7FA6h
	mov	byte ptr bankRow, 4
HercXorNext:
	dec	word ptr rowsLeft
	jne	HercXorRow
	jmp	HercDone
HercCheckAnd:
	cmp	ax, 1
	jne	HercOr
	not	ch
	mov	bx, rowBytes
	dec	bx
HercAndRow:
	push	di
	test	bx, bx
	je	HercAndLast
	push	bx
HercAndByte:
	lodsb
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	inc	di
	dec	bx
	jne	HercAndByte
	pop	bx
HercAndLast:
	lodsb
	or	al, ch
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	add	si, sourceSkip
	pop	di
	add	di, 2000h
	dec	byte ptr bankRow
	jne	HercAndNext
	sub	di, 7FA6h
	mov	byte ptr bankRow, 4
HercAndNext:
	dec	word ptr rowsLeft
	jne	HercAndRow
	jmp	short HercDone
HercOr:
	mov	bx, rowBytes
	dec	bx
HercOrRow:
	push	di
	test	bx, bx
	je	HercOrLast
	push	bx
	; The row skip below is added again after the last byte. Images wider than the
	; clipped area come out slanted. We keep the bug to match the original.
HercOrByte:
	lodsb
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	inc	di
	dec	bx
	jne	HercOrByte
	add	si, sourceSkip
	pop	bx
HercOrLast:
	lodsb
	and	al, ch
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	add	si, sourceSkip
	pop	di
	add	di, 2000h
	dec	byte ptr bankRow
	jne	HercOrNext
	sub	di, 7FA6h
	mov	byte ptr bankRow, 4
HercOrNext:
	dec	word ptr rowsLeft
	jne	HercOrRow
HercDone:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 0Ch
	; Super VGA, 256 colors. gxBumpXGA moves on to the next 64 KB of the screen.
PutBanked::
	mov	bx, x
	mov	ax, y
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bank, dl
	push	word ptr display
	push	word ptr bank
	call	gxSetXGA
	mov	bx, -1
	sub	bx, rowBytes
	mov	bankLastFit, bx
	mov	dx, sourceSkip
	mov	bx, targetSkip
	lds	si, dword ptr [si+imgPixels]
	mov	ax, operation
	cmp	ax, 0
	jne	BankedCheckXor
	jmp	short BankedReplaceRow
BankedCheckXor:
	cmp	ax, 3
	jne	BankedCheckAnd
	jmp	short BankedXorRow
BankedCheckAnd:
	cmp	ax, 1
	jne	BankedGoToOr
	jmp	short BankedAndRow
BankedGoToOr:
	jmp	BankedOrRow
BankedReplaceRow:
	mov	cx, rowBytes
	cmp	di, bankLastFit
	jbe	BankedFast
BankedReplaceByte:
	movsb
	or	di, di
	jne	BankedReplaceNext
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedReplaceNext:
	loop	BankedReplaceByte
	jmp	short BankedReplaceEnd
BankedFast:
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
BankedReplaceEnd:
	add	si, dx
	add	di, bx
	jae	BankedReplaceDone
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedReplaceDone:
	dec	word ptr rowsLeft
	jne	BankedReplaceRow
	jmp	BankedDone
BankedXorRow:
	mov	cx, rowBytes
BankedXorByte:
	lodsb
	xor	es:[di], al
	inc	di
	jne	BankedXorNext
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedXorNext:
	loop	BankedXorByte
	add	si, dx
	add	di, bx
	jae	BankedXorDone
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedXorDone:
	dec	word ptr rowsLeft
	jne	BankedXorRow
	jmp	short BankedDone
BankedAndRow:
	mov	cx, rowBytes
BankedAndByte:
	lodsb
	and	es:[di], al
	inc	di
	jne	BankedAndNext
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedAndNext:
	loop	BankedAndByte
	add	si, dx
	add	di, bx
	jae	BankedAndDone
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedAndDone:
	dec	word ptr rowsLeft
	jne	BankedAndRow
	jmp	short BankedDone
BankedOrRow:
	mov	cx, rowBytes
BankedOrByte:
	lodsb
	or	es:[di], al
	inc	di
	jne	BankedOrNext
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedOrNext:
	loop	BankedOrByte
	add	si, dx
	add	di, bx
	jae	BankedOrDone
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedOrDone:
	dec	word ptr rowsLeft
	jne	BankedOrRow
BankedDone:
	mov	word ptr result, 0
	push	word ptr display
	call	gxResetXGA
	mov	ax, result
	LeaveDriver 0Ch
InstallDrivers endp
	end
