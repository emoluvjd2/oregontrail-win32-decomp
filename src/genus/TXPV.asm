; Draw characters on the VGA screen with 320 by 200 pixels and 256 colors.
;
; Like the drawing routines in gxPI, this is reached with BP still pointing at the
; variables of txCputstring in txPS.

	.model large, pascal
	include genus.inc
	extrn gxBumpVirtual:far
	extrn txPutBold:far
	.data
	extrn txStatus:word

	.code
	public txVgaPut

; Draw the character at DS:SI, one byte of screen memory for each pixel. The low byte of
; "edgeMask" covers the first 8 pixels of a row. A clear bit skips a pixel.
x	equ	<[bp+8]>
y	equ	<[bp+6]>
result	equ	<[bp-2]>
rowsLeft	equ	<[bp-0Ch]>
rowBytes	equ	<[bp-0Eh]>
screenRowBytes	equ	<[bp-10h]>
imageStride	equ	<[bp-12h]>
targetSkip	equ	<[bp-1Ch]>
operation	equ	<[bp-28h]>
ink	equ	<[bp-2Ah]>
paper	equ	<[bp-2Ch]>
face	equ	<[bp-2Eh]>
underlineRow	equ	<[bp-30h]>
direction	equ	<[bp-48h]>
displayRecord	equ	<[bp-58h]>
pixelRoutine	equ	<[bp-5Ch]>
font	equ	<[bp-60h]>
fontImagePtr	equ	<[bp-64h]>
drawWidth	equ	<[bp-7Ah]>
nextY	equ	<[bp-8Ch]>
edgeMask	equ	<[bp-9Ch]>

txVgaPut proc far
	les	di, dword ptr displayRecord
	mov	bx, x
	mov	ax, y
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bx, screenRowBytes
	sub	bx, drawWidth
	mov	targetSkip, bx
	mov	dx, imageStride
	sub	dx, rowBytes
	mov	bx, edgeMask
	cld
	mov	ax, operation
	cmp	ax, 0
	jne	VgaTryXor
	mov	word ptr pixelRoutine, offset VgaReplace
	jmp	short VgaNextRow
VgaTryXor:
	cmp	ax, 3
	jne	VgaTryAnd
	mov	word ptr pixelRoutine, offset VgaXor
	jmp	short VgaNextRow
VgaTryAnd:
	cmp	ax, 1
	jne	VgaUseOr
	mov	word ptr pixelRoutine, offset VgaAnd
	jmp	short VgaNextRow
VgaUseOr:
	mov	word ptr pixelRoutine, offset VgaOr
	jmp	short VgaNextRow
VgaNextRow:
	mov	cx, drawWidth
	mov	bh, bl
VgaNextByte:
	push	cx
	cmp	cx, 8
	jbe	VgaLoadByte
	mov	cx, 8
VgaLoadByte:
	lodsb
	mov	ah, al
	; Carry shifts ones in, so the mask is all ones after the first 8 pixels.
VgaNextPixel:
	mov	al, ink
	stc
	rcl	bh, 1
	jb	VgaCheckBit
	shl	ah, 1
	jmp	short VgaPixelDone
VgaCheckBit:
	shl	ah, 1
	jb	VgaPutPixel
	test	word ptr face, FACE_CLEAR
	jne	VgaPixelDone
	mov	al, paper
VgaPutPixel:
	jmp	word ptr pixelRoutine
VgaXor:
	xor	es:[di], al
	jmp	short VgaPixelDone
VgaAnd:
	and	es:[di], al
	jmp	short VgaPixelDone
VgaOr:
	or	es:[di], al
	jmp	short VgaPixelDone
VgaReplace:
	mov	es:[di], al
VgaPixelDone:
	inc	di
	loop	VgaNextPixel
	pop	cx
	cmp	cx, 8
	jbe	VgaRowEnd
	sub	cx, 8
	jmp	short VgaNextByte
	; Carry means the font image goes on in another 64 KB segment or window.
VgaRowEnd:
	add	si, dx
	jae	VgaRowDone
	push	ax
	push	dx
	clc
	mov	dx, fontImagePtr+2
	mov	ax, fontImagePtr
	call	gxBumpVirtual
	pop	dx
	pop	ax
	jae	VgaRowDone
	mov	result, ax
	jmp	short VgaExit
VgaRowDone:
	add	di, targetSkip
	dec	word ptr rowsLeft
	jne	VgaNextRow
	test	word ptr face, FACE_BOLD or FACE_UNDERLINE
	jne	VgaStyle
	jmp	short VgaDone
VgaStyle:
	lds	si, dword ptr font
	test	word ptr face, FACE_UNDERLINE
	je	VgaCheckBold
	call	VgaUnderline
VgaCheckBold:
	test	word ptr face, FACE_BOLD
	je	VgaDone
	call	txPutBold
VgaDone:
	mov	word ptr result, 0
VgaExit:
	retf
txVgaPut endp

; Underline the character. Only for text that runs to the right. The name is ours.
VgaUnderline proc far
	cmp	word ptr direction, 0
	je	VgaLineCheckClip
	jmp	VgaLineExit
VgaLineCheckClip:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	cmp	word ptr es:[di+statClip], 1
	jne	VgaLineDraw
	mov	ax, nextY
	add	ax, underlineRow
	cmp	ax, es:[di+statTop]
	jb	VgaLineOutside
	cmp	ax, es:[di+statBottom]
	jbe	VgaLineDraw
VgaLineOutside:
	jmp	short VgaLineExit
VgaLineDraw:
	les	di, dword ptr displayRecord
	mov	bx, x
	mov	ax, nextY
	add	ax, underlineRow
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bx, screenRowBytes
	sub	bx, drawWidth
	mov	targetSkip, bx
	mov	dx, imageStride
	sub	dx, rowBytes
	mov	bx, edgeMask
	cld
	mov	ax, operation
	cmp	ax, 0
	jne	VgaLineTryXor
	mov	word ptr pixelRoutine, offset VgaLineReplace
	jmp	short VgaLineStart
VgaLineTryXor:
	cmp	ax, 3
	jne	VgaLineTryAnd
	mov	word ptr pixelRoutine, offset VgaLineXor
	jmp	short VgaLineStart
VgaLineTryAnd:
	cmp	ax, 1
	jne	VgaLineUseOr
	mov	word ptr pixelRoutine, offset VgaLineAnd
	jmp	short VgaLineStart
VgaLineUseOr:
	mov	word ptr pixelRoutine, offset VgaLineOr
VgaLineStart:
	mov	cx, drawWidth
	mov	bh, bl
	mov	cx, drawWidth
	mov	al, ink
VgaLineNextPixel:
	stc
	rcl	bh, 1
	jae	VgaLinePixelDone
	jmp	word ptr pixelRoutine
VgaLineXor:
	xor	es:[di], al
	jmp	short VgaLinePixelDone
VgaLineAnd:
	and	es:[di], al
	jmp	short VgaLinePixelDone
VgaLineOr:
	or	es:[di], al
	jmp	short VgaLinePixelDone
VgaLineReplace:
	mov	es:[di], al
VgaLinePixelDone:
	inc	di
	loop	VgaLineNextPixel
VgaLineExit:
	retf
VgaUnderline endp
	end
