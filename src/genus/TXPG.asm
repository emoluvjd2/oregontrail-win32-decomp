; Draw characters on CGA screens with 4 or 2 colors.
;
; Like the drawing routines in gxPI, these are reached with BP still pointing at the
; variables of txCputstring in txPS.

	.model large, pascal
	include genus.inc
	extrn txPutBold:far
	.data
	extrn txCgaPix:word
	extrn txStatus:word

	.code
	public txCga4Put
	public txCga6Put

; Draw the character at DS:SI in four colors. The font has one bit for each pixel and the
; screen has two, so every byte of the font becomes a word.
x	equ	<[bp+8]>
y	equ	<[bp+6]>
result	equ	<[bp-2]>
rowStep	equ	<[bp-4]>
shiftAndMask	equ	<[bp-0Ah]>
rowsLeft	equ	<[bp-0Ch]>
rowBytes	equ	<[bp-0Eh]>
sourceSkip	equ	<[bp-1Ch]>
operation	equ	<[bp-28h]>
ink	equ	<[bp-2Ah]>
paper	equ	<[bp-2Ch]>
face	equ	<[bp-2Eh]>
displayRecord	equ	<[bp-58h]>
font	equ	<[bp-60h]>
fontInkCopy	equ	<[bp-86h]>
fontPaperCopy	equ	<[bp-88h]>
startMask	equ	<[bp-9Ch]>
endKeep	equ	<[bp-9Eh]>
endMask	equ	<[bp-0A0h]>

txCga4Put proc far
	mov	cx, x
	shl	cx, 1
	and	cl, 7
	mov	shiftAndMask, cl
	mov	ax, startMask
	mov	bx, ax
	xchg	ah, al
	xor	dx, dx
	mov	cx, 8
Cga4SpreadStart:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	loop	Cga4SpreadStart
	not	dx
	mov	startMask, dx
	mov	al, shiftAndMask[1]
	xor	dx, dx
	mov	cx, 8
Cga4SpreadEnd:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	loop	Cga4SpreadEnd
	mov	endMask, dx
	not	dx
	mov	endKeep, dx
	cmp	word ptr rowBytes, 1
	jne	Cga4FindColors
	mov	ax, startMask
	and	endMask, ax
	not	ax
	or	endKeep, ax
	and	shiftAndMask[1], bl
Cga4FindColors:
	push	ds
	LoadData
	mov	bx, offset txCgaPix
	mov	al, fontInkCopy
	xlat
	mov	ah, al
	mov	ink, ax
	mov	al, fontPaperCopy
	xlat
	mov	ah, al
	mov	paper, ax
	pop	ds
	mov	bx, 2000h
	mov	ax, y
	test	ax, 1
	je	Cga4FindAddress
	mov	bx, 0E050h
	; Even rows are in the first 8 KB of screen memory and odd rows in the second.
Cga4FindAddress:
	mov	rowStep, bx
	les	di, dword ptr displayRecord
	mov	bx, x
	mov	ax, y
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	cx, shiftAndMask
	cld
	mov	ax, operation
	cmp	ax, 0
	je	Cga4Replace
	cmp	ax, 3
	jne	Cga4TryAnd
	jmp	Cga4Xor
Cga4TryAnd:
	cmp	ax, 1
	jne	Cga4GoToOr
	jmp	Cga4And
Cga4GoToOr:
	jmp	Cga4Or
Cga4Replace:
	cmp	cx, 0FF00h
	jne	Cga4ShiftedReplace
	cmp	word ptr startMask, -1
	jne	Cga4ShiftedReplace
	mov	cx, rowBytes
Cga4FastRow:
	push	di
	push	cx
Cga4FastByte:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4FastSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4FastSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4FastSolid
	mov	ax, dx
	not	dx
	xchg	dh, dl
	and	es:[di], dx
	and	ax, ink
	xchg	ah, al
	or	es:[di], ax
	jmp	short Cga4FastNext
Cga4FastSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	ax, dx
	xchg	ah, al
	mov	es:[di], ax
Cga4FastNext:
	inc	si
	inc	di
	inc	di
	loop	Cga4FastByte
	pop	cx
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	add	si, sourceSkip
	dec	word ptr rowsLeft
	jne	Cga4FastRow
	jmp	Cga4Finish
