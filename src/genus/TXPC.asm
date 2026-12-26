; Find and clip one character, then hand it to the drawing routine for the screen.
;
; These routines have no variables of their own. BP still points at the variables of
; txCputstring in txPS.

	.model large, pascal
	include genus.inc
	extrn gxMapVirtual:far
	extrn txCga4Put:far
	extrn txCga6Put:far
	extrn txEgaPut:far
	extrn txHercPut:far
	extrn txPutChar:far
	extrn txVgaPut:far
	extrn txVirtualChar:far
	extrn txXGAPut:far
	.data
	extrn txGridX:word
	extrn txGridY:word
	extrn txPinit:word
	extrn txStatus:word

; Address of the drawing routine for each entry in modeRecords. One entry is spare.
drawRoutines	dd	18 dup (-1)

	.code
	public txPutBold
	public txPutInit
	public txPutStringChar

; Draw one character of a string. The drawing routine is reached by a jump and returns to
; txCputstring itself. "result" is -1002 if the character has no width. A character that
; starts past the right edge of the clipping area leaves "result" as it was.
; Clipping can leave x up to 7 pixels left of the clipping area, because only whole bytes of
; the character are skipped. "edgeMask" hides the pixels that are still outside.
x	equ	<[bp+8]>
y	equ	<[bp+6]>
result	equ	<[bp-2]>
shiftAndMask	equ	<[bp-0Ah]>
rowsLeft	equ	<[bp-0Ch]>
rowBytes	equ	<[bp-0Eh]>
screenRowBytes	equ	<[bp-10h]>
imageStride	equ	<[bp-12h]>
sourceSkip	equ	<[bp-1Ch]>
charOffset	equ	<[bp-22h]>
charWidth	equ	<[bp-24h]>
face	equ	<[bp-2Eh]>
firstChar	equ	<[bp-3Ah]>
alignment	equ	<[bp-46h]>
direction	equ	<[bp-48h]>
fontRows	equ	<[bp-50h]>
displayNumber	equ	<[bp-54h]>
displayRecord	equ	<[bp-58h]>
font	equ	<[bp-60h]>
fontImagePtr	equ	<[bp-64h]>
character	equ	<[bp-78h]>
drawWidth	equ	<[bp-7Ah]>
drawHeight	equ	<[bp-7Ch]>
charCount	equ	<[bp-84h]>
nextX	equ	<[bp-8Ah]>
nextY	equ	<[bp-8Ch]>
cellWidth	equ	<[bp-8Eh]>
cellHeight	equ	<[bp-90h]>
clipping	equ	<[bp-92h]>
savedOriginX	equ	<[bp-94h]>
savedOriginY	equ	<[bp-96h]>
sourceX	equ	<[bp-98h]>
sourceY	equ	<[bp-9Ah]>
edgeMask	equ	<[bp-9Ch]>

txPutStringChar proc far
	mov	bx, character
	xor	bh, bh
	mov	character, bx
	sub	bx, firstChar
	shl	bx, 1
	lds	si, dword ptr font
	push	ds
	push	si
	lds	si, dword ptr [si+fontWidths]
	mov	ax, [bx+si]
	mov	charWidth, ax
	pop	si
	pop	ds
	push	ds
	push	si
	lds	si, dword ptr [si+fontOffsets]
	mov	ax, [bx+si]
	mov	charOffset, ax
	pop	si
	pop	ds
	cmp	word ptr charWidth, 0
	jg	FindTarget
	mov	word ptr result, -1002
	jmp	StringCharExit
FindTarget:
	add	si, fontImage
	mov	fontImagePtr+2, ds
	mov	fontImagePtr, si
	mov	ax, [si+imgStride]
	mov	imageStride, ax
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	cmp	word ptr es:[di+statTarget], 1
	jne	FindSize
	mov	ax, x
	mov	nextX, ax
	mov	ax, y
	mov	nextY, ax
	jmp	DrawOffscreen
FindSize:
	mov	ax, charWidth
	mov	drawWidth, ax
	mov	cellWidth, ax
	mov	ax, fontRows
	mov	drawHeight, ax
	mov	cellHeight, ax
	mov	ax, charOffset
	xor	bx, bx
	cmp	word ptr direction, 0
	je	StorePlace
	cmp	word ptr direction, 2
	je	PlaceLeft
	mov	ax, charWidth
	mov	drawHeight, ax
	mov	cellHeight, ax
	mov	bx, fontRows
	mov	drawWidth, bx
	mov	cellWidth, bx
	cmp	word ptr direction, 1
	je	PlaceUp
	cmp	word ptr direction, 3
	je	PlaceDown
	jmp	StringCharExit
	; txCputstring moves on only by the gap in this direction, so move back by the width
	; of each character here. A string of one character stays where it is.
