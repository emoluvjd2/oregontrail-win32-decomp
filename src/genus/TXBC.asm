; Work out where each character of a font lies in its image.

	.model large, pascal
	include genus.inc

	.code
	public txBufferCoTWid

; Fill in the font's table of character positions and its table of widths. The library
; starts every character on a byte boundary, so each position is the total of the
; earlier widths, each rounded up to a multiple of 8. The first position is left as it
; was. "available" is the number of bytes in the buffer and is not used. Returns 0.
txBufferCoTWid proc far uses ds es si di, source:dword, available:word, font:dword
	local	result:word
	local	charCount:word
	LoadData
	lds	si, source
	mov	ax, [si+fileLastChar]
	sub	ax, [si+fileFirstChar]
	inc	ax
	mov	charCount, ax
	add	si, [si+fileOffsets]
	les	di, font
	les	di, dword ptr es:[di+fontOffsets]
	xor	dx, dx
	mov	cx, charCount
NextPosition:
	mov	ax, [si+2]
	sub	ax, [si]
	mov	bx, ax
	shr	ax, 1
	shr	ax, 1
	shr	ax, 1
	and	bx, 7
	je	AddWidth
	inc	ax
AddWidth:
	shl	ax, 1
	shl	ax, 1
	shl	ax, 1
	add	dx, ax
	mov	es:[di+2], dx
	inc	si
	inc	si
	inc	di
	inc	di
	loop	NextPosition
	les	di, font
	mov	es:[di+fontSheetWidth], dx
	lds	si, source
	add	si, [si+fileOffsets]
	les	di, dword ptr es:[di+fontWidths]
	inc	si
	inc	si
	mov	cx, charCount
	; Each width is the next character's position in the file minus this one's.
NextWidth:
	lodsw
	sub	ax, [si-4]
	stosw
	loop	NextWidth
	mov	result, 0
	mov	ax, result
	ret
txBufferCoTWid endp
	end