Cga4ShiftedReplace:
	mov	bx, rowBytes
Cga4ReplaceRow:
	push	bx
	push	di
	dec	bx
	jne	Cga4ReplaceFirst
	jmp	Cga4ReplaceLast
Cga4ReplaceFirst:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4ReplaceFirstSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4ReplaceFirstSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4ReplaceFirstSolid
	mov	al, dh
	and	al, startMask[1]
	xor	ah, ah
	ror	ax, cl
	not	ax
	and	es:[di], ax
	mov	al, dl
	and	al, startMask
	xor	ah, ah
	ror	ax, cl
	not	ax
	and	es:[di+1], ax
	and	dx, ink
	and	dx, startMask
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	Cga4ReplaceNext
Cga4ReplaceFirstSolid:
	xor	ah, ah
	mov	al, startMask[1]
	not	ax
	ror	ax, cl
	and	es:[di], ax
	xor	ah, ah
	mov	al, startMask
	not	ax
	ror	ax, cl
	and	es:[di+1], ax
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	and	dx, startMask
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	short Cga4ReplaceNext
Cga4ReplaceByte:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4ReplaceSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4ReplaceSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4ReplaceSolid
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	not	ax
	and	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	not	ax
	and	es:[di+1], ax
	and	dx, ink
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	short Cga4ReplaceNext
Cga4ReplaceSolid:
	mov	ax, 0FF00h
	ror	ax, cl
	and	es:[di], ax
	and	es:[di+1], ax
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
Cga4ReplaceNext:
	inc	si
	inc	di
	inc	di
	dec	bx
	jne	Cga4ReplaceByte
Cga4ReplaceLast:
	mov	al, [si]
	and	al, ch
	xor	dx, dx
	mov	ah, 8
Cga4ReplaceLastSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4ReplaceLastSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4ReplaceLastSolid
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	not	ax
	and	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	not	ax
	and	es:[di+1], ax
	and	dx, ink
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	short Cga4ReplaceRowEnd
Cga4ReplaceLastSolid:
	mov	ah, 0FFh
	mov	al, endKeep[1]
	ror	ax, cl
	and	es:[di], ax
	mov	ah, 0FFh
	mov	al, endKeep
	ror	ax, cl
	and	es:[di+1], ax
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	and	dx, endMask
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
Cga4ReplaceRowEnd:
	inc	si
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	pop	bx
	dec	word ptr rowsLeft
	je	Cga4ReplaceDone
	jmp	Cga4ReplaceRow
Cga4ReplaceDone:
	jmp	Cga4Finish
Cga4Xor:
	mov	bx, rowBytes
Cga4XorRow:
	push	bx
	push	di
	dec	bx
	jne	Cga4XorFirst
	jmp	Cga4XorLast
Cga4XorFirst:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4XorFirstSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4XorFirstSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4XorFirstSolid
	and	dx, ink
	mov	al, dh
	and	al, startMask[1]
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	mov	al, dl
	and	al, startMask
	xor	ah, ah
	ror	ax, cl
	xor	es:[di+1], ax
	jmp	short Cga4XorNext
Cga4XorFirstSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	and	dx, startMask
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	xor	es:[di+1], ax
	jmp	short Cga4XorNext
Cga4XorByte:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4XorSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4XorSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4XorSolid
	and	dx, ink
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	xor	es:[di+1], ax
	jmp	short Cga4XorNext
Cga4XorSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	xor	es:[di+1], ax
Cga4XorNext:
	inc	si
	inc	di
	inc	di
	dec	bx
	jne	Cga4XorByte
Cga4XorLast:
	mov	al, [si]
	and	al, ch
	xor	dx, dx
	mov	ah, 8
Cga4XorLastSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4XorLastSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4XorLastSolid
	and	dx, ink
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	xor	es:[di+1], ax
	jmp	short Cga4XorRowEnd
Cga4XorLastSolid:
	mov	ax, dx
	and	ax, ink
	and	ax, endMask
	not	dx
	and	dx, paper
	and	dx, endMask
	or	dx, ax
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	xor	es:[di+1], ax
Cga4XorRowEnd:
	inc	si
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	pop	bx
	dec	word ptr rowsLeft
	je	Cga4XorDone
	jmp	Cga4XorRow
