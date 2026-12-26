; Load a font from a file or from the video card.

	.model large, pascal
	include genus.inc
	extrn gxBumpVirtual:far
	extrn gxClearVirtual:far
	extrn gxCreateVirtual:far
	extrn gxDestroyVirtual:far
	extrn gxFarFree:far
	extrn gxFarMalloc:far
	extrn gxMapVirtual:far
	extrn gxVideoInfo:far
	extrn txLibFont:far
	.data
	extrn gxDosLib:word
	extrn gxHBuff:word

	.code
	public txFileFont
	public txRomFont

; Load a font that is in its own file rather than in a library.
txFileFont proc far uses ds es si di, memoryType:word, nameSeg:word, nameOff:word, fontSeg:word, fontOff:word
	local	result:word
	LoadData
	push	memoryType
	mov	ax, offset gxDosLib
	push	ds
	push	ax
	push	nameSeg
	push	nameOff
	push	fontSeg
	push	fontOff
	call	txLibFont
	mov	result, ax
	mov	ax, result
	ret
txFileFont endp

; Build a font from the characters in the video BIOS. Size 6 is 8 by 16, 2 is 8 by 14
; and anything else is 8 by 8.
txRomFont proc far uses ds es si di, memoryType:word, romSize:word, font:dword
	local	result:word
	local	glyphRows:word
	local	romGlyphs:dword
	local	sheetStride:word
	local	glyphRowsLeft:word
	local	glyphCount:word
	local	glyphsLeft:word
	local	unsetSeg:word
	local	unsetOff:word
	LoadData
	lds	si, font
	mov	ax, FONT_SIGNATURE
	mov	[si+fontSignature], ax
	mov	ax, 1
	mov	[si+fontType], ax
	mov	word ptr [si+fontSheetWidth], 8
	mov	ah, 1
	mov	al, 8
	mov	[si+fontAlignment], ax
	mov	word ptr [si+fontInk], 1
	mov	word ptr [si+fontPaper], 0
	mov	word ptr [si+fontDirection], 0
	mov	word ptr [si+fontFace], 0
	mov	word ptr [si+fontOperation], 0
	mov	word ptr [si+fontUnderline], 0
	mov	word ptr [si+fontLetterSpacing], 0
	mov	word ptr [si+fontMaxWidth], 8
	mov	word ptr [si+fontFixedSpacing], 8
	cmp	romSize, 6
	jne	Try8x14
	mov	glyphRows, 10h
	mov	glyphCount, 100h
	mov	ax, glyphRows
	mov	[si+fontHeight], ax
	mov	word ptr [si+fontFirstChar], 0
	mov	word ptr [si+fontLastChar], 0FFh
	mov	word ptr [si+fontAscent], 0Ch
	mov	word ptr [si+fontDescent], 4
	push	bp
	mov	bh, 6
	mov	al, 30h
	mov	ah, 11h
	int	10h
	mov	di, bp
	pop	bp
	jmp	MakeSheet
Try8x14:
	cmp	romSize, 2
	jne	Use8x8
	mov	glyphRows, 0Eh
	mov	glyphCount, 100h
	mov	ax, glyphRows
	mov	[si+fontHeight], ax
	mov	word ptr [si+fontFirstChar], 0
	mov	word ptr [si+fontLastChar], 0FFh
	mov	word ptr [si+fontAscent], 0Ah
	mov	word ptr [si+fontDescent], 4
	push	bp
	mov	bh, 2
	mov	al, 30h
	mov	ah, 11h
	int	10h
	mov	di, bp
	pop	bp
	jmp	short MakeSheet
Use8x8:
	mov	glyphRows, 8
	mov	glyphCount, 80h
	mov	ax, glyphRows
	mov	[si+fontHeight], ax
	mov	word ptr [si+fontFirstChar], 0
	mov	word ptr [si+fontLastChar], 7Fh
	mov	word ptr [si+fontAscent], 6
	mov	word ptr [si+fontDescent], 2
	mov	ax, @data
	mov	es, ax
	mov	di, offset gxHBuff
	push	es
	push	di
	call	gxVideoInfo
	cmp	byte ptr es:[di], 3
	je	FullSet
	cmp	byte ptr es:[di], 5
	je	FullSet
	push	dx
	mov	dx, 0F000h
	mov	es, dx
	pop	dx
	mov	di, 0FA6Eh
	jmp	short MakeSheet
