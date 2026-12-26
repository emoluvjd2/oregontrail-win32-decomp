; Make a mask for drawing an image with a transparent color.
;
; Pixels of the key color become ones in the mask and all others become zeros.

	.model large, pascal
	include genus.inc
	extrn fxConvertBitmapColor:far
	extrn fxGetKeyColor:far
	extrn gxGetBuffer:far
	extrn gxGetVirtualScanLine:far
	extrn gxSetVirtualScanLine:far

	.code
	public fxCreateBitmapMask
	public fxCreateMask

; Build the mask one scan line at a time. The image and mask must have the same
; size and pixel format. If the key color is not zero, also clear those pixels in
; the image so it can be combined with OR.
fxCreateMask proc far uses ds es si di, image:dword, mask:dword
	local	result:word
	local	buffer:dword
	local	halfSize:word
	local	stride:word
	local	planes:word
	local	bitsPerPixel:word
	local	keyColor:word
	local	rowsLeft:word
	local	row:word
	LoadData
	lds	si, image
	les	di, mask
	cmp	word ptr [si+imgSignature], IMAGE_SIGNATURE
	jne	BadSignature
	cmp	word ptr es:[di+imgSignature], IMAGE_SIGNATURE
	je	CheckFormat
BadSignature:
	mov	result, -28
	jmp	RestoreSlots
CheckFormat:
	mov	ax, [si+imgStride]
	mov	stride, ax
	xor	ah, ah
	mov	al, [si+imgPlanes]
	mov	planes, ax
	mov	al, [si+imgBitsPerPixel]
	mov	bitsPerPixel, ax
	cmp	al, es:[di+imgBitsPerPixel]
	je	CheckSize
	mov	result, -6
	jmp	RestoreSlots
CheckSize:
	mov	ax, [si+imgWidth]
	cmp	ax, es:[di+imgWidth]
	jne	SizeMismatch
	mov	bx, [si+imgHeight]
	mov	rowsLeft, bx
	cmp	bx, es:[di+imgHeight]
	je	GetScratch
SizeMismatch:
	mov	result, -2003
	jmp	RestoreSlots
GetScratch:
	push	ss
	lea	ax, buffer
	push	ax
	push	ss
	lea	ax, halfSize
	push	ax
	call	gxGetBuffer
	shr	halfSize, 1
	mov	ax, stride
	mul	planes
	or	dx, dx
	jne	BufferTooSmall
	cmp	ax, halfSize
	jbe	ShareSlots
BufferTooSmall:
	mov	result, -2
	jmp	RestoreSlots
	; New in 2.03. Images outside conventional memory share four 16 KB slots. When
	; both use the same kind of memory, give two slots to each so that neither pushes
	; the other out.
ShareSlots:
	mov	ax, [si+imgMemoryType]
	cmp	ax, es:[di+imgMemoryType]
	jne	GetKey
	cmp	ax, 0
	je	GetKey
	mov	bx, 8000h
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 2
	mov	word ptr es:[di+imgFirstSlot], 2
	mov	word ptr es:[di+imgSlotCount], 2
GetKey:
	call	fxGetKeyColor
	mov	bx, ax
	mov	al, byte ptr bitsPerPixel
	mul	byte ptr planes
	mov	cl, al
	mov	ax, 1
	shl	ax, cl
	dec	ax
	and	bx, ax
	mov	keyColor, bx
	lds	si, buffer
	les	di, buffer
	add	di, halfSize
	mov	row, 0
NextLine:
	push	word ptr image+2
	push	word ptr image
	push	row
	push	ds
	push	si
	call	gxGetVirtualScanLine
	or	ax, ax
	jne	SaveResult
	push	ds
	push	si
	push	es
	push	di
	push	stride
	push	planes
	push	bitsPerPixel
	push	keyColor
	call	fxCreateBitmapMask
	push	word ptr mask+2
	push	word ptr mask
	push	row
	push	es
	push	di
	call	gxSetVirtualScanLine
	or	ax, ax
	jne	SaveResult
	cmp	keyColor, 0
	je	LineDone
	push	ds
	push	si
	push	stride
	push	planes
	push	bitsPerPixel
	push	keyColor
	xor	ax, ax
	push	ax
	call	fxConvertBitmapColor
	push	word ptr image+2
	push	word ptr image
	push	row
	push	ds
	push	si
	call	gxSetVirtualScanLine
	or	ax, ax
	jne	SaveResult
LineDone:
	inc	row
	dec	rowsLeft
	jne	NextLine
	mov	ax, 0
SaveResult:
	mov	result, ax
	; Let each image use all four slots again, even after an error.
RestoreSlots:
	lds	si, image
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, mask
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, result
	ret
fxCreateMask endp

; Make the mask for one scan line already in memory.
fxCreateBitmapMask proc far uses ds es si di, source:dword, target:dword, byteCount:word, planeCount:word, pixelBits:word, key:word
	local	result:word
	LoadData
	lds	si, source
	les	di, target
	mov	cx, byteCount
	mov	dx, key
	cld
	cmp	planeCount, 1
	je	OnePlane
	cmp	planeCount, 4
	je	FourPlanes
	jmp	BadFormat
OnePlane:
	cmp	pixelBits, 1
	je	OneBit
	cmp	pixelBits, 2
	je	TwoBits
	cmp	pixelBits, 8
	je	EightBits
	jmp	BadFormat
OneBit:
	ror	dl, 1
	not	dl
	cbw
	mov	dl, dh
	shr	cx, 1
OneBitWord:
	lodsw
	xor	ax, dx
	stosw
	loop	OneBitWord
	jmp	short MaskMade
TwoBits:
	mov	dh, 3
	; New in 2.03. BL counts the four pixels in a byte. Version 2.02 used CX for both
	; this count and the bytes left, which made the loop run past the line.
TwoBitByte:
	mov	bl, 4
	lodsb
TwoBitPixel:
	xor	ah, ah
	shl	ax, 1
	shl	ax, 1
	xor	ah, dl
	mov	ah, dh
	je	AddPixel
	xor	ah, ah
AddPixel:
	or	al, ah
	dec	bl
	jne	TwoBitPixel
	stosb
	loop	TwoBitByte
	jmp	short MaskMade
EightBits:
	lodsb
	mov	ah, al
	xor	al, al
	cmp	ah, dl
	jne	StoreByte
	not	al
StoreByte:
	stosb
	loop	EightBits
	jmp	short MaskMade
FourPlanes:
	cmp	pixelBits, 1
	je	FourPlaneSetup
	jmp	short BadFormat
FourPlaneSetup:
	mov	dh, dl
	not	dh
	mov	bx, cx
	; A pixel matches only if its bit agrees with the key in all four planes.
FourPlaneByte:
	push	si
	push	cx
	mov	al, dh
	mov	dl, 0FFh
	mov	cx, 4
TestPlane:
	ror	al, 1
	cbw
	xor	ah, [si]
	and	dl, ah
	add	si, bx
	loop	TestPlane
	pop	cx
	pop	si
	mov	es:[di], dl
	inc	si
	inc	di
	loop	FourPlaneByte
	lds	si, target
	mov	dx, 3
	; Repeat the first plane of the mask in the other three.
CopyPlanes:
	mov	cx, bx
	shr	cx, 1
	rep movsw
	dec	dx
	jne	CopyPlanes
MaskMade:
	mov	result, 0
	jmp	short CreateBitmapMaskExit
BadFormat:
	mov	result, -6
CreateBitmapMaskExit:
	mov	ax, result
	ret
fxCreateBitmapMask endp
	end
