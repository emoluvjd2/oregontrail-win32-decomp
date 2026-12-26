; Fill the space between characters.
;
; A gap is drawn as a character of its own, so it gets the same background, underline and
; operation as the text. It comes from txIntFont, a font with one blank character whose
; code is 1.

	.model large, pascal
	include genus.inc
	extrn gxClearVirtual:far
	extrn gxGetBuffer:far
	extrn gxSetVirtualHeader:far
	extrn gxVirtualSize:far
	extrn txGetFont:far
	extrn txPutChar:far
	extrn txSetFont:far
	.data
	extrn txGridOn:word
	extrn txIntFont:word
	extrn txStatus:word

	.code
	public txInitInter
	public txPutInter

; Make the blank character as wide as the space between letters and as tall as the font.
; It is built in the shared buffer. The first 402h bytes are left alone, then come one
; position, one width and the image. For fixed spacing the width is set later, for each
; character.
; Returns -2 if the image does not fit, although the check leaves out the 407h bytes in
; front of it. Fixed spacing also skips the line that clears "rotated", so the
; later test reads an unset value. The width it picks is replaced anyway.
txInitInter proc far uses ds es si di, font:dword
	local	result:word
	local	bufferSeg:word
	local	bufferOff:word
	local	bufferSize:word
	local	gapWidth:word
	local	gapHeight:word
	local	rotated:word
	LoadData
	push	ss
	lea	ax, bufferOff
	push	ax
	push	ss
	lea	ax, bufferSize
	push	ax
	call	gxGetBuffer
	or	ax, ax
	je	CopySettings
	mov	result, ax
	jmp	InitInterExit
CopySettings:
	lds	si, font
	mov	ax, @data
	mov	es, ax
	mov	di, offset txIntFont
	mov	ax, [si+fontHeight]
	mov	es:[di+fontHeight], ax
	mov	gapHeight, ax
	mov	ax, [si+fontAscent]
	mov	es:[di+fontAscent], ax
	mov	ax, [si+fontDescent]
	mov	es:[di+fontDescent], ax
	mov	ax, [si+fontInk]
	mov	es:[di+fontInk], ax
	mov	ax, [si+fontInk]
	mov	es:[di+fontInk], ax
	mov	ax, [si+fontPaper]
	mov	es:[di+fontPaper], ax
	mov	ax, [si+fontDirection]
	mov	es:[di+fontDirection], ax
	mov	ax, [si+fontFace]
	mov	es:[di+fontFace], ax
	mov	ax, [si+fontOperation]
	mov	es:[di+fontOperation], ax
	mov	ax, [si+fontUnderline]
	mov	es:[di+fontUnderline], ax
	mov	ax, [si+fontLetterSpacing]
	mov	es:[di+fontLetterSpacing], ax
	mov	ax, [si+fontFixedSpacing]
	mov	es:[di+fontFixedSpacing], ax
	mov	es:[di+fontSheetWidth], ax
	mov	gapWidth, ax
	test	word ptr [si+fontFace], FACE_FIXED
	je	UseLetterSpacing
	cmp	ax, 0
	jne	CheckRoom
	mov	result, 0
	jmp	InitInterExit
UseLetterSpacing:
	mov	ax, [si+fontLetterSpacing]
	mov	gapWidth, ax
	cmp	ax, 0
	jne	CheckRotated
	mov	result, 0
	jmp	InitInterExit
CheckRotated:
	mov	rotated, 0
	cmp	word ptr [si+fontDirection], 0
	je	CheckRoom
	cmp	word ptr [si+fontDirection], 2
	je	CheckRoom
	mov	ax, gapWidth
	mov	bx, gapHeight
	mov	gapWidth, bx
	mov	gapHeight, ax
	mov	rotated, 1
CheckRoom:
	mov	ax, 6
	push	ax
	push	gapWidth
	push	gapHeight
	call	gxVirtualSize
	cmp	ax, bufferSize
	jb	PlaceTables
	mov	result, -2
	jmp	short InitInterExit
PlaceTables:
	mov	ax, 402h
	mov	ax, bufferSeg
	mov	es:[di+fontOffsets+2], ax
	mov	es:[di+fontWidths+2], ax
	mov	ax, bufferOff
	add	ax, 402h
	inc	ax
	mov	es:[di+fontOffsets], ax
	inc	ax
	inc	ax
	mov	es:[di+fontWidths], ax
	lds	si, dword ptr es:[di+fontOffsets]
	mov	word ptr [si], 0
	lds	si, dword ptr es:[di+fontWidths]
	mov	bx, gapWidth
	cmp	rotated, 0
	je	StoreWidth
	mov	bx, gapHeight
StoreWidth:
	mov	[si], bx
	add	di, fontImage
	mov	bx, 0
	push	bx
	push	es
	push	di
	push	bufferSeg
	inc	ax
	inc	ax
	push	ax
	mov	ax, 6
	push	ax
	push	gapWidth
	push	gapHeight
	call	gxSetVirtualHeader
	or	ax, ax
	je	ClearGap
	mov	result, ax
	jmp	short InitInterExit
ClearGap:
	push	es
	push	di
	mov	ax, 0
	push	ax
	call	gxClearVirtual
	or	ax, ax
	je	InitDone
	mov	result, ax
	jmp	short InitInterExit
