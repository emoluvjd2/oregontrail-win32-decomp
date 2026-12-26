; Draw characters on Hercules screens with 720 by 348 pixels and two colors.
;
; Like the drawing routines in gxPI, this is reached with BP still pointing at the
; variables of txCputstring in txPS.

	.model large, pascal
	include genus.inc
	extrn txPutBold:far
	.data
	extrn txStatus:word

	.code
	public txHercPut

; Draw the character at DS:SI. Each byte of the font is shifted right and lands in two bytes
; of the screen. When x is negative the first of the two is off the screen, so only the
; second is written. "startKeep" and "endKeep" mark the screen pixels to leave alone.
; Any color except zero draws lit pixels on black. Zero reverses that.
x	equ	<[bp+8]>
y	equ	<[bp+6]>
result	equ	<[bp-2]>
banksLeft	equ	<[bp-6]>
invertMask	equ	<[bp-8]>
shiftAndMask	equ	<[bp-0Ah]>
rowsLeft	equ	<[bp-0Ch]>
rowBytes	equ	<[bp-0Eh]>
imageStride	equ	<[bp-12h]>
sourceSkip	equ	<[bp-1Ch]>
operation	equ	<[bp-28h]>
ink	equ	<[bp-2Ah]>
face	equ	<[bp-2Eh]>
underlineRow	equ	<[bp-30h]>
direction	equ	<[bp-48h]>
displayRecord	equ	<[bp-58h]>
pageNumber	equ	<[bp-5Ah]>
font	equ	<[bp-60h]>
nextY	equ	<[bp-8Ch]>
edgeMask	equ	<[bp-9Ch]>
startKeep	equ	<[bp-9Ch]>
endKeep	equ	<[bp-9Eh]>
startMask	equ	<[bp-0A0h]>

txHercPut proc far
	mov	cx, x
	cmp	cx, 0
	jge	HercFindShift
	add	cx, 8
HercFindShift:
	push	cx
	and	cl, 7
	mov	shiftAndMask, cl
	mov	ax, edgeMask
	mov	bx, ax
	xchg	ah, al
	ror	ax, cl
	xchg	ah, al
	mov	startMask, ax
	mov	al, edgeMask
	xor	ah, ah
	ror	ax, cl
	not	ax
	mov	startKeep, ax
	mov	al, shiftAndMask[1]
	xor	ah, ah
	ror	ax, cl
	not	ax
	mov	endKeep, ax
	pop	cx
	cmp	word ptr rowBytes, 1
	jne	HercFindColor
	mov	ax, startKeep
	or	endKeep, ax
	and	shiftAndMask[1], bl
	; Font bits are XORed with this mask, which reverses them for ink 0.
HercFindColor:
	mov	word ptr invertMask, -1
	cmp	word ptr ink, 0
	je	HercFindAddress
	mov	word ptr invertMask, 0
	mov	word ptr ink, -1
	; Screen lines go in turn to four banks of 8 KB. After the fourth, go back to the first
	; bank and down one row of 90 bytes.
HercFindAddress:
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
	mov	ax, imageStride
	sub	ax, rowBytes
	mov	sourceSkip, ax
	mov	ax, y
	and	al, 3
	mov	byte ptr banksLeft, 4
	sub	banksLeft, al
	mov	cx, shiftAndMask
	cld
	cmp	word ptr operation, 0
	jne	HercShifted
	cmp	word ptr shiftAndMask, 0FF00h
	jne	HercShifted
	cmp	word ptr startKeep, 0FF00h
	jne	HercShifted
	mov	cx, rowBytes
HercFastRow:
	push	di
	push	cx
HercFastByte:
	test	word ptr face, FACE_CLEAR
	je	HercFastSolid
	mov	al, [si]
	mov	ah, al
	not	ah
	and	es:[di], ah
	xor	al, invertMask
	and	al, [si]
	or	es:[di], al
	jmp	short HercFastNext
HercFastSolid:
	mov	al, [si]
	xor	al, invertMask
	mov	es:[di], al
