; Set single pixels in an offscreen image.

	.model large, pascal
	include genus.inc
	extrn gxBumpVirtual:far
	extrn gxMapVirtual:far
	extrn txClipPoint:far
	.data
	extrn txStatus:word
	extrn txVirts:word

	.code
	public txPutPixel
	public txPutPixelV16
	public txPutPixelV2
	public txPutPixelV256
	public txPutPixelV4

; Set a pixel, if it is inside the clipping area. The routine for the kind of image is
; looked up in txVirts.
txPutPixel proc far uses ds es si di, x:word, y:word, color:word, operation:word
	local	result:word
	local	unused:word
	LoadData
	mov	si, offset txStatus
	mov	ax, x
	mov	bx, y
	cmp	word ptr [si+statClip], 1
	jne	CheckTarget
	call	txClipPoint
	jb	PutPixelExit
CheckTarget:
	mov	si, offset txStatus
	cmp	word ptr [si+statTarget], 1
	je	CallRoutine
	mov	result, -6
	jmp	short PutPixelExit
CallRoutine:
	mov	dx, [si+statKind]
	mov	si, offset txVirts
	push	ax
	push	bx
	push	color
	push	operation
	mov	ax, 8
	mul	dx
	add	si, ax
	call	dword ptr [si+4]
	mov	result, ax
PutPixelExit:
	mov	ax, result
	ret
txPutPixel endp

; Two colors.
txPutPixelV2 proc far uses ds es si di, x:word, y:word, color:word, operation:word
	local	result:word
	local	unused:word
	LoadData
	mov	si, offset txStatus
	push	word ptr [si+statImage+2]
	push	word ptr [si+statImage]
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	V2FindBit
	mov	result, ax
	jmp	short PutPixelV2Exit
V2FindBit:
	mov	es, dx
	mov	di, ax
	mov	cx, x
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	mov	al, byte ptr color
	and	al, 1
	shl	ax, cl
	mov	dx, operation
	cmp	dl, 0
	je	V2Replace
	cmp	dl, 3
	je	V2Xor
	cmp	dl, 1
	je	V2And
	test	al, al
	je	V2Done
	or	es:[di], al
	jmp	short V2Done
V2And:
	test	al, al
	jne	V2Done
	not	ah
	and	es:[di], ah
	jmp	short V2Done
V2Xor:
	test	al, al
	je	V2Done
	xor	es:[di], al
	jmp	short V2Done
V2Replace:
	not	ah
	and	es:[di], ah
	or	es:[di], al
V2Done:
	mov	result, 0
PutPixelV2Exit:
	mov	ax, result
	ret
txPutPixelV2 endp

; Four colors.
txPutPixelV4 proc far uses ds es si di, x:word, y:word, color:word, operation:word
	local	result:word
	local	unused:word
	LoadData
	mov	si, offset txStatus
	push	word ptr [si+statImage+2]
	push	word ptr [si+statImage]
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	V4FindBits
	mov	result, ax
	jmp	short PutPixelV4Exit
V4FindBits:
	mov	es, dx
	mov	di, ax
	mov	ah, 3
	mov	cx, x
	and	cl, ah
	xor	cl, ah
	shl	cl, 1
	mov	al, byte ptr color
	and	al, ah
	shl	ax, cl
	mov	dx, operation
	cmp	dl, 0
	je	V4Replace
	cmp	dl, 3
	je	V4Xor
	cmp	dl, 1
	je	V4And
	or	es:[di], al
	jmp	short V4Done
V4And:
	not	ah
	or	al, ah
	and	es:[di], al
	jmp	short V4Done
V4Xor:
	xor	es:[di], al
	jmp	short V4Done
V4Replace:
	not	ah
	and	es:[di], ah
	or	es:[di], al
V4Done:
	mov	result, 0
PutPixelV4Exit:
	mov	ax, result
	ret
txPutPixelV4 endp

; Sixteen colors, in four planes.
txPutPixelV16 proc far uses ds es si di, x:word, y:word, color:word, operation:word
	local	result:word
	local	imageOff:word
	LoadData
	mov	si, offset txStatus
	push	word ptr [si+statImage+2]
	push	word ptr [si+statImage]
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	V16FindBit
	mov	result, ax
	jmp	PutPixelV16Exit
