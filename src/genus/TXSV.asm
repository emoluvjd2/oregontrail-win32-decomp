; Send text to an offscreen image instead of the screen.
;
; First choose the image with txSetActiveVirtual, then turn it on with txSetVirtual.

	.model large, pascal
	include genus.inc
	.data
	extrn txStatus:word

	.code
	public txGetActiveVirtual
	public txGetVirtual
	public txSetActiveVirtual
	public txSetVirtual

; Return the address of the chosen image.
txGetActiveVirtual proc far uses ds es si di, imagePtr:dword
	local	result:word
	LoadData
	mov	si, offset txStatus
	les	di, imagePtr
	mov	ax, [si+statImage]
	mov	es:[di], ax
	mov	ax, [si+statImage+2]
	mov	es:[di+2], ax
	mov	result, 0
	mov	ax, result
	ret
txGetActiveVirtual endp

; Choose the image to draw into. Returns -28 if the address does not hold an image.
txSetActiveVirtual proc far uses ds es si di, image:dword
	local	result:word
	LoadData
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	lds	si, image
	cmp	word ptr [si+imgSignature], IMAGE_SIGNATURE
	je	FindKind
	mov	result, -28
	jmp	short SetActiveVirtualExit
	; Number the kinds of image 0 to 3 for 1, 2, 4 and 8 bits per pixel. See txVirts in txSD.
FindKind:
	mov	al, [si+imgPlanes]
	mov	bl, [si+imgBitsPerPixel]
	mul	bl
	cmp	ax, 2
	jbe	StoreKind
	shr	ax, 1
	cmp	ax, 4
	je	StoreKind
	inc	ax
StoreKind:
	dec	ax
	mov	es:[di+statKind], ax
	mov	ax, ds
	mov	es:[di+statImage+2], ax
	mov	es:[di+statImage], si
	mov	result, 0
SetActiveVirtualExit:
	mov	ax, result
	ret
txSetActiveVirtual endp

; Return 1 if text goes to the offscreen image, or 0 for the screen.
txGetVirtual proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset txStatus
	mov	ax, [si+statTarget]
	mov	result, ax
	mov	ax, result
	ret
txGetVirtual endp

; Pass 1 to draw into the chosen image and 0 to draw on the screen. Returns -28 if no image
; has been chosen. That happens even when turning the image off, although text then goes
; to the screen as asked.
txSetVirtual proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	si, offset txStatus
	mov	ax, enabled
	cmp	ax, 1
	je	CheckImage
	mov	word ptr [si+statTarget], 0
	mov	result, 0
CheckImage:
	les	di, dword ptr [si+statImage]
	cmp	word ptr es:[di+imgSignature], IMAGE_SIGNATURE
	je	StoreTarget
	mov	result, -28
	jmp	short SetVirtualExit
StoreTarget:
	mov	[si+statTarget], ax
	mov	result, 0
SetVirtualExit:
	mov	ax, result
	ret
txSetVirtual endp
	end
