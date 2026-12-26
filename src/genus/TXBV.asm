; Turn a font file into a font the drawing routines can use.
;
; The file packs the characters side by side in one wide bitmap. A table gives
; the bit position where each one starts. The library gives every character its
; own whole bytes, so each one is shifted left to a byte boundary.

	.model large, pascal
	include genus.inc
	extrn gxBumpVirtual:far
	extrn gxFillBuffer:far
	extrn gxMapVirtual:far
	extrn txVerifyBuffer:far

	.code
	public txBufferVirtual

; "source" is the file in the shared buffer and "available" is how much was read.
; "font" already has room for the image and the two tables.
txBufferVirtual proc far uses ds es si di, source:dword, available:word, font:dword
	local	result:word
	local	sourceStart:word
	local	sourceLast:word
	local	tablePtr[8]:byte
	local	rowPtr:dword
	local	pixelPtr:dword
	local	sourceStride:word
	local	rowsLeft:word
	local	rowCount:word
	local	firstChar:word
	local	lastChar:word
	local	charCount:word
	local	bitOffset:word
	local	bitmapOffset:word
	local	tableOffset:word
	local	imageSeg:word
	local	imageOff:word
	local	byteOffset:word
	LoadData
	lds	si, source
	mov	sourceStart, si
	mov	ax, si
	add	ax, available
	dec	ax
	mov	sourceLast, ax
	push	ds
	push	si
	call	txVerifyBuffer
	or	ax, ax
	je	BuildHeader
	mov	result, ax
	jmp	BufferVirtualExit
BuildHeader:
	les	di, font
	mov	ax, FONT_SIGNATURE
	mov	es:[di], ax
	mov	ax, 0
	mov	es:[di+fontType], ax
	mov	ax, [si+52h]
	mov	rowsLeft, ax
	mov	rowCount, ax
	mov	es:[di+fontHeight], ax
	mov	ax, [si+50h]
	mov	sourceStride, ax
	mov	ax, [si+2Ah]
	mov	es:[di+fontAscent], ax
	mov	ax, [si+2Eh]
	mov	es:[di+fontDescent], ax
	mov	ah, 1
	mov	al, 8
	mov	es:[di+fontAlignment], ax
	mov	word ptr es:[di+fontInk], 1
	mov	word ptr es:[di+fontPaper], 0
	mov	word ptr es:[di+fontDirection], 0
	mov	word ptr es:[di+fontFace], 0
	mov	word ptr es:[di+fontOperation], 0
	mov	word ptr es:[di+fontUnderline], 0
	mov	word ptr es:[di+fontLetterSpacing], 0
	mov	ax, [si+34h]
	mov	es:[di+fontMaxWidth], ax
	mov	es:[di+fontFixedSpacing], ax
	mov	ax, [si+48h]
	mov	tableOffset, ax
	mov	ax, [si+4Ch]
	mov	bitmapOffset, ax
	mov	ax, [si+24h]
	mov	firstChar, ax
	mov	es:[di+fontFirstChar], ax
	mov	ax, [si+26h]
	mov	lastChar, ax
	mov	es:[di+fontLastChar], ax
	sub	ax, [si+24h]
	inc	ax
CopyTable:
	mov	charCount, ax
	add	si, tableOffset
	les	di, font
	les	di, dword ptr es:[di+fontOffsets]
	mov	word ptr tablePtr+2, es
	mov	word ptr tablePtr, di
	cld
	mov	cx, charCount
	inc	cx
	rep movsw
	lds	si, source
	add	si, bitmapOffset
NextRow:
	push	si
	call	gxFillBuffer
	jae	RowReady
	mov	result, -3
	jmp	BufferVirtualExit
RowReady:
	mov	si, ax
	mov	word ptr rowPtr+2, ds
	mov	word ptr rowPtr, si
	lds	si, font
	lds	si, dword ptr [si+0A4h]
LocateRow:
	mov	word ptr tablePtr+2, ds
	mov	word ptr tablePtr, si
	les	di, font
	add	di, 24h
	mov	imageSeg, es
	mov	imageOff, di
	push	es
	push	di
	xor	ax, ax
	push	ax
	mov	ax, rowCount
	sub	ax, rowsLeft
	push	ax
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	RowMapped
	mov	result, ax
	jmp	BufferVirtualExit
RowMapped:
	mov	word ptr pixelPtr+2, dx
	mov	word ptr pixelPtr, ax
	les	di, pixelPtr
	mov	cx, charCount
NextChar:
	push	cx
	mov	ax, [si]
	and	ax, 7
	mov	bitOffset, ax
	mov	ax, [si]
	shr	ax, 1
	shr	ax, 1
	shr	ax, 1
	mov	byteOffset, ax
	mov	ax, [si+2]
	sub	ax, [si]
	jne	HasWidth
	jmp	SkipChar
HasWidth:
	mov	dx, ax
	shr	ax, 1
	shr	ax, 1
	shr	ax, 1
	and	dx, 7
	je	MaskReady
	inc	ax
	; CL is the shift for this character. CH masks the unused bits of its last byte.
MaskReady:
	mov	cl, dl
	xor	cl, 7
	inc	cl
	and	cl, 7
	mov	ch, 0FFh
	shl	ch, cl
	xor	cl, cl
	or	cx, bitOffset
	mov	bx, ax
	cmp	bx, 0
	je	SkipChar
	mov	word ptr tablePtr+2, ds
	mov	word ptr tablePtr, si
	lds	si, rowPtr
	add	si, byteOffset
	dec	bx
	je	LastByte
	; Shift two source bytes together so each output byte gets its low bits
	; from the next one.
CopyBytes:
	mov	ah, [si]
	mov	al, [si+1]
	inc	si
	shl	ax, cl
	mov	es:[di], ah
	inc	di
	jne	CountByte
	stc
	mov	dx, imageSeg
	mov	ax, imageOff
	call	gxBumpVirtual
	jae	CountByte
	mov	result, ax
	jmp	short BufferVirtualExit
CountByte:
	dec	bx
	jne	CopyBytes
	; Clear the bits that belong to the next character.
LastByte:
	mov	ah, [si]
	mov	al, [si+1]
	inc	si
	shl	ax, cl
	and	ah, ch
	mov	es:[di], ah
NextTargetByte:
	inc	di
	jne	CharDone
	stc
	mov	dx, imageSeg
	mov	ax, imageOff
	call	gxBumpVirtual
	jae	CharDone
	mov	result, ax
	jmp	short BufferVirtualExit
CharDone:
	lds	si, dword ptr tablePtr
SkipChar:
	inc	si
	inc	si
	pop	cx
	dec	cx
	je	RowDone
	jmp	NextChar
RowDone:
	lds	si, rowPtr
	add	si, sourceStride
	dec	rowsLeft
	je	Success
	jmp	NextRow
Success:
	mov	result, 0
BufferVirtualExit:
	mov	ax, result
	ret
txBufferVirtual endp
	end
