; Decode a PCX picture from memory into an offscreen image.
;
; If the shared file buffer in gxSB is attached to a file, the picture can be longer than the
; buffer and gxFillBuffer reads the rest.

	.model large, pascal
	include genus.inc
	extrn gxBumpVirtual:far
	extrn gxFillBuffer:far
	extrn gxMapVirtual:far

	.code
	public pcxBufferVirtual

; Returns zero or a negative error. The picture may have fewer planes than the image, but not
; more, and must have the same bits per pixel. x is rounded down to a whole byte.
pcxBufferVirtual proc far uses ds es si di, buffer:dword, bufferSize:word, image:dword, x:word, y:word
	local	result:word
	local	bufferStart:word
	local	bufferEnd:word
	local	filePlanes:word
	local	lineBytes:word
	local	copyBytes:word
	local	rowsLeft:word
	local	unused[6]:byte
	local	edgeMasks:word
	local	unused2:word
	local	targetSkip:word
	local	missingPlanes:word
	local	target:dword
	LoadData
	lds	si, buffer
	les	di, image
	mov	al, [si]
	cmp	al, 0Ah
	je	CheckPlanes
	mov	result, -3000
	jmp	BufferVirtualExit
CheckPlanes:
	mov	al, [si+pcxPlanes]
	cmp	al, es:[di+imgPlanes]
	jbe	CheckBits
	mov	result, -6
	jmp	BufferVirtualExit
CheckBits:
	mov	al, [si+pcxBitsPerPixel]
	cmp	al, es:[di+imgBitsPerPixel]
	je	MapImage
	mov	result, -6
	jmp	BufferVirtualExit
MapImage:
	push	es
	push	di
	mov	ax, x
	push	ax
	mov	ax, y
	push	ax
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	ClipRight
	mov	result, ax
	jmp	BufferVirtualExit
ClipRight:
	mov	word ptr target+2, dx
	mov	word ptr target, ax
	mov	bufferStart, si
	mov	ax, bufferSize
	add	ax, bufferStart
	dec	ax
	mov	bufferEnd, ax
	mov	al, [si+pcxPlanes]
	xor	ah, ah
	mov	filePlanes, ax
	mov	al, es:[di+imgPlanes]
	sub	al, [si+pcxPlanes]
	xor	ah, ah
	mov	missingPlanes, ax
	mov	ax, [si+pcxBytesPerLine]
	mov	lineBytes, ax
	mov	ax, [si+pcxRight]
	sub	ax, [si+pcxLeft]
	inc	ax
	mov	bx, x
	add	bx, ax
	dec	bx
	cmp	bx, es:[di+imgRight]
	jbe	FindCopyBytes
	mov	ax, es:[di+imgRight]
	sub	ax, x
	inc	ax
FindCopyBytes:
	mov	bl, [si+pcxBitsPerPixel]
	xor	bh, bh
	mul	bx
	mov	bx, 8
	div	bx
	or	dx, dx
	je	FindEdgeMasks
	inc	ax
FindEdgeMasks:
	mov	copyBytes, ax
	; DX holds the bits used in the last byte, or zero for all. The low byte of edgeMasks
	; selects those bits and the high byte the others.
	mov	cl, dl
	xor	cl, 7
	inc	cl
	and	cl, 7
	mov	ch, 0FFh
	shl	ch, cl
	mov	cl, ch
	not	ch
	mov	edgeMasks, cx
	mov	ax, [si+pcxBottom]
	sub	ax, [si+pcxTop]
	inc	ax
	mov	bx, y
	add	bx, ax
	dec	bx
	cmp	bx, es:[di+imgBottom]
	jbe	StartDecoding
	mov	ax, es:[di+imgBottom]
	sub	ax, y
	inc	ax
StartDecoding:
	mov	rowsLeft, ax
	mov	ax, es:[di+imgStride]
	sub	ax, copyBytes
	mov	targetSkip, ax
	xor	bx, bx
	mov	dx, filePlanes
	add	si, PCX_HEADER_SIZE
	les	di, target
	cld
	; A byte with its top two bits set is a run. The low six bits are the count and the next
	; byte is the value. Any other byte stands for itself.
