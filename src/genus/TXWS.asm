; Draw text on several lines.
;
; Lines break at spaces, and the text stops at the bottom of the viewport.

	.model large, pascal
	include genus.inc

	extrn txCputstring:far
	extrn txCStrWidth:far
	extrn txGetFont:far
	.data
	extrn gxHBuff:word
	extrn txStatus:word

	.code
	public txWrapString

; Draw a string that wraps at the right edge of the viewport. x and y count from the corner
; of the viewport and are updated to where the text ended. The font is switched to replace
; the screen and to anchor at the top left, then restored. Returns -1003 unless the text
; runs to the right.
; An empty string goes wrong. The exit restores the font settings through an address that
; was never set, and adds an unset width to x. The test for text of 128 characters or more
; cannot succeed, because the search for the end stops at 127.
txWrapString proc far uses ds es si di, text_:dword, xPtr:dword, yPtr:dword
	local	result:word
	local	font:dword
	local	savedAlignment:word
	local	savedOperation:word
	local	helperChar:word
	local	textLength:word
	local	viewLeft:word
	local	viewTop:word
	local	viewRight:word
	local	viewBottom:word
	local	viewWidth:word
	local	viewHeight:word
	local	penX:word
	local	penY:word
	local	rowHeight:word
	local	helperStart:word
	local	lastWidth:word
	local	helperCount:word
	local	textCopy[128]:byte
	LoadData
	push	ds
	cld
	push	dx
	mov	dx, word ptr text_+2
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, word ptr text_
	mov	di, bp
	sub	di, 0A6h
	mov	word ptr text_+2, es
	mov	word ptr text_, di
CopyTextByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyTextByte
	pop	ds
	lds	si, xPtr
	mov	ax, [si]
	mov	penX, ax
	lds	si, yPtr
	mov	ax, [si]
	mov	penY, ax
	les	di, text_
	mov	dx, di
	cld
	mov	al, 0
	mov	cx, 80h
	repne scasb
	sub	di, dx
	dec	di
	mov	textLength, di
	cmp	textLength, 80h
	jb	CheckEmpty
	mov	result, -1005
	jmp	WrapStringExit
CheckEmpty:
	cmp	textLength, 0
	ja	FindFont
	jmp	short StorePosition
FindFont:
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	CheckDirection
	mov	result, ax
	jmp	WrapStringExit
CheckDirection:
	lds	si, font
	cmp	word ptr [si+fontDirection], 0
	je	ChangeSettings
	mov	result, -1003
	jmp	WrapStringExit
ChangeSettings:
	mov	ax, [si+fontAlignment]
	mov	savedAlignment, ax
	mov	ax, 9
	mov	[si+fontAlignment], ax
	mov	ax, [si+fontOperation]
	mov	savedOperation, ax
	mov	ax, 0
	mov	[si+fontOperation], ax
	mov	ax, [si+fontHeight]
	mov	rowHeight, ax
	LoadData
	mov	si, offset txStatus
	mov	ax, [si+statOriginX]
	mov	viewLeft, ax
	mov	ax, [si+statOriginY]
	mov	viewTop, ax
	mov	ax, [si+statViewRight]
	mov	viewRight, ax
	sub	ax, [si+statOriginX]
	inc	ax
	mov	viewWidth, ax
	mov	ax, [si+statViewBottom]
	mov	viewBottom, ax
	sub	ax, [si+statOriginY]
	inc	ax
	mov	viewHeight, ax
	call	WrapLines
	or	ax, ax
	je	StorePosition
	mov	result, ax
	jmp	short RestoreSettings
StorePosition:
	lds	si, xPtr
	mov	ax, penX
	add	ax, lastWidth
	mov	[si], ax
	lds	si, yPtr
	mov	ax, penY
	mov	[si], ax
	mov	result, 0
RestoreSettings:
	lds	si, font
	mov	ax, savedAlignment
	mov	[si+fontAlignment], ax
	mov	ax, savedOperation
	mov	[si+fontOperation], ax
WrapStringExit:
	cld
	mov	ax, result
	ret
txWrapString endp