V16FindBit:
	mov	es, dx
	mov	di, ax
	mov	cx, x
	and	cl, 7
	xor	cl, 7
	mov	dx, operation
	lds	si, dword ptr [si+statImage]
	mov	imageOff, si
	mov	si, [si+imgStride]
	mov	ah, 1
	mov	al, byte ptr color
	and	al, 1
	shl	ax, cl
	cmp	dl, 0
	jne	V16NotReplace
	jmp	V16Replace
V16NotReplace:
	cmp	dl, 3
	jne	V16NotXor
	jmp	short V16Xor
V16NotXor:
	cmp	dl, 1
	je	V16And
	test	al, al
	jne	V16Or
	jmp	V16Done
V16Or:
	mov	bh, 4
	mov	bl, byte ptr color
V16OrPlane:
	or	es:[di], al
	dec	bh
	je	V16OrDone
	shr	bl, 1
	mov	al, bl
	and	al, 1
	shl	al, cl
	add	di, si
	jae	V16OrPlane
	push	ax
	mov	ax, imageOff
	mov	dx, ds
	stc
	call	gxBumpVirtual
	pop	ax
	jmp	short V16OrPlane
V16OrDone:
	jmp	V16Done
V16And:
	cmp	al, 0Fh
	jne	V16AndPlanes
	jmp	V16Done
V16AndPlanes:
	mov	bh, 4
	mov	bl, byte ptr color
	; AL has only one bit set, so this also clears the other seven pixels in the byte.
	; We keep the bug to match the original.
V16AndPlane:
	and	es:[di], al
	dec	bh
	je	V16AndDone
	shr	bl, 1
	mov	al, bl
	and	al, 1
	shl	al, cl
	add	di, si
	jae	V16AndPlane
	push	ax
	mov	ax, imageOff
	mov	dx, ds
	stc
	call	gxBumpVirtual
	pop	ax
	jmp	short V16AndPlane
V16AndDone:
	jmp	short V16Done
V16Xor:
	test	al, al
	jne	V16XorPlanes
	jmp	short V16Done
V16XorPlanes:
	mov	bh, 4
	mov	bl, byte ptr color
V16XorPlane:
	xor	es:[di], al
	dec	bh
	je	V16XorDone
	shr	bl, 1
	mov	al, bl
	and	al, 1
	shl	al, cl
	add	di, si
	jae	V16XorPlane
	push	ax
	mov	ax, imageOff
	mov	dx, ds
	stc
	call	gxBumpVirtual
	pop	ax
	jmp	short V16XorPlane
V16XorDone:
	jmp	short V16Done
V16Replace:
	not	ah
	mov	bh, 4
	mov	bl, byte ptr color
V16ReplacePlane:
	and	es:[di], ah
	or	es:[di], al
	dec	bh
	je	V16Done
	shr	bl, 1
	mov	al, bl
	and	al, 1
	shl	al, cl
	add	di, si
	jae	V16ReplacePlane
	push	ax
	mov	ax, imageOff
	mov	dx, ds
	stc
	call	gxBumpVirtual
	pop	ax
	jmp	short V16ReplacePlane
V16Done:
	mov	result, 0
PutPixelV16Exit:
	mov	ax, result
	ret
txPutPixelV16 endp

; 256 colors.
txPutPixelV256 proc far uses ds es si di, x:word, y:word, color:word, operation:word
	local	result:word
	local	unused:word
	LoadData
	mov	si, offset txStatus
	push	word ptr [si+statImage+2]
	push	word ptr [si+statImage]
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	V256Choose
	mov	result, ax
	jmp	short PutPixelV256Exit
V256Choose:
	mov	es, dx
	mov	di, ax
	mov	al, byte ptr color
	mov	dx, operation
	cmp	dl, 0
	je	V256Replace
	cmp	dl, 3
	je	V256Xor
	cmp	dl, 1
	je	V256And
	or	es:[di], al
	jmp	short V256Done
V256And:
	and	es:[di], al
	jmp	short V256Done
V256Xor:
	xor	es:[di], al
	jmp	short V256Done
V256Replace:
	mov	es:[di], al
V256Done:
	mov	result, 0
PutPixelV256Exit:
	mov	ax, result
	ret
txPutPixelV256 endp
	end
