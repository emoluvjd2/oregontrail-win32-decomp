; Draw characters on EGA and VGA screens with up to 16 colors.
;
; Like the drawing routines in gxPI, these are reached with BP still pointing at the
; variables of txCputstring in txPS.

	.model large, pascal
	include genus.inc
	extrn txPutBold:far
	.data
	extrn txStatus:word

	.code
	public txEgaPut

; Draw the character at DS:SI. The bit mask register chooses the pixels, first for the
; ink and then for the paper.
x	equ	<[bp+8]>
y	equ	<[bp+6]>
result	equ	<[bp-2]>
shiftAndMask	equ	<[bp-0Ah]>
rowsLeft	equ	<[bp-0Ch]>
rowBytes	equ	<[bp-0Eh]>
screenRowBytes equ	<[bp-10h]>
imageStride	equ	<[bp-12h]>
sourceSkip	equ	<[bp-1Ch]>
lastMask	equ	<[bp-1Eh]>
extraMask	equ	<[bp-20h]>
operation	equ	<[bp-28h]>
ink	equ	<[bp-2Ah]>
paper	equ	<[bp-2Ch]>
face	equ	<[bp-2Eh]>
displayRecord	equ	<[bp-58h]>
pageNumber	equ	<[bp-5Ah]>
font	equ	<[bp-60h]>
edgeMask	equ	<[bp-9Ch]>
middleMask	equ	<[bp-9Fh]>
firstMask	equ	<[bp-0A0h]>
planes	equ	<[bp-0A2h]>

txEgaPut proc far
	mov	cx, x
	cmp	cx, 0
	jge	EgaFindShift
	add	cx, 8
EgaFindShift:
	mov	ax, cx
	xor	al, 7
	inc	al
	and	al, 7
	mov	shiftAndMask, al
	les	di, dword ptr displayRecord
	mov	ax, es:[di+dispPageSize]
	mov	bx, pageNumber
	mul	bx
	push	ax
	mov	bx, cx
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
	mov	al, 5
	mov	ah, 0Ah
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 7
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 2
	mov	ah, 0Fh
	mov	dx, 3C4h
	out	dx, ax
	cmp	byte ptr planes, 1
	jne	EgaChooseRoutine
	cmp	word ptr ink, 0
	je	EgaCheckPaper
	mov	word ptr ink, 0Fh
EgaCheckPaper:
	cmp	word ptr paper, 0
	je	EgaChooseRoutine
	mov	word ptr paper, 0Fh
EgaChooseRoutine:
	mov	cx, shiftAndMask
	cld
	cmp	word ptr shiftAndMask, 0FF00h
	jne	EgaShifted
	cmp	word ptr edgeMask, 0FFh
	jne	EgaShifted
	mov	cx, rowBytes
	mov	bh, ink
	mov	bl, paper
	mov	dx, 3CEh
	mov	al, 8
EgaFastRow:
	push	di
	push	cx
EgaFastByte:
	mov	ah, [si]
	out	dx, ax
	and	es:[di], bh
	test	word ptr face, FACE_CLEAR
	jne	EgaFastNext
	not	ah
	out	dx, ax
	and	es:[di], bl
EgaFastNext:
	inc	si
	inc	di
	loop	EgaFastByte
	pop	cx
	pop	di
	add	si, sourceSkip
	add	di, screenRowBytes
	dec	word ptr rowsLeft
	jne	EgaFastRow
	jmp	EgaFinish
EgaShifted:
	xor	bh, bh
EgaFindMasks:
	mov	bl, edgeMask
	mov	al, ch
	cbw
	cmp	word ptr rowBytes, 1
	jne	EgaMasksReady
	and	bl, ch
	mov	ah, ch
	and	ah, edgeMask
	xor	al, al
EgaMasksReady:
	push	bx
	shl	ax, cl
	shl	bx, cl
	mov	lastMask, ah
	mov	extraMask, al
	mov	firstMask, bh
	pop	bx
	mov	al, 0FFh
	cmp	byte ptr firstMask, 0
	jne	EgaMiddleMask
	mov	bh, 0FFh
	rol	bx, cl
	mov	al, bl
EgaMiddleMask:
	mov	middleMask, al
	mov	bx, rowBytes
	mov	dx, 3CEh
	mov	al, 8
EgaRow:
	push	di
	push	si
	push	bx
	lodsw
	dec	si
	test	cl, cl
	jne	EgaFirst
	dec	bx
	jne	EgaCheckMiddle
	jmp	EgaLastByte
EgaFirst:
	rol	ax, cl
	cmp	word ptr x, 0
	jl	EgaFirstSkipped
	push	bx
	mov	bh, ink
	mov	bl, paper
	push	ax
	mov	al, 8
	and	ah, firstMask
	out	dx, ax
	and	es:[di], bh
	test	word ptr face, FACE_CLEAR
	jne	EgaFirstDone
	not	ah
	and	ah, firstMask
	out	dx, ax
	and	es:[di], bl
EgaFirstDone:
	pop	ax
	pop	bx
	inc	di
EgaFirstSkipped:
	dec	bx
EgaCheckMiddle:
	dec	bx
	jg	EgaSecondByte
	mov	bl, middleMask
	and	lastMask, bl
	jmp	short EgaLastByte
