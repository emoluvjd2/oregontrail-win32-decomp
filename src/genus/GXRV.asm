; Fill an offscreen image with one color.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxBumpVirtual:far
	extrn gxMapVirtual:far

	.code
	public gxClearVirtual

gxClearVirtual proc far uses ds es si di, header:dword, color:word
	local	result:word
	local	address:dword
	local	planes:word
	local	rowsLeft:word
	local	pattern3:byte
	local	pattern2:byte
	local	pattern1:byte
	local	pattern:byte
	LoadData
	les	di, header
	push	es
	push	di
	xor	ax, ax
	push	ax
	push	ax
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	ChoosePattern
	mov	result, ax
	jmp	Finish
ChoosePattern:
	mov	word ptr address+2, dx
	mov	word ptr address, ax
	mov	pattern, 0
	mov	pattern1, 55h
	mov	pattern2, 0AAh
	mov	pattern3, 0FFh
	mov	ax, color
	mov	bx, es:[di+imgPlaneRows]
	mov	rowsLeft, bx
	xor	bx, bx
	mov	bl, es:[di+imgPlanes]
	mov	planes, bx
	cmp	bx, 1
	jne	PlanarPatterns
	cmp	byte ptr es:[di+imgBitsPerPixel], 1
	jne	CheckCga
	test	ax, 1
	je	Fill
	mov	al, 0FFh
	mov	pattern, al
	jmp	short Fill
CheckCga:
	cmp	byte ptr es:[di+imgBitsPerPixel], 2
	jne	Pattern256
	and	ax, 3
	mov	si, ax
	mov	al, pattern[si]
	mov	pattern, al
	jmp	short Fill
Pattern256:
	mov	pattern, al
	jmp	short Fill
	; Each bit of a 16-color value fills one plane with zeros or ones.
PlanarPatterns:
	xor	si, si
NextPlanePattern:
	mov	pattern[si], 0FFh
	rcr	ax, 1
	jb	PatternStored
	not	pattern[si]
PatternStored:
	inc	si
	cmp	si, planes
	jb	NextPlanePattern
Fill:
	xor	si, si
	mov	dx, es:[di+imgStride]
	mov	bx, dx
	not	bx
	les	di, address
	cld
FillRow:
	mov	al, pattern[si]
	mov	cx, dx
	cmp	di, bx
	ja	StoreByte
	jmp	short FillWords
	; This row crosses the end of a 64 KB bank.
FillByte:
	or	di, di
	jne	StoreByte
	push	dx
	push	ax
	mov	dx, word ptr header+2
	mov	ax, word ptr header
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	ax
	pop	dx
	jae	StoreByte
	jmp	short Finish
StoreByte:
	stosb
	loop	FillByte
	jmp	short NextPlane
FillWords:
	shr	cx, 1
FillWordsNow::
	mov	ah, al
	rep stosw
NextPlane:
	inc	si
	cmp	si, planes
	jb	NextRow
	xor	si, si
NextRow:
	dec	rowsLeft
	je	Success
	or	di, di
	jne	SameBank
	push	dx
	mov	dx, word ptr header+2
	mov	ax, word ptr header
	stc
	call	gxBumpVirtual
	pop	dx
	jae	SameBank
	mov	result, ax
	jmp	short Finish
SameBank:
	jmp	short FillRow
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxClearVirtual endp
	end