Cga4XorDone:
	jmp	Cga4Finish
Cga4And:
	mov	bx, rowBytes
	not	word ptr startMask
Cga4AndRow:
	push	bx
	push	di
	dec	bx
	jne	Cga4AndFirst
	jmp	Cga4AndLast
Cga4AndFirst:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4AndFirstSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4AndFirstSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4AndFirstSolid
	and	dx, ink
	or	dx, startMask
	mov	al, dh
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	mov	al, dl
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di+1], ax
	jmp	short Cga4AndNext
Cga4AndFirstSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	or	dx, startMask
	mov	al, dh
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	mov	al, dl
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di+1], ax
	jmp	short Cga4AndNext
Cga4AndByte:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4AndSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4AndSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4AndSolid
	and	dx, ink
	mov	al, dh
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	mov	al, dl
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di+1], ax
	jmp	short Cga4AndNext
Cga4AndSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	mov	al, dh
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	mov	al, dl
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di+1], ax
Cga4AndNext:
	inc	si
	inc	di
	inc	di
	dec	bx
	jne	Cga4AndByte
Cga4AndLast:
	mov	al, [si]
	and	al, ch
	xor	dx, dx
	mov	ah, 8
Cga4AndLastSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4AndLastSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4AndLastSolid
	and	dx, ink
	or	dx, endKeep
	mov	al, dh
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	mov	al, dl
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di+1], ax
	jmp	short Cga4AndRowEnd
Cga4AndLastSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	or	dx, endKeep
	mov	al, dh
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
	mov	al, dl
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di+1], ax
Cga4AndRowEnd:
	inc	si
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	pop	bx
	dec	word ptr rowsLeft
	je	Cga4AndDone
	jmp	Cga4AndRow
Cga4AndDone:
	jmp	Cga4Finish
Cga4Or:
	mov	bx, rowBytes
Cga4OrRow:
	push	bx
	push	di
	dec	bx
	jne	Cga4OrFirst
	jmp	Cga4OrLast
Cga4OrFirst:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4OrFirstSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4OrFirstSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4OrFirstSolid
	and	dx, ink
	and	dx, startMask
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	short Cga4OrNext
Cga4OrFirstSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	and	dx, startMask
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	short Cga4OrNext
Cga4OrByte:
	mov	al, [si]
	xor	dx, dx
	mov	ah, 8
Cga4OrSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4OrSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4OrSolid
	and	dx, ink
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	short Cga4OrNext
Cga4OrSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
Cga4OrNext:
	inc	si
	inc	di
	inc	di
	dec	bx
	jne	Cga4OrByte
Cga4OrLast:
	mov	al, [si]
	and	al, ch
	xor	dx, dx
	mov	ah, 8
Cga4OrLastSpread:
	shr	al, 1
	rcr	dx, 1
	sar	dx, 1
	dec	ah
	jne	Cga4OrLastSpread
	test	word ptr face, FACE_CLEAR
	je	Cga4OrLastSolid
	and	dx, ink
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	short Cga4OrRowEnd
Cga4OrLastSolid:
	mov	ax, dx
	and	ax, ink
	not	dx
	and	dx, paper
	or	dx, ax
	and	dx, endMask
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
Cga4OrRowEnd:
	inc	si
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	pop	bx
	dec	word ptr rowsLeft
	je	Cga4Finish
	jmp	Cga4OrRow
Cga4Finish:
	test	word ptr face, FACE_BOLD or FACE_UNDERLINE
	jne	Cga4Style
	jmp	short Cga4Exit
Cga4Style:
	lds	si, dword ptr font
	test	word ptr face, FACE_UNDERLINE
	je	Cga4CheckBold
	call	Cga4Underline
Cga4CheckBold:
	test	word ptr face, FACE_BOLD
	je	Cga4Exit
	call	txPutBold
Cga4Exit:
	mov	word ptr result, 0
	retf
txCga4Put endp

; Underline the character. Only for text that runs to the right and replaces the screen.
underlineRow	equ	<[bp-30h]>
direction	equ	<[bp-48h]>
nextY	equ	<[bp-8Ch]>

Cga4Underline proc far
	cmp	word ptr direction, 0
	je	Cga4LineCheckOperation
	jmp	Cga4LineExit