FullSet:
	mov	glyphCount, 100h
	mov	word ptr [si+fontLastChar], 0FFh
	push	bp
	mov	bh, 3
	mov	al, 30h
	mov	ah, 11h
	int	10h
	mov	di, bp
	pop	bp
MakeSheet:
	mov	word ptr romGlyphs+2, es
	mov	word ptr romGlyphs, di
	add	si, 24h
	push	memoryType
	push	ds
	push	si
	mov	ax, 6
	push	ax
	mov	ax, 8
	mov	bx, glyphCount
	mul	bx
	push	ax
	push	glyphRows
	call	gxCreateVirtual
	or	ax, ax
	je	ClearSheet
	mov	result, ax
	jmp	RomFontExit
ClearSheet:
	mov	ax, [si+imgStride]
	mov	sheetStride, ax
	push	ds
	push	si
	xor	ax, ax
	push	ax
	call	gxClearVirtual
	or	ax, ax
	je	MakeTables
	mov	result, ax
	jmp	RomFontExit
MakeTables:
	xor	ax, ax
	push	ax
	mov	ax, 202h
	push	ax
	call	gxFarMalloc
	or	dx, dx
	jne	MakeWidths
	mov	result, -26
	jmp	DestroySheet
MakeWidths:
	lds	si, font
	mov	[si+fontOffsets+2], dx
	mov	[si+fontOffsets], ax
	xor	ax, ax
	push	ax
	mov	ax, 200h
	push	ax
	call	gxFarMalloc
	or	dx, dx
	jne	MapSheet
	mov	result, -26
	jmp	FreeOffsets
MapSheet:
	mov	[si+fontWidths+2], dx
	mov	[si+fontWidths], ax
	les	di, font
	add	di, 24h
	push	es
	push	di
	xor	ax, ax
	push	ax
	push	ax
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	CopyGlyphs
	mov	result, ax
	jmp	short FreeOffsets
CopyGlyphs:
	mov	es, dx
	mov	di, ax
	lds	si, romGlyphs
	mov	ax, glyphRows
	mov	glyphRowsLeft, ax
	; The font image holds the characters side by side, one byte each. The bank change
	; below uses an address that is never set, but a font is too small to reach it.
CopyGlyphRow:
	xor	bx, bx
	mov	ax, glyphCount
	mov	glyphsLeft, ax
CopyGlyphByte:
	mov	al, [bx+si]
	mov	es:[di], al
	mov	ax, glyphRows
	add	bx, ax
	inc	di
	jne	NextGlyph
	stc
	mov	dx, unsetSeg
	mov	ax, unsetOff
	call	gxBumpVirtual
	jae	NextGlyph
	mov	result, -999
	jmp	short FreeWidths
NextGlyph:
	dec	glyphsLeft
	jne	CopyGlyphByte
	inc	si
	dec	glyphRowsLeft
	jne	CopyGlyphRow
	lds	si, font
	les	di, dword ptr [si+fontWidths]
	cld
	mov	ax, 8
	mov	cx, 100h
	rep stosw
	les	di, dword ptr [si+fontOffsets]
	xor	ax, ax
	mov	cx, 101h
StoreOffset:
	mov	es:[di], ax
	add	ax, 8
	inc	di
	inc	di
	loop	StoreOffset
	mov	ax, 0
	jmp	short StoreResult
FreeWidths:
	lds	si, font
	push	word ptr [si+fontWidths+2]
	push	word ptr [si+fontWidths]
	call	gxFarFree
FreeOffsets:
	lds	si, font
	push	word ptr [si+fontOffsets+2]
	push	word ptr [si+fontOffsets]
	call	gxFarFree
DestroySheet:
	lds	si, font
	add	si, 24h
	push	ds
	push	si
	call	gxDestroyVirtual
	jmp	short RomFontExit
StoreResult:
	mov	result, ax
RomFontExit:
	mov	ax, result
	ret
txRomFont endp
	end
