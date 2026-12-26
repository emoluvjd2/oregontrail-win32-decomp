; Draw strings.
;
; txCputstring copies the font settings into its own variables, and every character
; routine reads them from there.

	.model large, pascal
	include genus.inc
	extrn gxGetBuffer:far
	extrn gxGetDisplay:far
	extrn gxGetDispStruc:far
	extrn gxMapToKernel:far
	extrn gxSetDisplay:far
	extrn txChrWidth:far
	extrn txGetFont:far
	extrn txInitInter:far
	extrn txPutInit:far
	extrn txPutInter:far
	extrn txPutStringChar:far
	.data
	extrn txGridOn:word
	extrn txGridX:word
	extrn txGridY:word
	extrn txPinit:word
	extrn txStatus:word

	.code
	public txCputstring
	public txPutChar
	public txPutString
	public txSetGrid

; Place text by character cells of this size. A size of 1 by 1 turns the grid off.
txSetGrid proc far uses ds es si di, cellX:word, cellY:word
	local	result:word
	LoadData
	mov	ax, cellX
	mov	txGridX, ax
	mov	bx, cellY
	mov	txGridY, bx
	mov	txGridOn, 1
	cmp	ax, 1
	jne	GridDone
	cmp	bx, 1
	jne	GridDone
	mov	txGridOn, 0
GridDone:
	mov	result, 0
	mov	ax, result
	ret
txSetGrid endp

; Draw a string. It is copied first, so it can be in any segment.
txPutString proc far uses ds es si di, textSeg:word, textOff:word, x:word, y:word
	local	result:word
	local	textCopy[128]:byte
	LoadData
	push	ds
	cld
	push	dx
	mov	dx, textSeg
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, textOff
	mov	di, bp
	sub	di, 82h
	mov	textSeg, es
	mov	textOff, di
CopyTextByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyTextByte
	pop	ds
	push	ss
	lea	ax, textCopy
	push	ax
	push	x
	push	y
	call	txCputstring
	or	ax, ax
	je	StringDrawn
	mov	result, ax
	jmp	short PutStringExit
StringDrawn:
	mov	result, 0
PutStringExit:
	mov	ax, result
	ret
txPutString endp

txCputstring proc far uses ds es si di, text_:dword, x:word, y:word
	local	result:word
	local	operation[38]:byte
	local	ink:word
	local	paper:word
	local	face:word
	local	underlineRow:word
	local	fixedSpacing:word
	local	letterSpacing:word
	local	maxWidth:word
	local	firstChar:dword
	local	lastChar:word
	local	ascent:word
	local	descent:word
	local	charsLeft:word
	local	textWidth:word
	local	alignment:word
	local	direction:word
	local	bufferPtr:dword
	local	bufferSize:word
	local	fontRows:word
	local	sheetWidth:word
	local	displayNumber:word
	local	displayRecord:dword
	local	pageNumber:word
	local	font[6]:byte
	local	character[24]:byte
	local	charCount[12]:byte
	local	fontInkCopy:word
	local	fontPaperCopy:word
	local	nextX:word
	local	nextY:word
	local	cellWidth:word
	local	cellHeight:word
	local	clipping:word
	local	planes[16]:byte
	LoadData
	cmp	byte ptr txPinit, 1
	je	CheckGrid
	call	txPutInit
CheckGrid:
	cmp	txGridOn, 1
	jne	CheckDisplay
	mov	ax, txGridX
	mul	x
	mov	x, ax
	mov	ax, txGridY
	mul	y
	mov	y, ax
CheckDisplay:
	call	gxGetDisplay
	cmp	ax, 0
	jge	FindRecord
	cmp	ax, 28h
	jle	CheckTarget
	mov	result, -6
	jmp	CputstringExit
CheckTarget:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	cmp	word ptr es:[di+statTarget], 1
	je	UseFirstDisplay
	mov	result, -6
	jmp	CputstringExit
	; The display number is never pushed, so gxSetDisplay reads the wrong value. We keep
	; the bug to match the original.
UseFirstDisplay:
	xor	ax, ax
	call	gxSetDisplay
	xor	ax, ax
FindRecord:
	mov	displayNumber, ax
	push	ax
	call	gxGetDispStruc
	jae	FindKernelNumber
	mov	result, -999
	jmp	CputstringExit
FindKernelNumber:
	mov	word ptr displayRecord+2, dx
	mov	word ptr displayRecord, ax
	mov	ax, displayNumber
	push	ax
	call	gxMapToKernel
	or	ax, ax
	jge	LoadFont
	mov	result, -999
	jmp	CputstringExit
LoadFont:
	mov	displayNumber, ax
	les	di, displayRecord
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	CopyFontSettings
	mov	result, ax
	jmp	CputstringExit