HercFastNext:
	inc	si
	inc	di
	loop	HercFastByte
	pop	cx
	pop	di
	add	si, sourceSkip
	add	di, 2000h
	dec	byte ptr banksLeft
	jne	HercFastRowDone
	sub	di, 7FA6h
	mov	byte ptr banksLeft, 4
HercFastRowDone:
	dec	word ptr rowsLeft
	jne	HercFastRow
	jmp	HercCheckStyle
HercShifted:
	mov	ax, operation
	cmp	ax, 0
	je	HercReplace
	cmp	ax, 3
	jne	HercTryAnd
	jmp	HercXor
HercTryAnd:
	cmp	ax, 1
	jne	HercUseOr
	jmp	HercAnd
HercUseOr:
	jmp	HercOr
HercReplace:
	mov	dx, 0FF00h
	ror	dx, cl
	mov	bx, rowBytes
HercReplaceRow:
	push	bx
	push	di
	dec	bx
	jne	HercReplaceFirst
	jmp	HercReplaceLast
HercReplaceFirst:
	test	word ptr face, FACE_CLEAR
	je	HercReplaceFirstSolid
	mov	al, [si]
	xor	ah, ah
	ror	ax, cl
	not	ax
	or	ax, startKeep
	cmp	word ptr x, 0
	jge	HercReplaceFirstClear
	xchg	ah, al
	mov	ah, 0FFh
HercReplaceFirstClear:
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	and	al, [si]
	xor	ah, ah
	ror	ax, cl
	and	ax, startMask
	cmp	word ptr x, 0
	jge	HercReplaceFirstInk
	or	es:[di], ah
	jmp	short HercReplaceNextSource
HercReplaceFirstInk:
	or	es:[di], ax
	jmp	short HercReplaceNextTarget
HercReplaceFirstSolid:
	mov	ax, startKeep
	cmp	word ptr x, 0
	jge	HercReplaceFirstErase
	xchg	ah, al
	mov	ah, 0FFh
HercReplaceFirstErase:
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	and	ax, startMask
	cmp	word ptr x, 0
	jge	HercReplaceFirstPut
	or	es:[di], ah
	jmp	short HercReplaceNextSource
HercReplaceFirstPut:
	or	es:[di], ax
	jmp	short HercReplaceNextTarget
HercReplaceByte:
	test	word ptr face, FACE_CLEAR
	je	HercReplaceSolid
	mov	al, [si]
	xor	ah, ah
	ror	ax, cl
	not	ax
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	and	al, [si]
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	jmp	short HercReplaceNextTarget
HercReplaceSolid:
	and	es:[di], dx
	mov	al, [si]
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
HercReplaceNextTarget:
	inc	di
HercReplaceNextSource:
	inc	si
	dec	bx
	jne	HercReplaceByte
HercReplaceLast:
	test	word ptr face, FACE_CLEAR
	je	HercReplaceLastSolid
	mov	al, [si]
	xor	ah, ah
	ror	ax, cl
	not	ax
	or	ax, endKeep
	cmp	word ptr x, 0
	jge	HercReplaceLastClear
	cmp	word ptr rowBytes, 1
	jne	HercReplaceLastClear
	xchg	ah, al
	mov	ah, 0FFh
HercReplaceLastClear:
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	and	al, [si]
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	HercReplaceLastInk
	cmp	word ptr rowBytes, 1
	jne	HercReplaceLastInk
	xchg	ah, al
	xor	ah, ah
HercReplaceLastInk:
	or	es:[di], ax
	jmp	short HercReplaceRowEnd
HercReplaceLastSolid:
	mov	ax, endKeep
	cmp	word ptr x, 0
	jge	HercReplaceLastErase
	cmp	word ptr rowBytes, 1
	jne	HercReplaceLastErase
	xchg	ah, al
	mov	ah, 0FFh
HercReplaceLastErase:
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	HercReplaceLastPut
	cmp	word ptr rowBytes, 1
	jne	HercReplaceLastPut
	or	es:[di], ah
	jmp	short HercReplaceRowEnd
HercReplaceLastPut:
	or	es:[di], ax