NextCode:
	mov	cx, 1
	lodsb
	mov	ah, al
	and	ah, 0C0h
	cmp	ah, 0C0h
	jne	NextByte
	mov	cl, al
	sub	cl, 0C0h
	lodsb
	or	cx, cx
	je	NextCode
	; BX counts bytes in the line, DX planes left in the row and CX bytes left in the run.
	; The bytes past copyBytes are clipped or padding.
NextByte:
	inc	bx
	cmp	bx, copyBytes
	jb	StoreWhole
	ja	CheckLineEnd
	push	cx
	mov	cx, edgeMasks
	and	es:[di], ch
	and	cl, al
	or	es:[di], cl
	inc	di
	pop	cx
	jmp	short CheckWrap
StoreWhole:
	stosb
	; The offset is back at zero, so move to the next part of the image. Failing on the last
	; row does no harm because nothing follows it.
CheckWrap:
	or	di, di
	jne	CheckLineEnd
	push	ax
	push	dx
	mov	dx, word ptr image+2
	mov	ax, word ptr image
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	dx
	pop	ax
	jae	CheckLineEnd
	cmp	rowsLeft, 1
	je	CheckLineEnd
	jmp	BufferVirtualExit
CheckLineEnd:
	cmp	bx, lineBytes
	jge	LineEnd
	jmp	RunNext
LineEnd:
	xor	bx, bx
	add	di, targetSkip
	jae	NextPlane
	push	ax
	push	dx
	mov	dx, word ptr image+2
	mov	ax, word ptr image
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	dx
	pop	ax
	jae	NextPlane
	cmp	rowsLeft, 1
	je	NextPlane
	jmp	BufferVirtualExit
NextPlane:
	dec	dx
	or	dx, dx
	jne	RunNext
	mov	dx, filePlanes
	; Clear the planes that the picture does not have, so a 3-plane picture works in a
	; 4-plane image.
	cmp	missingPlanes, 0
	je	RowDone
	push	dx
	push	cx
	push	ax
	mov	dx, missingPlanes
ClearPlane:
	mov	cx, copyBytes
	mov	ax, edgeMasks
	xor	al, al
ClearByte:
	cmp	cx, 1
	je	ClearEdge
	stosb
	jmp	short ClearCheckWrap
ClearEdge:
	and	es:[di], ah
	inc	di
ClearCheckWrap:
	or	di, di
	jne	ClearNext
	push	ax
	push	dx
	mov	dx, word ptr image+2
	mov	ax, word ptr image
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	dx
	pop	ax
	jae	ClearNext
	cmp	rowsLeft, 1
	je	ClearNext
	jmp	short ClearFailed
ClearNext:
	loop	ClearByte
	add	di, targetSkip
	jae	ClearPlaneDone
	push	dx
	mov	dx, word ptr image+2
	mov	ax, word ptr image
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	dx
	jae	ClearPlaneDone
	cmp	rowsLeft, 1
	je	ClearPlaneDone
ClearFailed:
	pop	ax
	pop	cx
	pop	dx
	jmp	short BufferVirtualExit
ClearPlaneDone:
	dec	dx
	jne	ClearPlane
	pop	ax
	pop	cx
	pop	dx
RowDone:
	dec	rowsLeft
	je	ReadSuccess
RunNext:
	dec	cx
	je	CheckBuffer
	jmp	NextByte
	; Refill between codes when the buffer is used up. SI is the first unread byte.
CheckBuffer:
	cmp	si, bufferEnd
	jb	GoToNextCode
	push	si
	call	gxFillBuffer
	mov	si, ax
	jae	GoToNextCode
	mov	result, -3
	jmp	short BufferVirtualExit
GoToNextCode:
	jmp	NextCode
ReadSuccess:
	mov	result, 0
BufferVirtualExit:
	mov	ax, result
	ret
pcxBufferVirtual endp
	end