CopyFontSettings:
	lds	si, dword ptr font
	mov	ax, [si+fontAlignment]
	mov	alignment, ax
	mov	ax, [si+fontDirection]
	mov	direction, ax
	mov	ax, [si+fontAscent]
	mov	ascent, ax
	mov	ax, [si+fontDescent]
	mov	descent, ax
	mov	ax, [si+fontFixedSpacing]
	mov	fixedSpacing, ax
	mov	ax, [si+fontLetterSpacing]
	mov	letterSpacing, ax
	mov	ax, [si+fontMaxWidth]
	mov	maxWidth, ax
	mov	ax, [si+fontFirstChar]
	mov	word ptr firstChar, ax
	mov	ax, [si+fontLastChar]
	mov	lastChar, ax
	mov	ax, [si+fontHeight]
	mov	fontRows, ax
	xor	ah, ah
	mov	al, es:[di+dispPlanes]
	mov	word ptr planes, ax
	mov	ax, [si+fontInk]
	mov	ink, ax
	mov	fontInkCopy, ax
	mov	ax, [si+fontPaper]
	mov	paper, ax
	mov	fontPaperCopy, ax
	mov	ax, [si+fontFace]
	mov	face, ax
	mov	ax, [si+fontOperation]
	mov	word ptr operation, ax
	mov	ax, [si+fontSheetWidth]
	mov	sheetWidth, ax
	mov	ax, [si+fontHeight]
	mov	fontRows, ax
	sub	ax, [si+fontDescent]
	add	ax, [si+fontUnderline]
	mov	underlineRow, ax
	test	word ptr [si+fontFace], FACE_FIXED
	jne	CopyStatus
NoFixedSpacing:
	mov	fixedSpacing, 0
CopyStatus:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	mov	ax, es:[di+statPage]
	mov	pageNumber, ax
	mov	ax, es:[di+statClip]
	mov	clipping, ax
	cmp	word ptr es:[di+statOriginX], 0
	je	AddOriginY
	mov	ax, es:[di+statOriginX]
	add	x, ax
AddOriginY:
	cmp	word ptr es:[di+statOriginY], 0
	je	GetTextBuffer
	mov	ax, es:[di+statOriginY]
	add	y, ax
GetTextBuffer:
	push	ss
	lea	ax, bufferPtr
	push	ax
	push	ss
	lea	ax, bufferSize
	push	ax
	call	gxGetBuffer
	or	ax, ax
	je	MeasureText
	mov	result, ax
	jmp	CputstringExit
MeasureText:
	lds	si, dword ptr font
	lds	si, dword ptr [si+fontWidths]
	push	si
	les	di, bufferPtr
	mov	cx, 200h
	rep movsb
	pop	si
	les	di, text_
	cld
	mov	al, 0
	mov	cx, 80h
	repne scasb
	sub	di, word ptr text_
	dec	di
	cmp	di, 0
	ja	AddWidths
	mov	result, 0
	jmp	CputstringExit
AddWidths:
	mov	charsLeft, di
	mov	word ptr charCount, di
	mov	textWidth, 0
	les	di, text_
	mov	cx, charsLeft
MeasureChar:
	mov	al, es:[di]
	xor	ah, ah
	cmp	ax, word ptr firstChar
	jb	NextMeasure
	cmp	ax, lastChar
	ja	NextMeasure
	mov	ax, fixedSpacing
	cmp	ax, 0
	jne	AddCharWidth
	mov	bl, es:[di]
	xor	bh, bh
	sub	bx, word ptr firstChar
	shl	bx, 1
	mov	ax, [bx+si]
	cmp	cx, 1
	je	AddCharWidth
	add	ax, letterSpacing
AddCharWidth:
	add	textWidth, ax
NextMeasure:
	inc	di
	loop	MeasureChar
	mov	ax, charsLeft
	cmp	ax, 1
	jbe	DrawText
	push	word ptr font+2
	push	word ptr font
	call	txInitInter
	or	ax, ax
	je	DrawText
	mov	result, ax
	jmp	short CputstringExit
DrawText:
	call	AlignText
	les	di, text_
DrawChar:
	mov	al, es:[di]
	xor	ah, ah
	mov	word ptr character, ax
	push	word ptr character
	call	txChrWidth
	cmp	ax, 0
	jle	NextChar
	push	ds
	push	si
	push	es
	push	di
	call	txPutStringChar
	pop	di
	pop	es
	pop	si
	pop	ds
	cmp	ax, 0
	je	BetweenChars
	cmp	ax, 0FC16h
	je	BetweenChars
BetweenChars:
	cmp	charsLeft, 1
	jbe	NextChar
	push	ss
	lea	ax, nextX
	push	ax
	push	ss
	lea	ax, nextY
	push	ax
	push	direction
	push	cellWidth
	push	cellHeight
	call	txPutInter
	mov	ax, nextX
	mov	x, ax
	mov	ax, nextY
	mov	y, ax
NextChar:
	inc	di
	dec	charsLeft
	jne	DrawChar
	mov	result, 0
CputstringExit:
	mov	ax, result
	ret
txCputstring endp

; Draw one character.
txPutChar proc far uses ds es si di, character:word, x:word, y:word
	local	result:word
	local	oneChar:word
	LoadData
	mov	al, byte ptr character
	mov	ah, 0
	mov	oneChar, ax
	push	ss
	lea	ax, oneChar
	push	ax
	push	x
	push	y
	call	txCputstring
	or	ax, ax
	je	CharDrawn
	mov	result, ax
	jmp	short PutCharExit