HercReplaceRowEnd:
	inc	si
	add	si, sourceSkip
	pop	di
	add	di, 2000h
	dec	byte ptr banksLeft
	jne	HercReplaceRowDone
	sub	di, 7FA6h
	mov	byte ptr banksLeft, 4
HercReplaceRowDone:
	pop	bx
	dec	word ptr rowsLeft
	je	HercReplaceDone
	jmp	HercReplaceRow
HercReplaceDone:
	jmp	HercCheckStyle
HercXor:
	mov	bx, rowBytes
HercXorRow:
	push	bx
	push	di
	dec	bx
	je	HercXorLast
	lodsb
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	and	ax, startMask
	cmp	word ptr x, 0
	jge	HercXorFirst
	xor	es:[di], ah
	jmp	short HercXorNextSource
HercXorFirst:
	xor	es:[di], ax
	jmp	short HercXorNextTarget
HercXorByte:
	lodsb
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
HercXorNextTarget:
	inc	di
HercXorNextSource:
	dec	bx
	jne	HercXorByte
HercXorLast:
	lodsb
	and	al, ch
	xor	al, invertMask
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	HercXorLastPut
	cmp	word ptr rowBytes, 1
	jne	HercXorLastPut
	xor	es:[di], ah
	jmp	short HercXorRowEnd
HercXorLastPut:
	xor	es:[di], ax
HercXorRowEnd:
	add	si, sourceSkip
	pop	di
	add	di, 2000h
	dec	byte ptr banksLeft
	jne	HercXorRowDone
	sub	di, 7FA6h
	mov	byte ptr banksLeft, 4
HercXorRowDone:
	pop	bx
	dec	word ptr rowsLeft
	je	HercXorDone
	jmp	short HercXorRow
HercXorDone:
	jmp	HercCheckStyle
HercAnd:
	mov	bx, rowBytes
HercAndRow:
	push	bx
	push	di
	dec	bx
	je	HercAndLast
	lodsb
	xor	al, invertMask
	mov	ah, 0FFh
	ror	ax, cl
	or	ax, startKeep
	cmp	word ptr x, 0
	jge	HercAndFirst
	and	es:[di], ah
	jmp	short HercAndNextSource
HercAndFirst:
	and	es:[di], ax
	jmp	short HercAndNextTarget
HercAndByte:
	lodsb
	xor	al, invertMask
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
HercAndNextTarget:
	inc	di
HercAndNextSource:
	dec	bx
	jne	HercAndByte
HercAndLast:
	lodsb
	xor	al, invertMask
	mov	ah, 0FFh
	and	al, ch
	ror	ax, cl
	or	ax, endKeep
	cmp	word ptr x, 0
	jge	HercAndLastPut
	cmp	word ptr rowBytes, 1
	jne	HercAndLastPut
	and	es:[di], ah
	jmp	short HercAndRowEnd
HercAndLastPut:
	and	es:[di], ax
HercAndRowEnd:
	add	si, sourceSkip
	pop	di
	add	di, 2000h
	dec	byte ptr banksLeft
	jne	HercAndRowDone
	sub	di, 7FA6h
	mov	byte ptr banksLeft, 4
HercAndRowDone:
	pop	bx
	dec	word ptr rowsLeft
	je	HercAndDone
	jmp	short HercAndRow
HercAndDone:
	jmp	short HercCheckStyle
HercOr:
	mov	bx, rowBytes
HercOrRow:
	push	bx
	push	di
	dec	bx
	je	HercOrLast
	lodsb
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	and	ax, startMask
	cmp	word ptr x, 0
	jge	HercOrFirst
	or	es:[di], ah
	jmp	short HercOrNextSource
HercOrFirst:
	or	es:[di], ax
	jmp	short HercOrNextTarget
HercOrByte:
	lodsb
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
HercOrNextTarget:
	inc	di
HercOrNextSource:
	dec	bx
	jne	HercOrByte
HercOrLast:
	lodsb
	xor	al, invertMask
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	HercOrLastPut
	cmp	word ptr rowBytes, 1
	jne	HercOrLastPut
	or	es:[di], ah
	jmp	short HercOrRowEnd
HercOrLastPut:
	or	es:[di], ax
