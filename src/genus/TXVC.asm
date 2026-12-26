; Draw characters into an offscreen image.
;
; Like the drawing routines in gxPI, this is reached with BP still pointing at the variables
; of txCputstring in txPS. It goes through txPutPixel for every pixel, so it works for
; every kind of image, and clipping is done there.

	.model large, pascal
	include genus.inc
	extrn gxBumpVirtual:far
	extrn gxMapVirtual:far
	extrn txGetActiveVirtual:far
	extrn txPutBold:far
	extrn txPutPixel:far

	.code
	public txVirtualChar

; Draw one character. When the font and the target are both in expanded, disk or extended
; memory of the same type, they share one window of four 16 KB pages. Each gets
; half of it while drawing. The exit gives the whole window back to both.
x	equ	<[bp+8]>
y	equ	<[bp+6]>
result	equ	<[bp-2]>
rowsLeft	equ	<[bp-0Ch]>
rowBytes	equ	<[bp-0Eh]>
targetStride	equ	<[bp-10h]>
imageStride	equ	<[bp-12h]>
charOffset	equ	<[bp-22h]>
charWidth	equ	<[bp-24h]>
operation	equ	<[bp-28h]>
ink	equ	<[bp-2Ah]>
paper	equ	<[bp-2Ch]>
face	equ	<[bp-2Eh]>
underlineRow	equ	<[bp-30h]>
direction	equ	<[bp-48h]>
fontRows	equ	<[bp-50h]>
font	equ	<[bp-60h]>
fontImagePtr	equ	<[bp-64h]>
sourceLimit	equ	<[bp-66h]>
targetImage	equ	<[bp-6Eh]>
targetLimit	equ	<[bp-70h]>
pixelX	equ	<[bp-72h]>
pixelY	equ	<[bp-74h]>
rowBits	equ	<[bp-76h]>
drawWidth	equ	<[bp-7Ah]>
drawHeight	equ	<[bp-7Ch]>
charCount	equ	<[bp-84h]>
nextX	equ	<[bp-8Ah]>
nextY	equ	<[bp-8Ch]>
cellWidth	equ	<[bp-8Eh]>
cellHeight	equ	<[bp-90h]>

txVirtualChar proc far
	mov	word ptr sourceLimit, 0
	mov	word ptr targetLimit, 0
	push	ss
	lea	ax, targetImage
	push	ax
	call	txGetActiveVirtual
	lds	si, dword ptr fontImagePtr
	les	di, dword ptr targetImage
	mov	ax, [si+imgMemoryType]
	cmp	ax, es:[di+imgMemoryType]
	jne	FindSize
	cmp	ax, 0
	je	FindSize
	mov	bx, 8000h
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 2
	mov	sourceLimit, bx
	mov	word ptr es:[di+imgFirstSlot], 2
	mov	word ptr es:[di+imgSlotCount], 2
	mov	targetLimit, bx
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
	je	MapSource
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
	jmp	RestoreWindow
	; txCputstring moves on only by the gap in this direction, so move back by the width
	; of each character here. A string of one character stays where it is.
PlaceUp:
	xor	ax, ax
	mov	bx, charOffset
	cmp	word ptr charCount, 1
	je	MapSource
	mov	dx, charWidth
	sub	y, dx
	jmp	short MapSource
PlaceLeft:
	cmp	word ptr charCount, 1
	je	MapSource
	mov	dx, charWidth
	sub	x, dx
	jmp	short MapSource
	; For vertical text the characters are stacked in the image, one below the other.
PlaceDown:
	xor	ax, ax
	mov	bx, charOffset
MapSource:
	push	ds
	push	si
	push	ax
	push	bx
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	FindRowBytes
	mov	result, ax
	jmp	RestoreWindow
FindRowBytes:
	mov	ds, dx
	mov	si, ax
	les	di, dword ptr targetImage
	mov	ax, es:[di+imgStride]
	mov	targetStride, ax
	mov	ax, drawWidth
	mov	bx, ax
	shr	ax, 1
	shr	ax, 1
	shr	ax, 1
	mov	rowBytes, ax
	shl	ax, 1
	shl	ax, 1
	shl	ax, 1
	cmp	ax, bx
	je	StartRows
	inc	word ptr rowBytes
StartRows:
	mov	ax, drawHeight
	mov	rowsLeft, ax
	mov	dx, imageStride
	sub	dx, rowBytes
	mov	ax, x
	mov	pixelX, ax
	mov	nextX, ax
	mov	ax, y
	mov	pixelY, ax
	mov	nextY, ax
	cld
NextRow:
	mov	cx, drawWidth
NextByte:
	push	cx
	cmp	cx, 8
	jbe	LoadByte
	mov	cx, 8
LoadByte:
	xor	ax, ax
	lodsb
	mov	rowBits, ax
NextPixel:
	xor	bx, bx
	mov	bl, ink
	mov	ax, rowBits
	shl	al, 1
	mov	rowBits, ax
	jb	PutPixel
	test	word ptr face, FACE_CLEAR
	jne	PixelDone
	mov	bl, paper
PutPixel:
	push	cx
	push	dx
	push	word ptr pixelX
	push	word ptr pixelY
	push	bx
	push	word ptr operation
	call	txPutPixel
	pop	dx
	pop	cx
PixelDone:
	inc	word ptr pixelX
	loop	NextPixel
	pop	cx
	cmp	cx, 8
	jbe	NextSourceRow
	sub	cx, 8
	jmp	short NextByte
NextSourceRow:
	add	si, dx
	jb	BumpSource
	cmp	word ptr sourceLimit, 0
	je	RowDone
	cmp	si, sourceLimit
	jb	RowDone
BumpSource:
	push	dx
	clc
	mov	dx, fontImagePtr+2
	mov	ax, fontImagePtr
	call	gxBumpVirtual
	pop	dx
	jae	RowDone
	mov	result, ax
	jmp	short RestoreWindow
RowDone:
	inc	word ptr pixelY
	mov	ax, x
	mov	pixelX, ax
	dec	word ptr rowsLeft
	je	CheckStyle
	jmp	NextRow
CheckStyle:
	test	word ptr face, FACE_BOLD or FACE_UNDERLINE
	jne	Style
	jmp	short CharDone
Style:
	lds	si, dword ptr font
	test	word ptr face, FACE_UNDERLINE
	jne	DrawUnderline
	jmp	short CheckBold
DrawUnderline:
	call	VirtualUnderline
CheckBold:
	test	word ptr face, FACE_BOLD
	je	CharDone
	call	txPutBold
CharDone:
	mov	word ptr result, 0
RestoreWindow:
	lds	si, dword ptr fontImagePtr
	les	di, dword ptr targetImage
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	retf
txVirtualChar endp

; Underline the character. Only for text that runs to the right. The name is ours.
VirtualUnderline proc far
	cmp	word ptr direction, 0
	jne	UnderlineExit
	mov	ax, x
	mov	bx, y
	add	bx, underlineRow
	mov	cx, drawWidth
UnderlinePixel:
	push	ax
	push	bx
	push	cx
	push	ax
	push	bx
	push	word ptr ink
	push	word ptr operation
	call	txPutPixel
	pop	cx
	pop	bx
	pop	ax
	inc	ax
	loop	UnderlinePixel
UnderlineExit:
	retf
VirtualUnderline endp
	end