CharDrawn:
	mov	result, 0
PutCharExit:
	mov	ax, result
	ret
txPutChar endp

; Move the starting point to suit the alignment. The high byte is horizontal: 1 left,
; 2 center, 4 right. The low byte is vertical: 1 bottom, 2 baseline, 4 center, 8 top.
; The name is ours.

AlignText proc far
	mov	bx, alignment
	cmp	word ptr direction, 0
	je	AlignRight
	jmp	short AlignUp
AlignRight:
	cmp	bx, 108h
	jne	AlignRightAcross
	jmp	short AlignRightDone
AlignRightAcross:
	cmp	bh, 2
	jne	AlignRightCheckEnd
	mov	ax, textWidth
	shr	ax, 1
	sub	x, ax
	jmp	short AlignRightDown
AlignRightCheckEnd:
	cmp	bh, 4
	jne	AlignRightDown
	mov	ax, textWidth
	sub	x, ax
	jmp	short AlignRightDown
AlignRightDown:
	cmp	bl, 1
	jne	AlignRightBaseline
	mov	ax, fontRows
	sub	y, ax
	jmp	short AlignRightDone
AlignRightBaseline:
	cmp	bl, 2
	jne	AlignRightMiddle
	mov	ax, ascent
	sub	y, ax
	jmp	short AlignRightDone
AlignRightMiddle:
	cmp	bl, 4
	jne	AlignRightDone
	mov	ax, fontRows
	shr	ax, 1
	sub	y, ax
AlignRightDone:
	jmp	AlignExit
AlignUp:
	cmp	word ptr direction, 1
	jne	AlignLeft
	cmp	bx, 108h
	jne	AlignUpAcross
	jmp	short AlignUpDone
AlignUpAcross:
	cmp	bh, 2
	jne	AlignUpCheckEnd
	mov	ax, textWidth
	shr	ax, 1
	add	y, ax
	jmp	short AlignUpDown
AlignUpCheckEnd:
	cmp	bh, 4
	jne	AlignUpDown
	mov	ax, textWidth
	add	y, ax
AlignUpDown:
	cmp	bl, 1
	jne	AlignUpBaseline
	mov	ax, fontRows
	dec	ax
	sub	x, ax
	jmp	short AlignUpDone
AlignUpBaseline:
	cmp	bl, 2
	jne	AlignUpMiddle
	mov	ax, ascent
	sub	x, ax
	jmp	short AlignUpDone
AlignUpMiddle:
	cmp	bl, 4
	jne	AlignUpDone
	mov	ax, fontRows
	shr	ax, 1
	sub	x, ax
AlignUpDone:
	jmp	AlignExit
AlignLeft:
	cmp	word ptr direction, 2
	jne	AlignDown
	cmp	bx, 101h
	jne	AlignLeftAcross
	jmp	short AlignLeftDone
AlignLeftAcross:
	cmp	bh, 2
	jne	AlignLeftCheckEnd
	mov	ax, textWidth
	shr	ax, 1
	add	x, ax
	jmp	short AlignLeftDown
AlignLeftCheckEnd:
	cmp	bh, 4
	jne	AlignLeftDown
	mov	ax, textWidth
	add	x, ax
	jmp	short AlignLeftDown
AlignLeftDown:
	cmp	bl, 8
	jne	AlignLeftBaseline
	mov	ax, fontRows
	sub	y, ax
	jmp	short AlignLeftDone
AlignLeftBaseline:
	cmp	bl, 2
	jne	AlignLeftMiddle
	mov	ax, descent
	sub	y, ax
	jmp	short AlignLeftDone
AlignLeftMiddle:
	cmp	bl, 4
	jne	AlignLeftDone
	mov	ax, fontRows
	shr	ax, 1
	sub	y, ax
AlignLeftDone:
	jmp	short AlignExit
AlignDown:
	cmp	word ptr direction, 3
	jne	AlignExit
	cmp	bx, 101h
	jne	AlignDownAcross
	jmp	short AlignDownDone
AlignDownAcross:
	cmp	bh, 2
	jne	AlignDownCheckEnd
	mov	ax, textWidth
	shr	ax, 1
	sub	y, ax
	jmp	short AlignDownDown
AlignDownCheckEnd:
	cmp	bh, 4
	jne	AlignDownDown
	mov	ax, textWidth
	sub	y, ax
	jmp	short AlignDownDown
AlignDownDown:
	cmp	bl, 8
	jne	AlignDownBaseline
	mov	ax, fontRows
	sub	x, ax
	jmp	short AlignDownDone
AlignDownBaseline:
	cmp	bl, 2
	jne	AlignDownMiddle
	mov	ax, descent
	sub	x, ax
	jmp	short AlignDownDone
AlignDownMiddle:
	cmp	bl, 4
	jne	AlignExit
	mov	ax, fontRows
	shr	ax, 1
	sub	x, ax
AlignDownDone:
	jmp	short AlignExit
AlignExit:
	retf
AlignText endp
	end