Cga4LineCheckOperation:
	cmp	word ptr operation, 0
	je	Cga4LineCheckClip
	jmp	Cga4LineExit
Cga4LineCheckClip:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	cmp	word ptr es:[di+statClip], 1
	jne	Cga4LineDraw
	mov	ax, nextY
	add	ax, underlineRow
	cmp	ax, es:[di+statTop]
	jb	Cga4LineOutside
	cmp	ax, es:[di+statBottom]
	jbe	Cga4LineDraw
Cga4LineOutside:
	jmp	Cga4LineExit
Cga4LineDraw:
	les	di, dword ptr displayRecord
	mov	bx, x
	mov	ax, nextY
	add	ax, underlineRow
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	cx, shiftAndMask
	cld
	cmp	cx, 0FF00h
	jne	Cga4LineShifted
	cmp	word ptr startMask, -1
	jne	Cga4LineShifted
	mov	cx, rowBytes
	mov	ax, -1
	and	ax, ink
Cga4LineFastByte:
	mov	es:[di], ax
	inc	di
	inc	di
	loop	Cga4LineFastByte
	jmp	Cga4LineExit
Cga4LineShifted:
	mov	bx, rowBytes
	dec	bx
	je	Cga4LineLast
	mov	dx, -1
	and	dx, ink
	and	dx, startMask
	xor	ah, ah
	mov	al, startMask[1]
	not	ax
	ror	ax, cl
	and	es:[di], ax
	xor	ah, ah
	mov	al, startMask
	not	ax
	ror	ax, cl
	and	es:[di+1], ax
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
	jmp	short Cga4LineNext
Cga4LineByte:
	mov	dx, -1
	and	dx, ink
	mov	ax, 0FF00h
	ror	ax, cl
	and	es:[di], ax
	and	es:[di+1], ax
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
Cga4LineNext:
	inc	di
	inc	di
	dec	bx
	jne	Cga4LineByte
Cga4LineLast:
	mov	dx, -1
	and	dx, ink
	and	dx, endMask
	mov	ah, 0FFh
	mov	al, endKeep[1]
	ror	ax, cl
	and	es:[di], ax
	mov	ah, 0FFh
	mov	al, endKeep
	ror	ax, cl
	and	es:[di+1], ax
	mov	al, dh
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
	mov	al, dl
	xor	ah, ah
	ror	ax, cl
	or	es:[di+1], ax
Cga4LineExit:
	retf
Cga4Underline endp

; Draw the character at DS:SI in two colors. The font and the screen both have one bit
; for each pixel.
invertMask	equ	<[bp-8]>
imageStride	equ	<[bp-12h]>
pageNumber	equ	<[bp-5Ah]>
firstKeep	equ	<[bp-9Ch]>
firstMask	equ	<[bp-0A0h]>

txCga6Put proc far
	mov	cx, x
	cmp	cx, 0
	jge	Cga6FindMasks
	add	cx, 8
Cga6FindMasks:
	push	cx
	and	cl, 7
	mov	shiftAndMask, cl
	mov	ax, firstKeep
	mov	bx, ax
	xchg	ah, al
	ror	ax, cl
	xchg	ah, al
	mov	firstMask, ax
	mov	al, firstKeep
	xor	ah, ah
	ror	ax, cl
	not	ax
	mov	firstKeep, ax
	mov	al, shiftAndMask[1]
	xor	ah, ah
	ror	ax, cl
	not	ax
	mov	endKeep, ax
	pop	cx
	cmp	word ptr rowBytes, 1
	jne	Cga6FindColors
	mov	ax, firstKeep
	or	endKeep, ax
	and	shiftAndMask[1], bl
Cga6FindColors:
	mov	word ptr invertMask, -1
	cmp	word ptr ink, 0
	je	Cga6FindAddress
	mov	word ptr invertMask, 0
	mov	word ptr ink, -1
Cga6FindAddress:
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
	mov	bx, 2000h
	mov	ax, y
	test	ax, 1
	je	Cga6ChooseRoutine
	mov	bx, 0E050h
Cga6ChooseRoutine:
	mov	rowStep, bx
	mov	cx, shiftAndMask
	cld
	cmp	word ptr operation, 0
	jne	Cga6Shifted
	cmp	word ptr shiftAndMask, 0FF00h
	jne	Cga6Shifted
	cmp	word ptr firstKeep, 0FF00h
	jne	Cga6Shifted
	mov	cx, rowBytes
