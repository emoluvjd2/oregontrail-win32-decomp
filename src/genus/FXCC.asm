; Change one color into another in an image.

	.model large, pascal
	include genus.inc
	extrn gxGetBuffer:far
	extrn gxGetVirtualScanLine:far
	extrn gxSetVirtualScanLine:far

	.code
	public fxConvertBitmapColor
	public fxConvertColor

; Change every pixel of "oldColor" in one row of the image to "newColor". Returns 0, or
; -2 if the shared buffer cannot hold the row. The size check is signed, so a buffer of
; 32 KB or more counts as too small.
fxConvertColor proc far uses ds es si di, image:dword, row:word, oldColor:word, newColor:word
	local	result:word
	local	buffer:dword
	local	bufferSize:word
	local	stride:word
	local	planes:word
	local	bitsPerPixel:word
	LoadData
	push	ss
	lea	ax, buffer
	push	ax
	push	ss
	lea	ax, bufferSize
	push	ax
	call	gxGetBuffer
	les	di, buffer
	lds	si, image
	mov	al, [si+imgBitsPerPixel]
	xor	ah, ah
	mov	bitsPerPixel, ax
	mov	al, [si+imgPlanes]
	mov	planes, ax
	mov	bx, [si+imgStride]
	mov	stride, bx
	mul	bx
	or	dx, dx
	jne	BufferTooSmall
	cmp	ax, bufferSize
	jle	ReadRow
BufferTooSmall:
	mov	result, -2
	jmp	short ConvertColorExit
ReadRow:
	push	ds
	push	si
	push	row
	push	es
	push	di
	call	gxGetVirtualScanLine
	or	ax, ax
	je	ConvertRow
	mov	result, ax
	jmp	short ConvertColorExit
ConvertRow:
	push	es
	push	di
	push	stride
	push	planes
	push	bitsPerPixel
	push	oldColor
	push	newColor
	call	fxConvertBitmapColor
	push	ds
	push	si
	push	row
	push	es
	push	di
	call	gxSetVirtualScanLine
	mov	result, ax
ConvertColorExit:
	mov	ax, result
	ret
fxConvertColor endp

; Change "oldColor" to "newColor" in one row of pixels already in memory. "byteCount" is
; the size of one plane. Any other number of planes than one is treated as four planes
; of one bit. Returns 0.
;
; This works for 8 bits per pixel. With 1 or 2 bits the test also includes the earlier
; pixels of the same byte, so a pixel is only changed if they are all zero. fxCreateMask
; is affected when it clears the key color in such images.
fxConvertBitmapColor proc far uses ds es si di, bitmap:dword, byteCount:word, planeCount:word, pixelBits:word, oldColor:word, newColor:word
	local	result:word
	local	pixelsPerByte:word
	LoadData
	les	di, bitmap
	mov	ax, oldColor
	cmp	ax, newColor
	jne	MaskColors
	jmp	ConvertBitmapDone
	; Drop the bits of the two colors that the image has no room for.
MaskColors:
	mov	ax, planeCount
	mul	pixelBits
	mov	cl, al
	mov	ax, 1
	shl	ax, cl
	dec	ax
	and	oldColor, ax
	and	newColor, ax
	mov	ax, 8
	div	byte ptr pixelBits
	mov	pixelsPerByte, ax
	mov	ax, 1
	mov	cx, pixelBits
	shl	ax, cl
	dec	ax
	mov	ah, al
	not	ah
	mov	dx, ax
	mov	bh, byte ptr oldColor
	mov	bl, byte ptr newColor
	mov	cx, byteCount
	cld
	cmp	planeCount, 1
	jne	PlanarByte
PackedByte:
	push	cx
	mov	cx, pixelsPerByte
	xor	ah, ah
	mov	al, es:[di]
	; Shift the next pixel into AH and put it back, changed or not, at the other end of AL.
PackedPixel:
	push	cx
	mov	cx, pixelBits
	shl	ax, cl
	pop	cx
	cmp	ah, bh
	jne	StorePixel
	mov	ah, bl
StorePixel:
	or	al, ah
	loop	PackedPixel
	stosb
	pop	cx
	loop	PackedByte
	jmp	short ConvertBitmapDone
PlanarByte:
	push	cx
	mov	cx, pixelsPerByte
PlanarPixel:
	push	cx
	push	di
	xor	ax, ax
	xor	cx, cx
	; Rotate each plane by one bit, which leaves this pixel in the lowest bit. After eight
	; pixels every byte is back in its first position.
ReadPlane:
	xor	al, al
	rol	byte ptr es:[di], 1
	rcl	al, 1
	shl	al, cl
	or	ah, al
	add	di, byteCount
	inc	cl
	cmp	cl, 4
	jb	ReadPlane
	pop	di
	pop	cx
	cmp	ah, bh
	jne	NextPlanarPixel
	push	cx
	push	di
	xor	cx, cx
WritePlane:
	mov	al, bl
	shr	al, cl
	and	al, dl
	and	es:[di], dh
	or	es:[di], al
	add	di, byteCount
	inc	cl
	cmp	cl, 4
	jb	WritePlane
	pop	di
	pop	cx
NextPlanarPixel:
	loop	PlanarPixel
	inc	di
	pop	cx
	loop	PlanarByte
ConvertBitmapDone:
	mov	result, 0
	mov	ax, result
	ret
fxConvertBitmapColor endp
	end
