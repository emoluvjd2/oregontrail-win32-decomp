; Measure characters and strings.
;
; The first loop in txStrLen and txStrWidth copies the string onto the stack, so it can be in
; any segment. The space holds 128 bytes and the loop does not check for a longer string.

	.model large, pascal
	include genus.inc
	extrn gxGetBuffer:far
	extrn txGetFont:far

	.code
	public txChrHeight
	public txChrWidth
	public txCStrWidth
	public txStrLen
	public txStrWidth

; Return the length of a string, up to 127. The name is ours.
CountChars proc far uses ds es si di, text_:dword
	local	result:word
	LoadData
	les	di, text_
	cld
	mov	al, 0
	mov	cx, 80h
	repne scasb
	sub	di, word ptr text_
	dec	di
	mov	result, di
	mov	ax, result
	ret
CountChars endp

; Return the length of a string.
txStrLen proc far uses ds es si di, textSeg:word, textOff:word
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
CopyLengthByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyLengthByte
	pop	ds
	mov	ax, textSeg
	push	ax
	mov	ax, textOff
	push	ax
	call	CountChars
	mov	result, ax
	mov	ax, result
	ret
txStrLen endp

; Return the width of a string in pixels. Characters that are not in the font add nothing, and
; the space between letters is left out after the last one. This also copies 512 bytes
; to the shared buffer and never uses them.
txCStrWidth proc far uses ds es si di, text_:dword
	local	result:word
	local	firstChar:word
	local	lastChar:word
	local	fixedSpacing:word
	local	letterSpacing:word
	local	textLength:word
	local	bufferPtr:dword
	local	bufferSize:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	CopySettings
	mov	result, ax
	jmp	CStrWidthExit
CopySettings:
	lds	si, font
	mov	ax, [si+fontFirstChar]
	mov	firstChar, ax
	mov	ax, [si+fontLastChar]
	mov	lastChar, ax
	mov	ax, [si+fontLetterSpacing]
	mov	letterSpacing, ax
	mov	fixedSpacing, 0
	test	word ptr [si+fontFace], FACE_FIXED
	je	FindBuffer
	mov	ax, [si+fontFixedSpacing]
	mov	fixedSpacing, ax
FindBuffer:
	push	ss
	lea	ax, bufferPtr
	push	ax
	push	ss
	lea	ax, bufferSize
	push	ax
	call	gxGetBuffer
	or	ax, ax
	je	CountText
	mov	result, ax
	jmp	short CStrWidthExit
CountText:
	lds	si, text_
	les	di, bufferPtr
	push	di
	cld
	mov	cx, 200h
	rep movsb
	pop	di
	mov	ax, word ptr text_+2
	push	ax
	mov	ax, word ptr text_
	push	ax
	call	CountChars
	cmp	ax, 0
	ja	AddWidths
	mov	result, 0
	jmp	short CStrWidthExit
AddWidths:
	mov	textLength, ax
	mov	result, 0
	; DS:SI is past the end of the text here. The two loads below replace this one.
	lds	si, dword ptr [si+0A8h]
	les	di, text_
	mov	cx, textLength
	lds	si, font
	lds	si, dword ptr [si+fontWidths]
NextWidth:
	mov	al, es:[di]
	xor	ah, ah
	cmp	ax, firstChar
	jb	SkipWidth
	cmp	ax, lastChar
	ja	SkipWidth
	mov	ax, fixedSpacing
	cmp	ax, 0
	jne	AddWidth
	mov	bl, es:[di]
	xor	bh, bh
	sub	bx, firstChar
	shl	bx, 1
	mov	ax, [bx+si]
	cmp	cx, 1
	je	AddWidth
	cmp	ax, 0
	jle	SkipWidth
	add	ax, letterSpacing
AddWidth:
	add	result, ax
SkipWidth:
	inc	di
	loop	NextWidth
CStrWidthExit:
	mov	ax, result
	ret
txCStrWidth endp

; Return the width of a string in pixels, or an error from txCStrWidth.
txStrWidth proc far uses ds es si di, textSeg:word, textOff:word
	local	result:word
	local	widthCopy[128]:byte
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
CopyWidthByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyWidthByte
	pop	ds
	push	ss
	lea	ax, widthCopy
	push	ax
	call	txCStrWidth
	or	ax, ax
	je	NoWidth
	mov	result, ax
	jmp	short StrWidthExit
NoWidth:
	mov	result, 0
StrWidthExit:
	mov	ax, result
	ret
txStrWidth endp

; Return the width of one character, or -1002 if it is not in the font.
txChrWidth proc far uses ds es si di, character:word
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	CheckRange
	mov	result, ax
	jmp	short ChrWidthExit
CheckRange:
	lds	si, font
	mov	bl, byte ptr character
	xor	bh, bh
	cmp	bx, [si+fontFirstChar]
	jb	NotInFont
	cmp	bx, [si+fontLastChar]
	jbe	LookUpWidth
NotInFont:
	mov	result, -1002
	jmp	short ChrWidthExit
LookUpWidth:
	sub	bx, [si+fontFirstChar]
	shl	bx, 1
	lds	si, dword ptr [si+fontWidths]
	mov	ax, [bx+si]
	mov	result, ax
ChrWidthExit:
	mov	ax, result
	ret
txChrWidth endp

; Return the height of the characters in the current font.
txChrHeight proc far uses ds es si di
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	ReturnHeight
	mov	result, ax
	jmp	short ChrHeightExit
ReturnHeight:
	lds	si, font
	mov	ax, [si+fontHeight]
	mov	result, ax
ChrHeightExit:
	mov	ax, result
	ret
txChrHeight endp
	end