Cga6FastRow:
	push	di
	push	cx
Cga6FastByte:
	test	word ptr face, FACE_CLEAR
	je	Cga6FastSolid
	mov	al, [si]
	mov	ah, al
	not	ah
	and	es:[di], ah
	xor	al, invertMask
	and	al, [si]
	or	es:[di], al
	jmp	short Cga6FastNext
Cga6FastSolid:
	mov	al, [si]
	xor	al, invertMask
	mov	es:[di], al
Cga6FastNext:
	inc	si
	inc	di
	loop	Cga6FastByte
	pop	cx
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	add	si, sourceSkip
	dec	word ptr rowsLeft
	jne	Cga6FastRow
	jmp	Cga6Finish
Cga6Shifted:
	mov	ax, operation
	cmp	ax, 0
	je	Cga6Replace
	cmp	ax, 3
	jne	Cga6TryAnd
	jmp	Cga6Xor
Cga6TryAnd:
	cmp	ax, 1
	jne	Cga6GoToOr
	jmp	Cga6And
Cga6GoToOr:
	jmp	Cga6Or
Cga6Replace:
	mov	dx, 0FF00h
	ror	dx, cl
	mov	bx, rowBytes
Cga6ReplaceRow:
	push	bx
	push	di
	dec	bx
	jne	Cga6ReplaceFirst
	jmp	Cga6ReplaceLast
Cga6ReplaceFirst:
	test	word ptr face, FACE_CLEAR
	je	Cga6FirstSolid
	mov	al, [si]
	xor	ah, ah
	ror	ax, cl
	not	ax
	or	ax, firstKeep
	cmp	word ptr x, 0
	jge	Cga6FirstClear
	xchg	ah, al
	mov	ah, 0FFh
Cga6FirstClear:
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	and	al, [si]
	xor	ah, ah
	ror	ax, cl
	and	ax, firstMask
	cmp	word ptr x, 0
	jge	Cga6FirstStore
	or	es:[di], ah
	jmp	short Cga6ReplaceCount
Cga6FirstStore:
	or	es:[di], ax
	jmp	short Cga6ReplaceNext
Cga6FirstSolid:
	mov	ax, firstKeep
	cmp	word ptr x, 0
	jge	Cga6FirstSolidClear
	xchg	ah, al
	mov	ah, 0FFh
Cga6FirstSolidClear:
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	and	ax, firstMask
	cmp	word ptr x, 0
	jge	Cga6FirstSolidStore
	or	es:[di], ah
	jmp	short Cga6ReplaceCount
Cga6FirstSolidStore:
	or	es:[di], ax
	jmp	short Cga6ReplaceNext
Cga6ReplaceByte:
	test	word ptr face, FACE_CLEAR
	je	Cga6ReplaceSolid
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
	jmp	short Cga6ReplaceNext
Cga6ReplaceSolid:
	and	es:[di], dx
	mov	al, [si]
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
Cga6ReplaceNext:
	inc	di
Cga6ReplaceCount:
	inc	si
	dec	bx
	jne	Cga6ReplaceByte
Cga6ReplaceLast:
	test	word ptr face, FACE_CLEAR
	je	Cga6LastSolid
	mov	al, [si]
	xor	ah, ah
	ror	ax, cl
	not	ax
	or	ax, endKeep
	cmp	word ptr x, 0
	jge	Cga6LastClear
	cmp	word ptr rowBytes, 1
	jne	Cga6LastClear
	xchg	ah, al
	mov	ah, 0FFh
Cga6LastClear:
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	and	al, [si]
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	Cga6LastStore
	cmp	word ptr rowBytes, 1
	jne	Cga6LastStore
	xchg	ah, al
	xor	ah, ah
Cga6LastStore:
	or	es:[di], ax
	jmp	short Cga6ReplaceRowEnd
Cga6LastSolid:
	mov	ax, endKeep
	cmp	word ptr x, 0
	jge	Cga6LastSolidClear
	cmp	word ptr rowBytes, 1
	jne	Cga6LastSolidClear
	xchg	ah, al
	mov	ah, 0FFh