HercOrRowEnd:
	add	si, sourceSkip
	pop	di
	add	di, 2000h
	dec	byte ptr banksLeft
	jne	HercOrRowDone
	sub	di, 7FA6h
	mov	byte ptr banksLeft, 4
HercOrRowDone:
	pop	bx
	dec	word ptr rowsLeft
	je	HercCheckStyle
	jmp	short HercOrRow
HercCheckStyle:
	test	word ptr face, FACE_BOLD or FACE_UNDERLINE
	jne	HercStyle
	jmp	short HercDone
HercStyle:
	lds	si, dword ptr font
	test	word ptr face, FACE_UNDERLINE
	je	HercCheckBold
	call	HercUnderline
HercCheckBold:
	test	word ptr face, FACE_BOLD
	je	HercDone
	call	txPutBold
HercDone:
	mov	word ptr result, 0
	retf
txHercPut endp

; Underline the character. Only for text that runs to the right and replaces the screen. The
; name is ours.
HercUnderline proc far
	cmp	word ptr direction, 0
	je	HercLineCheckOperation
	jmp	HercLineExit
HercLineCheckOperation:
	cmp	word ptr operation, 0
	je	HercLineCheckClip
	jmp	HercLineExit
HercLineCheckClip:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	cmp	word ptr es:[di+statClip], 1
	jne	HercLineDraw
	mov	ax, nextY
	add	ax, underlineRow
	cmp	ax, es:[di+statTop]
	jb	HercLineOutside
	cmp	ax, es:[di+statBottom]
	jbe	HercLineDraw
HercLineOutside:
	jmp	HercLineExit
HercLineDraw:
	les	di, dword ptr displayRecord
	mov	ax, es:[di+dispPageSize]
	mov	bx, pageNumber
	mul	bx
	push	ax
	mov	bx, x
	cmp	bx, 0
	jge	HercLineAddress
	add	bx, 8
HercLineAddress:
	mov	ax, nextY
	add	ax, underlineRow
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	mov	cx, shiftAndMask
	cld
	cmp	word ptr shiftAndMask, 0FF00h
	jne	HercLineShifted
	cmp	word ptr startKeep, 0FF00h
	jne	HercLineShifted
	mov	cx, rowBytes
HercLineFastByte:
	mov	al, 0FFh
	mov	ah, al
	not	ah
	and	es:[di], ah
	xor	al, invertMask
	or	es:[di], al
	inc	di
	loop	HercLineFastByte
	jmp	HercLineExit
HercLineShifted:
	mov	bx, rowBytes
	mov	cx, shiftAndMask
	mov	dx, 0FF00h
	ror	dx, cl
	dec	bx
	jne	HercLineFirst
	jmp	short HercLineLast
HercLineFirst:
	mov	ax, startKeep
	cmp	word ptr x, 0
	jge	HercLineFirstErase
	xchg	ah, al
	mov	ah, 0FFh
HercLineFirstErase:
	and	es:[di], ax
	mov	al, 0FFh
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	and	ax, startMask
	cmp	word ptr x, 0
	jge	HercLineFirstPut
	or	es:[di], ah
	jmp	short HercLineCount
HercLineFirstPut:
	or	es:[di], ax
	jmp	short HercLineNextTarget
HercLineByte:
	and	es:[di], dx
	mov	al, 0FFh
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
HercLineNextTarget:
	inc	di
HercLineCount:
	dec	bx
	jne	HercLineByte
HercLineLast:
	mov	ax, endKeep
	cmp	word ptr x, 0
	jge	HercLineLastErase
	cmp	word ptr rowBytes, 1
	jne	HercLineLastErase
	xchg	ah, al
	mov	ah, 0FFh
HercLineLastErase:
	and	es:[di], ax
	mov	al, 0FFh
	xor	al, invertMask
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	HercLineLastPut
	cmp	word ptr rowBytes, 1
	jne	HercLineLastPut
	or	es:[di], ah
	jmp	short HercLineExit
HercLineLastPut:
	or	es:[di], ax
HercLineExit:
	retf
HercUnderline endp
	end
