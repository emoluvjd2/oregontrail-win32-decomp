; Prepare an image for drawing with a transparent color.
;
; Images with 256 colors are drawn by skipping the pixels of the key color, so they need
; no mask and share the pixels of the source image. All others get a separate mask, a
; two-color image if the source has four planes.

	.model large, pascal
	include genus.inc

	extrn fxCreateMask:far
	extrn fxGetKeyColor:far
	extrn gxCreateVirtual:far
	extrn gxDestroyVirtual:far

	.code
	public fxCreateImage
	public fxDestroyImage
	public fxSetImageHeader

; Fill in "sprite" from an image and its mask, and record the current key color. The
; mask's header is copied. The source image is only pointed to, so its header must stay
; in place. Returns 0 or an error.
fxSetImageHeader proc far uses ds es si di, sprite:dword, source:dword, maskImage:dword
	local	result:word
	LoadData
	lds	si, source
	les	di, maskImage
	cmp	word ptr [si+imgSignature], IMAGE_SIGNATURE
	jne	BadSignature
	cmp	word ptr es:[di+imgSignature], IMAGE_SIGNATURE
	je	CompareFormat
BadSignature:
	mov	result, -28
	jmp	short SetImageHeaderExit
CompareFormat:
	mov	al, [si+imgBitsPerPixel]
	cmp	al, es:[di+imgBitsPerPixel]
	je	CompareSize
	mov	result, -6
	jmp	short SetImageHeaderExit
CompareSize:
	mov	ax, [si+imgWidth]
	cmp	ax, es:[di+imgWidth]
	jne	SizeMismatch
	mov	bx, [si+imgHeight]
	cmp	bx, es:[di+imgHeight]
	je	FillSprite
SizeMismatch:
	mov	result, -2003
	jmp	short SetImageHeaderExit
FillSprite:
	les	di, sprite
	mov	word ptr es:[di+fxiSignature], FXI_SIGNATURE
	mov	ax, ds
	mov	es:[di+fxiSource+2], ax
	mov	es:[di+fxiSource], si
	call	fxGetKeyColor
	mov	es:[di+fxiKeyColor], ax
	mov	word ptr es:[di+fxiShared], 0
	mov	ax, ds
	sub	ax, word ptr maskImage+2
	jne	CopyMaskHeader
	mov	ax, si
	sub	ax, word ptr maskImage
	jne	CopyMaskHeader
	mov	word ptr es:[di+fxiShared], 1
CopyMaskHeader:
	lds	si, maskImage
	add	di, fxiMask
	mov	cx, 80h
	cld
	rep movsb
	mov	result, 0
SetImageHeaderExit:
	mov	ax, result
	ret
fxSetImageHeader endp

; Make the mask and fill in "sprite". Unless the key color is 0, making the mask also
; clears the key-colored pixels in the source image. Returns 0 or an error.
fxCreateImage proc far uses ds es si di, sprite:dword, source:dword, memoryType:word
	local	result:word
	local	maskMade:word
	LoadData
	mov	maskMade, 0
	lds	si, source
	les	di, sprite
	add	di, fxiMask
	cmp	word ptr [si+imgSignature], IMAGE_SIGNATURE
	je	ChooseMask
	mov	result, -28
	jmp	short CreateImageExit
ChooseMask:
	mov	ax, [si+imgMode]
	cmp	byte ptr [si+imgPlanes], 4
	je	TwoColorMask
	cmp	byte ptr [si+imgBitsPerPixel], 8
	jne	MakeMask
	les	di, source
	jmp	short SetHeader
	; Mode 6 has one bit for each pixel. One plane is enough, because all four would be the
	; same.
TwoColorMask:
	mov	ax, 6
MakeMask:
	push	memoryType
	push	es
	push	di
	push	ax
	push	word ptr [si+imgWidth]
	push	word ptr [si+imgHeight]
	call	gxCreateVirtual
	or	ax, ax
	jne	CreateFailed
	mov	maskMade, 1
	push	ds
	push	si
	push	es
	push	di
	call	fxCreateMask
	or	ax, ax
	jne	CreateFailed
SetHeader:
	push	word ptr sprite+2
	push	word ptr sprite
	push	ds
	push	si
	push	es
	push	di
	call	fxSetImageHeader
	or	ax, ax
	jne	CreateFailed
	mov	result, ax
	jmp	short CreateImageExit
CreateFailed:
	mov	result, ax
	cmp	maskMade, 0
	je	CreateImageExit
	push	es
	push	di
	call	gxDestroyVirtual
CreateImageExit:
	mov	ax, result
	ret
fxCreateImage endp

; Free the mask, unless its pixels belong to the source image. The source image is kept.
; Fills "sprite" with 0FFh so it cannot be used by mistake. Returns 0 or an error.
fxDestroyImage proc far uses ds es si di, sprite:dword
	local	result:word
	local	unused:word
	LoadData
	mov	result, 0
	les	di, sprite
	cmp	word ptr es:[di+fxiSignature], FXI_SIGNATURE
	je	FreeMask
	mov	result, -28
	jmp	short DestroyImageExit
FreeMask:
	cmp	word ptr es:[di+fxiShared], 1
	je	WipeSprite
	push	es
	mov	ax, di
	add	ax, fxiMask
	push	ax
	call	gxDestroyVirtual
	or	ax, ax
	je	WipeSprite
	mov	result, ax
	jmp	short DestroyImageExit
WipeSprite:
	mov	cx, FXI_SIZE
	mov	al, 0FFh
	cld
	rep stosb
DestroyImageExit:
	mov	ax, result
	ret
fxDestroyImage endp
	end