Cga6LastSolidClear:
	and	es:[di], ax
	mov	al, [si]
	xor	al, invertMask
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	Cga6LastSolidStore
	cmp	word ptr rowBytes, 1
	jne	Cga6LastSolidStore
	or	es:[di], ah
	jmp	short Cga6ReplaceRowEnd
Cga6LastSolidStore:
	or	es:[di], ax
Cga6ReplaceRowEnd:
	inc	si
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	pop	bx
	dec	word ptr rowsLeft
	je	Cga6ReplaceDone
	jmp	Cga6ReplaceRow
Cga6ReplaceDone:
	jmp	Cga6Finish
Cga6Xor:
	mov	bx, rowBytes
Cga6XorRow:
	push	bx
	push	di
	dec	bx
	je	Cga6XorLast
	lodsb
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	and	ax, firstMask
	cmp	word ptr x, 0
	jge	Cga6XorFirst
	xor	es:[di], ah
	jmp	short Cga6XorCount
Cga6XorFirst:
	xor	es:[di], ax
	jmp	short Cga6XorNext
Cga6XorByte:
	lodsb
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	xor	es:[di], ax
Cga6XorNext:
	inc	di
Cga6XorCount:
	dec	bx
	jne	Cga6XorByte
Cga6XorLast:
	lodsb
	and	al, ch
	xor	al, invertMask
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	Cga6XorLastStore
	cmp	word ptr rowBytes, 1
	jne	Cga6XorLastStore
	xor	es:[di], ah
	jmp	short Cga6XorRowEnd
Cga6XorLastStore:
	xor	es:[di], ax
Cga6XorRowEnd:
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	pop	bx
	dec	word ptr rowsLeft
	je	Cga6XorDone
	jmp	short Cga6XorRow
Cga6XorDone:
	jmp	Cga6Finish
Cga6And:
	mov	bx, rowBytes
Cga6AndRow:
	push	bx
	push	di
	dec	bx
	je	Cga6AndLast
	lodsb
	xor	al, invertMask
	mov	ah, 0FFh
	ror	ax, cl
	or	ax, firstKeep
	cmp	word ptr x, 0
	jge	Cga6AndFirst
	and	es:[di], ah
	jmp	short Cga6AndCount
Cga6AndFirst:
	and	es:[di], ax
	jmp	short Cga6AndNext
Cga6AndByte:
	lodsb
	xor	al, invertMask
	mov	ah, 0FFh
	ror	ax, cl
	and	es:[di], ax
Cga6AndNext:
	inc	di
Cga6AndCount:
	dec	bx
	jne	Cga6AndByte
Cga6AndLast:
	lodsb
	xor	al, invertMask
	mov	ah, 0FFh
	and	al, ch
	ror	ax, cl
	or	ax, endKeep
	cmp	word ptr x, 0
	jge	Cga6AndLastStore
	cmp	word ptr rowBytes, 1
	jne	Cga6AndLastStore
	and	es:[di], ah
	jmp	short Cga6AndRowEnd
Cga6AndLastStore:
	and	es:[di], ax
Cga6AndRowEnd:
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	pop	bx
	dec	word ptr rowsLeft
	je	Cga6AndDone
	jmp	short Cga6AndRow
Cga6AndDone:
	jmp	short Cga6Finish
Cga6Or:
	mov	bx, rowBytes
Cga6OrRow:
	push	bx
	push	di
	dec	bx
	je	Cga6OrLast
	lodsb
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	and	ax, firstMask
	cmp	word ptr x, 0
	jge	Cga6OrFirst
	or	es:[di], ah
	jmp	short Cga6OrCount
Cga6OrFirst:
	or	es:[di], ax
	jmp	short Cga6OrNext
Cga6OrByte:
	lodsb
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
Cga6OrNext:
	inc	di
Cga6OrCount:
	dec	bx
	jne	Cga6OrByte
Cga6OrLast:
	lodsb
	xor	al, invertMask
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	Cga6OrLastStore
	cmp	word ptr rowBytes, 1
	jne	Cga6OrLastStore
	or	es:[di], ah
	jmp	short Cga6OrRowEnd
Cga6OrLastStore:
	or	es:[di], ax