InitDone:
	mov	result, 0
InitInterExit:
	mov	ax, result
	ret
txInitInter endp

; Move past the character just drawn and draw the gap after it. x and y are updated to the
; start of the next character. Direction is 0 for right, 1 for up, 2 for left and 3 for
; down. In directions 1 and 2 the character's own size has already been subtracted, so only
; the gap is left.
txPutInter proc far uses ds es si di, xPtr:dword, yPtr:dword, direction:word, charWidth:word, charHeight:word
	local	result:word
	local	font:dword
	local	gap:word
	local	rowHeight:word
	local	moveBefore:word
	local	moveAfter:word
	local	gapX:word
	local	gapY:word
	local	savedOriginX:word
	local	savedOriginY:word
	local	savedGrid:word
	LoadData
	cmp	direction, 0
	jne	CheckUp
	mov	ax, charWidth
	mov	gap, ax
	mov	moveBefore, offset BeforeRight
	mov	moveAfter, offset AfterRight
	jmp	short SwitchFont
CheckUp:
	cmp	direction, 1
	jne	CheckLeft
	mov	ax, charHeight
	mov	gap, ax
	mov	moveBefore, offset BeforeUp
	mov	moveAfter, offset AfterUp
	jmp	short SwitchFont
CheckLeft:
	cmp	direction, 2
	jne	CheckDown
	mov	ax, charWidth
	mov	gap, ax
	mov	moveBefore, offset BeforeLeft
	mov	moveAfter, offset AfterLeft
	jmp	short SwitchFont
CheckDown:
	cmp	direction, 3
	je	UseDown
	mov	result, -1003
	jmp	PutInterExit
UseDown:
	mov	ax, charHeight
	mov	gap, ax
	mov	moveBefore, offset BeforeDown
	mov	moveAfter, offset AfterDown
	jmp	short SwitchFont
SwitchFont:
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	SelectGapFont
	mov	result, ax
	jmp	PutInterExit
SelectGapFont:
	LoadData
	push	ds
	mov	ax, offset txIntFont
	push	ax
	call	txSetFont
	or	ax, ax
	je	FindGap
	mov	result, ax
	jmp	PutInterExit
FindGap:
	lds	si, xPtr
	mov	ax, [si]
	mov	gapX, ax
	lds	si, yPtr
	mov	ax, [si]
	mov	gapY, ax
	lds	si, font
	mov	ax, [si+fontHeight]
	mov	rowHeight, ax
	mov	ax, @data
	mov	es, ax
	mov	di, offset txIntFont
	test	word ptr [si+fontFace], FACE_FIXED
	je	UseSpacing
	; A fixed cell is wider than the character, so the gap is the rest of the cell.
	mov	bx, [si+fontFixedSpacing]
	sub	bx, gap
	les	di, dword ptr es:[di+fontWidths]
	mov	es:[di], bx
	jmp	short StoreGap
UseSpacing:
	mov	bx, [si+fontLetterSpacing]
StoreGap:
	mov	gap, bx
	cmp	direction, 0
	je	MoveToGap
	cmp	direction, 2
	je	MoveToGap
MoveToGap:
	jmp	moveBefore
BeforeRight:
	mov	bx, charWidth
	add	gapX, bx
	jmp	short DrawGap
BeforeUp:
	mov	bx, gap
	sub	gapY, bx
	jmp	short DrawGap
BeforeLeft:
	mov	bx, gap
	sub	gapX, bx
	jmp	short DrawGap
BeforeDown:
	mov	bx, charHeight
	add	gapY, bx
	jmp	short DrawGap
	; The position already includes the origin and the grid, so turn both off for txPutChar.
DrawGap:
	cmp	gap, 0
	je	RestoreFont
	mov	savedGrid, 0
	LoadData
	mov	si, offset txStatus
	mov	ax, [si+statOriginX]
	mov	savedOriginX, ax
	mov	word ptr [si+statOriginX], 0
	mov	ax, [si+statOriginY]
	mov	savedOriginY, ax
	mov	word ptr [si+statOriginY], 0
	cmp	txGridOn, 1
	jne	PutGap
	mov	savedGrid, 1
	mov	txGridOn, 0
PutGap:
	mov	ax, 1
	push	ax
	push	gapX
	push	gapY
	call	txPutChar
	mov	ax, savedGrid
	mov	txGridOn, ax
	mov	ax, savedOriginX
	mov	[si+statOriginX], ax
	mov	ax, savedOriginY
	mov	[si+statOriginY], ax
RestoreFont:
	push	word ptr font+2
	push	word ptr font
	call	txSetFont
	mov	ax, gapX
	mov	bx, gapY
	jmp	moveAfter
AfterRight:
	add	ax, gap
	jmp	short ReturnPosition
AfterUp:
	jmp	short ReturnPosition
AfterLeft:
	jmp	short ReturnPosition
AfterDown:
	add	bx, gap
	jmp	short ReturnPosition
ReturnPosition:
	les	di, xPtr
	mov	es:[di], ax
	les	di, yPtr
	mov	es:[di], bx
	mov	result, 0
PutInterExit:
	mov	ax, result
	ret
txPutInter endp
	end