; Draw the lines of txWrapString, using its variables. The name is ours.
; The buffer gxHBuff gets the position of the end of the text and then of each space, going
; backward, with 0 at the end of the list. Each line takes the first break in the list
; that makes it fit. A space right after a one-letter first word is left out of the list,
; so if that word has to stand alone on its line it is not drawn.
wrapText	equ	<[bp+0Eh]>
cutChar	equ	<[bp-0Ch]>
wrapLength	equ	<[bp-0Eh]>
wrapWidth	equ	<[bp-18h]>
wrapHeight	equ	<[bp-1Ah]>
lineX	equ	<[bp-1Ch]>
lineY	equ	<[bp-1Eh]>
lineHeight	equ	<[bp-20h]>
lineStart	equ	<[bp-22h]>
lineWidth	equ	<[bp-24h]>
breakCount	equ	<[bp-26h]>

WrapLines proc far
	lds	si, dword ptr wrapText
	les	di, dword ptr wrapText
	mov	cx, wrapLength
	cld
	mov	al, 20h
	repne scasb
	or	cx, cx
	je	MeasureFirstWord
	mov	al, es:[di-1]
	mov	cutChar, al
	mov	byte ptr es:[di-1], 0
MeasureFirstWord:
	push	ds
	push	si
	call	txCStrWidth
	mov	lineWidth, ax
	cmp	byte ptr es:[di-1], 0
	jne	CheckFirstWord
	mov	al, cutChar
	mov	es:[di-1], al
CheckFirstWord:
	mov	ax, lineWidth
	add	ax, lineX
	cmp	ax, wrapWidth
	jle	ListBreaks
	cmp	word ptr lineX, 0
	jne	StartBelow
	jmp	LinesDone
	; The first word does not fit after x, so start on the next line.
StartBelow:
	mov	word ptr lineX, 0
	mov	ax, lineY
	add	ax, lineHeight
	mov	lineY, ax
ListBreaks:
	LoadData
	mov	si, offset gxHBuff
	les	di, dword ptr wrapText
	add	di, wrapLength
	xor	bx, bx
	mov	cx, wrapLength
	mov	[bx+si], cl
	inc	bx
NextBreak:
	std
	mov	al, 20h
	repne scasb
	or	cl, cl
	je	EndList
	mov	[bx+si], cl
	inc	byte ptr [bx+si]
	inc	bx
	jmp	short NextBreak
	; DI is back at the start of the text.
EndList:
	mov	breakCount, bx
	mov	[bx+si], cl
	mov	word ptr lineStart, 0
NextLine:
	xor	bx, bx
	mov	ax, lineStart
	cmp	ax, wrapLength
	jl	TryBreak
	jmp	LinesDone
TryBreak:
	mov	word ptr lineWidth, 0
	mov	ax, lineY
	add	ax, lineHeight
	cmp	ax, wrapHeight
	jle	MeasureLine
	jmp	LinesDone
MeasureLine:
	push	bx
	mov	bl, [bx+si]
	xor	bh, bh
	mov	dl, es:[bx+di]
	mov	cutChar, dl
	mov	byte ptr es:[bx+di], 0
	push	bx
	push	es
	mov	ax, di
	add	ax, lineStart
	push	ax
	call	txCStrWidth
	mov	lineWidth, ax
	pop	bx
	mov	dl, cutChar
	mov	es:[bx+di], dl
	pop	bx
	add	ax, lineX
	cmp	ax, wrapWidth
	jle	DrawLine
	cmp	bx, breakCount
	jne	ShorterLine
	jmp	short LinesDone
ShorterLine:
	inc	bx
	jmp	short TryBreak
DrawLine:
	inc	bx
	mov	bl, [bx+si-1]
	mov	dl, es:[bx+di]
	mov	cutChar, dl
	mov	byte ptr es:[bx+di], 0
	push	bx
	push	es
	mov	ax, di
	add	ax, lineStart
	push	ax
	push	word ptr lineX
	push	word ptr lineY
	call	txCputstring
	pop	bx
	mov	dl, cutChar
	mov	es:[bx+di], dl
	mov	lineStart, bx
	; Skip the space where the line was cut.
	inc	word ptr lineStart
	mov	ax, lineStart
	cmp	ax, wrapLength
	jae	LinesDone
	mov	word ptr lineX, 0
	mov	ax, lineY
	add	ax, lineHeight
	mov	lineY, ax
	jmp	NextLine
LinesDone:
	mov	ax, 0
	retf
WrapLines endp
	end