Cga6OrRowEnd:
	add	si, sourceSkip
	pop	di
	add	di, rowStep
	xor	word ptr rowStep, 0C050h
	pop	bx
	dec	word ptr rowsLeft
	je	Cga6Finish
	jmp	short Cga6OrRow
Cga6Finish:
	test	word ptr face, FACE_BOLD or FACE_UNDERLINE
	jne	Cga6Style
	jmp	short Cga6Exit
Cga6Style:
	lds	si, dword ptr font
	test	word ptr face, FACE_UNDERLINE
	je	Cga6CheckBold
	call	Cga6Underline
Cga6CheckBold:
	test	word ptr face, FACE_BOLD
	je	Cga6Exit
	call	txPutBold
Cga6Exit:
	mov	word ptr result, 0
	retf
txCga6Put endp

; Underline the character. Only for text that runs to the right and replaces the screen.

Cga6Underline proc far
	cmp	word ptr direction, 0
	je	Cga6LineCheckOperation
	jmp	Cga6LineExit
Cga6LineCheckOperation:
	cmp	word ptr operation, 0
	je	Cga6LineCheckClip
	jmp	Cga6LineExit
Cga6LineCheckClip:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	cmp	word ptr es:[di+statClip], 1
	jne	Cga6LineDraw
	mov	ax, nextY
	add	ax, underlineRow
	cmp	ax, es:[di+statTop]
	jb	Cga6LineOutside
	cmp	ax, es:[di+statBottom]
	jbe	Cga6LineDraw
Cga6LineOutside:
	jmp	Cga6LineExit
Cga6LineDraw:
	les	di, dword ptr displayRecord
	mov	ax, es:[di+dispPageSize]
	mov	bx, pageNumber
	mul	bx
	push	ax
	mov	bx, x
	cmp	bx, 0
	jge	Cga6LineAddress
	add	bx, 8
Cga6LineAddress:
	mov	ax, nextY
	add	ax, underlineRow
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	mov	cx, shiftAndMask
	cld
	cmp	word ptr shiftAndMask, 0FF00h
	jne	Cga6LineShifted
	cmp	word ptr firstKeep, 0FF00h
	jne	Cga6LineShifted
	mov	cx, rowBytes
Cga6LineFastByte:
	mov	al, 0FFh
	mov	ah, al
	not	ah
	and	es:[di], ah
	xor	al, invertMask
	or	es:[di], al
	inc	di
	loop	Cga6LineFastByte
	jmp	Cga6LineExit
Cga6LineShifted:
	mov	bx, rowBytes
	mov	cx, shiftAndMask
	mov	dx, 0FF00h
	ror	dx, cl
	dec	bx
	jne	Cga6LineFirst
	jmp	short Cga6LineLast
Cga6LineFirst:
	mov	ax, firstKeep
	cmp	word ptr x, 0
	jge	Cga6LineFirstClear
	xchg	ah, al
	mov	ah, 0FFh
Cga6LineFirstClear:
	and	es:[di], ax
	mov	al, 0FFh
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	and	ax, firstMask
	cmp	word ptr x, 0
	jge	Cga6LineFirstStore
	or	es:[di], ah
	jmp	short Cga6LineCount
Cga6LineFirstStore:
	or	es:[di], ax
	jmp	short Cga6LineNext
Cga6LineByte:
	and	es:[di], dx
	mov	al, 0FFh
	xor	al, invertMask
	xor	ah, ah
	ror	ax, cl
	or	es:[di], ax
Cga6LineNext:
	inc	di
Cga6LineCount:
	dec	bx
	jne	Cga6LineByte
Cga6LineLast:
	mov	ax, endKeep
	cmp	word ptr x, 0
	jge	Cga6LineLastClear
	cmp	word ptr rowBytes, 1
	jne	Cga6LineLastClear
	xchg	ah, al
	mov	ah, 0FFh
Cga6LineLastClear:
	and	es:[di], ax
	mov	al, 0FFh
	xor	al, invertMask
	xor	ah, ah
	and	al, ch
	ror	ax, cl
	cmp	word ptr x, 0
	jge	Cga6LineLastStore
	cmp	word ptr rowBytes, 1
	jne	Cga6LineLastStore
	or	es:[di], ah
	jmp	short Cga6LineExit
Cga6LineLastStore:
	or	es:[di], ax
Cga6LineExit:
	retf
Cga6Underline endp
	end