EgaSecondByte:
	push	bx
	mov	bh, ink
	mov	bl, paper
	xchg	ah, al
	and	ah, middleMask
	mov	al, 8
	out	dx, ax
	and	es:[di], bh
	test	word ptr face, FACE_CLEAR
	jne	EgaMiddleNext
	not	ah
	and	ah, middleMask
	out	dx, ax
	and	es:[di], bl
	jmp	short EgaMiddleNext
EgaMiddleByte:
	push	bx
	mov	bh, ink
	mov	bl, paper
	xchg	ah, al
	mov	al, 8
	out	dx, ax
	and	es:[di], bh
	test	word ptr face, FACE_CLEAR
	jne	EgaMiddleNext
	not	ah
	out	dx, ax
	and	es:[di], bl
EgaMiddleNext:
	pop	bx
	inc	di
	lodsw
	dec	si
	rol	ax, cl
	dec	bx
	jne	EgaMiddleByte
EgaLastByte:
	mov	bh, ink
	mov	bl, paper
	push	ax
	xchg	ah, al
	and	ah, lastMask
	mov	al, 8
	out	dx, ax
	and	es:[di], bh
	test	word ptr face, FACE_CLEAR
	jne	EgaExtraByte
	not	ah
	and	ah, lastMask
	out	dx, ax
	and	es:[di], bl
EgaExtraByte:
	pop	ax
	and	ah, extraMask
	mov	al, 8
	out	dx, ax
	and	es:[di+1], bh
	test	word ptr face, FACE_CLEAR
	jne	EgaRowEnd
	not	ah
	and	ah, extraMask
	out	dx, ax
	and	es:[di+1], bl
EgaRowEnd:
	pop	bx
	pop	si
	pop	di
	add	si, imageStride
	add	di, screenRowBytes
	dec	word ptr rowsLeft
	je	EgaFinish
	jmp	EgaRow
EgaFinish:
	test	word ptr face, FACE_BOLD or FACE_UNDERLINE
	jne	EgaStyle
	jmp	short EgaExit
EgaStyle:
	lds	si, dword ptr font
	test	word ptr face, FACE_UNDERLINE
	je	EgaCheckBold
	call	EgaUnderline
EgaCheckBold:
	test	word ptr face, FACE_BOLD
	je	EgaExit
	call	txPutBold
EgaExit:
	mov	al, 2
	mov	ah, 0Fh
	mov	dx, 3C4h
	out	dx, ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 3
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 5
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 7
	mov	ah, 0Fh
	mov	dx, 3CEh
	out	dx, ax
	mov	word ptr result, 0
	retf
txEgaPut endp

; Underline the character. Only for text that runs to the right and replaces the screen.
underlineRow	equ	<[bp-30h]>
direction	equ	<[bp-48h]>
nextY	equ	<[bp-8Ch]>

EgaUnderline proc far
	cmp	word ptr direction, 0
	je	EgaLineCheckOperation
	jmp	EgaLineExit
EgaLineCheckOperation:
	cmp	word ptr operation, 0
	je	EgaLineCheckClip
	jmp	EgaLineExit
EgaLineCheckClip:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	cmp	word ptr es:[di+statClip], 1
	jne	EgaLineDraw
	mov	ax, nextY
	add	ax, underlineRow
	cmp	ax, es:[di+statTop]
	jb	EgaLineOutside
	cmp	ax, es:[di+statBottom]
	jbe	EgaLineDraw
EgaLineOutside:
	jmp	EgaLineExit
EgaLineDraw:
	les	di, dword ptr displayRecord
	mov	ax, es:[di+dispPageSize]
	mov	bx, pageNumber
	mul	bx
	push	ax
	mov	bx, x
	cmp	bx, 0
	jge	EgaLineAddress
	add	bx, 8
EgaLineAddress:
	mov	ax, nextY
	add	ax, underlineRow
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	cmp	word ptr shiftAndMask, 0FF00h
	jne	EgaLineShifted
	cmp	word ptr edgeMask, 0FFh
	jne	EgaLineShifted
	mov	cx, rowBytes
	mov	bh, ink
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
EgaLineFastByte:
	and	es:[di], bh
	inc	di
	loop	EgaLineFastByte
	jmp	short EgaLineExit
EgaLineShifted:
	mov	cx, rowBytes
	mov	bx, shiftAndMask
	mov	bh, ink
	mov	dx, 3CEh
	mov	al, 8
	mov	ah, 0FFh
	test	bl, bl
	jne	EgaLineFirst
	dec	cx
	jne	EgaLineCheckMiddle
	jmp	short EgaLineLast
EgaLineFirst:
	cmp	word ptr x, 0
	jl	EgaLineFirstSkipped
	and	ah, firstMask
	out	dx, ax
	and	es:[di], bh
	mov	ah, 0FFh
	inc	di
EgaLineFirstSkipped:
	dec	cx
EgaLineCheckMiddle:
	dec	cx
	jg	EgaLineMiddle
	mov	ah, middleMask
	and	lastMask, ah
	jmp	short EgaLineLast
EgaLineMiddle:
	mov	ah, middleMask
	out	dx, ax
	and	es:[di], bh
	mov	ah, 0FFh
	out	dx, ax
	jmp	short EgaLineNext
EgaLineMiddleByte:
	and	es:[di], bh
EgaLineNext:
	inc	di
	loop	EgaLineMiddleByte
EgaLineLast:
	mov	ah, lastMask
	out	dx, ax
	and	es:[di], bh
	mov	ah, extraMask
	out	dx, ax
	and	es:[di+1], bh
EgaLineExit:
	retf
EgaUnderline endp
	end