PlaceUp:
	xor	ax, ax
	mov	bx, charOffset
	cmp	word ptr charCount, 1
	je	StorePlace
	mov	dx, charWidth
	sub	y, dx
	jmp	short StorePlace
PlaceLeft:
	cmp	word ptr charCount, 1
	je	StorePlace
	mov	dx, charWidth
	sub	x, dx
	jmp	short StorePlace
	; For vertical text the characters are stacked in the image, one below the other.
PlaceDown:
	xor	ax, ax
	mov	bx, charOffset
StorePlace:
	mov	sourceX, ax
	mov	sourceY, bx
	mov	ax, x
	mov	nextX, ax
	mov	ax, y
	mov	nextY, ax
	mov	word ptr edgeMask, 0FFh
	cmp	word ptr clipping, 1
	je	CheckRightEdge
	jmp	MapSource
CheckRightEdge:
	mov	ax, x
	cmp	ax, es:[di+statRight]
	jle	CheckLeftEdge
	jmp	StringCharExit
CheckLeftEdge:
	add	ax, drawWidth
	dec	ax
	cmp	ax, es:[di+statLeft]
	jge	CheckBottomEdge
	jmp	NothingToDraw
CheckBottomEdge:
	mov	ax, y
	cmp	ax, es:[di+statBottom]
	jle	CheckTopEdge
	jmp	NothingToDraw
CheckTopEdge:
	add	ax, drawHeight
	dec	ax
	cmp	ax, es:[di+statTop]
	jge	ClipLeft
	jmp	NothingToDraw
ClipLeft:
	mov	ax, es:[di+statLeft]
	cmp	x, ax
	jge	ClipRight
	sub	ax, x
	mov	cx, ax
	and	ax, 0F8h
	and	cx, 7
	ror	word ptr edgeMask, cl
	add	x, ax
	add	sourceX, ax
	sub	drawWidth, ax
ClipRight:
	mov	ax, x
	add	ax, drawWidth
	dec	ax
	cmp	ax, es:[di+statRight]
	jle	ClipTop
	sub	ax, es:[di+statRight]
	sub	drawWidth, ax
ClipTop:
	mov	ax, y
	cmp	ax, es:[di+statTop]
	jge	ClipBottom
	mov	ax, es:[di+statTop]
	sub	ax, y
	add	y, ax
	add	sourceY, ax
	sub	drawHeight, ax
ClipBottom:
	mov	ax, y
	add	ax, drawHeight
	dec	ax
	cmp	ax, es:[di+statBottom]
	jle	MapSource
	sub	ax, es:[di+statBottom]
	sub	drawHeight, ax
MapSource:
	push	ds
	push	si
	push	word ptr sourceX
	push	word ptr sourceY
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	FindRowBytes
	mov	result, ax
	jmp	short StringCharExit
FindRowBytes:
	mov	ds, dx
	mov	si, ax
	xor	dx, dx
	mov	ax, drawWidth
	mov	bx, 8
	div	bx
	or	dx, dx
	je	FindLastMask
	inc	ax
FindLastMask:
	mov	rowBytes, ax
	mov	ax, drawWidth
	mov	cl, 7
	xor	cl, al
	inc	cl
	and	cl, 7
	mov	ch, 0FFh
	shl	ch, cl
	mov	shiftAndMask[1], ch
	les	di, dword ptr displayRecord
	mov	ax, es:[di+dispRowBytes]
	mov	screenRowBytes, ax
	mov	ax, imageStride
	sub	ax, rowBytes
	mov	sourceSkip, ax
	mov	ax, drawHeight
	mov	rowsLeft, ax
	mov	ax, @data
	mov	es, ax
	mov	di, offset drawRoutines
	mov	bx, displayNumber
	shl	bx, 1
	shl	bx, 1
	jmp	dword ptr es:[bx+di]
DrawOffscreen:
	jmp	txVirtualChar
NothingToDraw:
	mov	word ptr result, 0
StringCharExit:
	retf
txPutStringChar endp

