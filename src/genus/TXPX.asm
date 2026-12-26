; Draw characters on extended VGA screens with 256 colors.
;
; Like the drawing routines in gxPI, this is reached with BP still pointing at the
; variables of txCputstring in txPS.
;
; Screen memory is reached through a 64 KB window, so gxBumpXGA selects the next bank
; whenever DI wraps around.

	.model large, pascal
	include genus.inc
	extrn gxBumpVirtual:far
	extrn gxBumpXGA:far
	extrn gxResetXGA:far
	extrn gxSetXGA:far
	extrn txPutBold:far
	.data
	extrn txStatus:word

	.code
	public txXGAPut

; Draw the character at DS:SI, one byte of screen memory for each pixel. The low byte of
; "edgeMask" covers the first 8 pixels of a row. A clear bit skips a pixel. The bank routines
; are given "result" as the display page, but they do not use it.
x	equ	<[bp+8]>
y	equ	<[bp+6]>
result	equ	<[bp-2]>
rowsLeft	equ	<[bp-0Ch]>
rowBytes	equ	<[bp-0Eh]>
screenRowBytes	equ	<[bp-10h]>
imageStride	equ	<[bp-12h]>
bank	equ	<[bp-14h]>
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

txXGAPut proc far
	les	di, dword ptr displayRecord
	mov	bx, x
	mov	ax, y
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bank, dl
	push	word ptr result
	push	word ptr bank
	call	gxSetXGA
	mov	bx, screenRowBytes
	sub	bx, drawWidth
	mov	targetSkip, bx
	mov	dx, imageStride
	sub	dx, rowBytes
	mov	bx, edgeMask
	cld
	mov	ax, operation
	cmp	ax, 0
	jne	XgaTryXor
	mov	word ptr pixelRoutine, offset XgaReplace
	jmp	short XgaNextRow
XgaTryXor:
	cmp	ax, 3
	jne	XgaTryAnd
	mov	word ptr pixelRoutine, offset XgaXor
	jmp	short XgaNextRow
XgaTryAnd:
	cmp	ax, 1
	jne	XgaUseOr
	mov	word ptr pixelRoutine, offset XgaAnd
	jmp	short XgaNextRow
XgaUseOr:
	mov	word ptr pixelRoutine, offset XgaOr
	jmp	short XgaNextRow
XgaNextRow:
	mov	cx, drawWidth
	mov	bh, bl
XgaNextByte:
	push	cx
	cmp	cx, 8
	jbe	XgaLoadByte
	mov	cx, 8
XgaLoadByte:
	lodsb
	mov	ah, al
	; Carry shifts ones in, so the mask is all ones after the first 8 pixels.
XgaNextPixel:
	mov	al, ink
	stc
	rcl	bh, 1
	jb	XgaCheckBit
	shl	ah, 1
	jmp	short XgaPixelDone
XgaCheckBit:
	shl	ah, 1
	jb	XgaPutPixel
	test	word ptr face, FACE_CLEAR
	jne	XgaPixelDone
	mov	al, paper
XgaPutPixel:
	jmp	word ptr pixelRoutine
XgaReplace:
	mov	es:[di], al
	jmp	short XgaPixelDone
XgaXor:
	xor	es:[di], al
	jmp	short XgaPixelDone
XgaAnd:
	and	es:[di], al
	jmp	short XgaPixelDone
XgaOr:
	or	es:[di], al
	jmp	short XgaPixelDone
XgaPixelDone:
	inc	di
	jne	XgaCountPixel
	inc	byte ptr bank
	push	word ptr result
	push	word ptr bank
	call	gxBumpXGA
XgaCountPixel:
	loop	XgaNextPixel
	pop	cx
	cmp	cx, 8
	jbe	XgaRowEnd
	sub	cx, 8
	jmp	short XgaNextByte
	; Carry means the font image goes on in another 64 KB segment or window.
XgaRowEnd:
	add	si, dx
	jae	XgaNextTargetRow
	push	ax
	push	dx
	clc
	mov	dx, fontImagePtr+2
	mov	ax, fontImagePtr
	call	gxBumpVirtual
	pop	dx
	pop	ax
	jae	XgaNextTargetRow
	mov	result, ax
	jmp	short XgaExit