; Fill in the table of drawing routines, in the order of modeRecords in gxSD.
txPutInit proc far
	LoadData
	mov	bx, offset drawRoutines
	mov	word ptr [bx], offset txCga4Put
	mov	word ptr [bx+2], seg txCga4Put
	add	bx, 4
	mov	word ptr [bx], offset txCga6Put
	mov	word ptr [bx+2], seg txCga6Put
	add	bx, 4
	mov	word ptr [bx], offset txEgaPut
	mov	word ptr [bx+2], seg txEgaPut
	add	bx, 4
	mov	word ptr [bx], offset txEgaPut
	mov	word ptr [bx+2], seg txEgaPut
	add	bx, 4
	mov	word ptr [bx], offset txEgaPut
	mov	word ptr [bx+2], seg txEgaPut
	add	bx, 4
	mov	word ptr [bx], offset txEgaPut
	mov	word ptr [bx+2], seg txEgaPut
	add	bx, 4
	mov	word ptr [bx], offset txEgaPut
	mov	word ptr [bx+2], seg txEgaPut
	add	bx, 4
	mov	word ptr [bx], offset txEgaPut
	mov	word ptr [bx+2], seg txEgaPut
	add	bx, 4
	mov	word ptr [bx], offset txVgaPut
	mov	word ptr [bx+2], seg txVgaPut
	add	bx, 4
	mov	word ptr [bx], offset txHercPut
	mov	word ptr [bx+2], seg txHercPut
	add	bx, 4
	mov	word ptr [bx], offset txXGAPut
	mov	word ptr [bx+2], seg txXGAPut
	add	bx, 4
	mov	word ptr [bx], offset txEgaPut
	mov	word ptr [bx+2], seg txEgaPut
	add	bx, 4
	mov	word ptr [bx], offset txXGAPut
	mov	word ptr [bx+2], seg txXGAPut
	add	bx, 4
	mov	word ptr [bx], offset txXGAPut
	mov	word ptr [bx+2], seg txXGAPut
	add	bx, 4
	mov	word ptr [bx], offset txEgaPut
	mov	word ptr [bx+2], seg txEgaPut
	add	bx, 4
	mov	word ptr [bx], offset txXGAPut
	mov	word ptr [bx+2], seg txXGAPut
	add	bx, 4
	mov	word ptr [bx], offset txXGAPut
	mov	word ptr [bx+2], seg txXGAPut
	add	bx, 4
	mov	byte ptr txPinit, 1
	retf
txPutInit endp

; Make a character bold by drawing it again one pixel over, with a clear background. DS:SI is
; the font. The viewport origin and the text grid are turned off meanwhile, because the
; position already includes them. This calls txPutChar, so the second drawing has its own
; set of variables.
txPutBold proc far
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	mov	dx, es:[di+statOriginX]
	mov	savedOriginX, dx
	mov	word ptr es:[di+statOriginX], 0
	mov	dx, es:[di+statOriginY]
	mov	savedOriginY, dx
	mov	word ptr es:[di+statOriginY], 0
	push	word ptr es:txGridX
	push	word ptr es:txGridY
	mov	word ptr es:txGridX, 1
	mov	word ptr es:txGridY, 1
	mov	ax, nextX
	mov	bx, nextY
	mov	dx, direction
	cmp	dx, 0
	jne	BoldUp
	mov	cx, 108h
	inc	ax
	jmp	short DrawAgain
BoldUp:
	cmp	dx, 1
	jne	BoldLeft
	mov	cx, 108h
	dec	bx
	jmp	short DrawAgain
BoldLeft:
	cmp	dx, 2
	jne	BoldDown
	mov	cx, 101h
	dec	ax
	jmp	short DrawAgain
BoldDown:
	cmp	dx, 3
	jne	RestoreGrid
	mov	cx, 101h
	inc	bx
DrawAgain:
	mov	word ptr [si+fontFace], FACE_CLEAR
	mov	[si+fontAlignment], cx
	push	word ptr character
	push	ax
	push	bx
	call	txPutChar
	mov	dx, alignment
	mov	[si+fontAlignment], dx
	mov	dx, face
	mov	[si+fontFace], dx
RestoreGrid:
	pop	word ptr es:txGridY
	pop	word ptr es:txGridX
	mov	dx, savedOriginX
	mov	es:[di+statOriginX], dx
	mov	dx, savedOriginY
	mov	es:[di+statOriginY], dx
	retf
txPutBold endp
	end