XgaNextTargetRow:
	add	di, targetSkip
	jae	XgaRowDone
	inc	byte ptr bank
	push	word ptr result
	push	word ptr bank
	call	gxBumpXGA
XgaRowDone:
	dec	word ptr rowsLeft
	je	XgaCheckStyle
	jmp	XgaNextRow
XgaCheckStyle:
	test	word ptr face, FACE_BOLD or FACE_UNDERLINE
	jne	XgaStyle
	jmp	short XgaResetBank
XgaStyle:
	lds	si, dword ptr font
	test	word ptr face, FACE_UNDERLINE
	je	XgaCheckBold
	call	XgaUnderline
XgaCheckBold:
	test	word ptr face, FACE_BOLD
	je	XgaResetBank
	call	txPutBold
	jmp	short XgaDone
	; After bold text this is not needed, because the second drawing has already done it.
XgaResetBank:
	push	word ptr result
	call	gxResetXGA
XgaDone:
	mov	word ptr result, 0
XgaExit:
	retf
txXGAPut endp

; Underline the character. Only for text that runs to the right. The name is ours.
; The jumps at the start skip the test for the operation and the clipping area, so nothing
; reaches that part. The line starts from the clipped y rather than from the top of the
; character, so it is too low when the top is clipped and can be drawn outside the area.
XgaUnderline proc far
	cmp	word ptr direction, 0
	je	XgaLineDraw
	jmp	XgaLineExit
	; Nothing reaches the next lines, down to XgaLineDraw.
	cmp	word ptr operation, 0
	je	XgaLineCheckClip
	jmp	XgaLineExit
XgaLineCheckClip:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	cmp	word ptr es:[di+statClip], 1
	jne	XgaLineDraw
	mov	ax, nextY
	add	ax, underlineRow
	cmp	ax, es:[di+statTop]
	jb	XgaLineOutside
	cmp	ax, es:[di+statBottom]
	jbe	XgaLineDraw
XgaLineOutside:
	jmp	XgaLineExit
XgaLineDraw:
	les	di, dword ptr displayRecord
	mov	bx, x
	mov	ax, y
	add	ax, underlineRow
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bank, dl
	push	word ptr result
	push	word ptr bank
	call	gxSetXGA
	mov	bx, screenRowBytes
	sub	bx, drawWidth
	mov	targetSkip, bx
	mov	dx, imageStride
	sub	dx, rowBytes
	mov	bx, edgeMask
	cld
	mov	ax, operation
	cmp	ax, 0
	jne	XgaLineTryXor
	mov	word ptr pixelRoutine, offset XgaLineReplace
	jmp	short XgaLineStart
XgaLineTryXor:
	cmp	ax, 3
	jne	XgaLineTryAnd
	mov	word ptr pixelRoutine, offset XgaLineXor
	jmp	short XgaLineStart
XgaLineTryAnd:
	cmp	ax, 1
	jne	XgaLineUseOr
	mov	word ptr pixelRoutine, offset XgaLineAnd
	jmp	short XgaLineStart
XgaLineUseOr:
	mov	word ptr pixelRoutine, offset XgaLineOr
XgaLineStart:
	mov	cx, drawWidth
	mov	bh, bl
	mov	cx, drawWidth
	mov	al, ink
XgaLineNextPixel:
	stc
	rcl	bh, 1
	jae	XgaLinePixelDone
	jmp	word ptr pixelRoutine
XgaLineXor:
	xor	es:[di], al
	jmp	short XgaLinePixelDone
XgaLineAnd:
	and	es:[di], al
	jmp	short XgaLinePixelDone
XgaLineOr:
	or	es:[di], al
	jmp	short XgaLinePixelDone
XgaLineReplace:
	mov	es:[di], al
XgaLinePixelDone:
	inc	di
	jne	XgaLineCountPixel
	inc	byte ptr bank
	push	word ptr result
	push	word ptr bank
	call	gxBumpXGA
XgaLineCountPixel:
	loop	XgaLineNextPixel
XgaLineExit:
	retf
XgaUnderline endp
	end
