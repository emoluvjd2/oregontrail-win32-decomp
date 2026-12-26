; Turn image positions into memory addresses.
;
; Images can be larger than 64 KB. Conventional memory moves on by changing the
; segment. The other types use a window of four 16 KB pages.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxDMMFunc:far
	extrn gxFarAvail:far
	extrn gxGetDispStruc:far
	extrn gxXMMFunc:far

	.code
	public gxBumpVirtual
	public gxMapVirtual
	public gxVirtualFree
	public gxVirtualSize

; Return the address of a pixel in DX:AX, or zero in DX and an error in AX.
gxMapVirtual proc far uses ds es si di, header:dword, column:word, row:word, access:word
	local	result:word
	local	offsetHigh:word
	local	offsetLow:word
	local	window:word
	LoadData
	les	di, header
	cmp	word ptr es:[di+imgSignature], IMAGE_SIGNATURE
	je	CheckColumn
	xor	dx, dx
	mov	ax, -1Ch
	jmp	MapDone
	cmp	word ptr es:[di+imgMemoryType], 3
	jbe	CheckColumn
	xor	dx, dx
	mov	ax, -18h
	jmp	MapDone
CheckColumn:
	mov	ax, es:[di+imgRight]
	cmp	column, ax
	ja	OutsideImage
	mov	ax, es:[di+imgBottom]
	cmp	row, ax
	jbe	FindOffset
OutsideImage:
	xor	dx, dx
	mov	ax, -1Bh
	jmp	MapDone
FindOffset:
	xor	ax, ax
	mov	al, es:[di+imgBitsPerPixel]
	mul	column
	mov	cl, 3
	shr	ax, cl
	push	ax
	xor	ax, ax
	mov	al, es:[di+imgPlanes]
	mul	word ptr es:[di+imgStride]
	mul	row
	pop	bx
	add	ax, bx
	adc	dx, 0
	mov	offsetHigh, dx
	mov	offsetLow, ax
	cmp	word ptr es:[di+imgMemoryType], 0
	jne	FindPage
	mov	bx, 10h
	div	bx
	xchg	ax, dx
	add	dx, es:[di+imgPixels+2]
	add	ax, es:[di+imgPixels]
	jae	ConventionalDone
	add	dx, 1000h
ConventionalDone:
	jmp	MapDone
FindPage::
	mov	bx, es:[di+imgFirstSlot]
	mov	window, bx
	shl	ax, 1
	rcl	dx, 1
	shl	ax, 1
	rcl	dx, 1
	mov	es:[di+imgNextPage], dx
	shr	ax, 1
	shr	ax, 1
	mov	offsetLow, ax
	mov	cx, es:[di+imgPageCount]
	sub	cx, es:[di+imgNextPage]
	ja	LimitPages
	xor	dx, dx
	mov	ax, 0FC19h
	jmp	MapDone
LimitPages:
	cmp	cx, es:[di+imgSlotCount]
	jbe	CheckExpanded
	mov	cx, es:[di+imgSlotCount]
CheckExpanded:
	cmp	word ptr es:[di+imgMemoryType], 1
	jne	CheckExtended
MapExpanded:
	mov	dx, es:[di+imgHandle]
	mov	bx, es:[di+imgNextPage]
	inc	word ptr es:[di+imgNextPage]
	mov	ax, window
	inc	window
	mov	ah, 44h
	int	67h
	or	ah, ah
	loope	MapExpanded
	je	WindowAddress
	xor	dx, dx
	mov	ax, -16h
	jmp	short MapDone
CheckExtended:
	cmp	word ptr es:[di+imgMemoryType], 3
	jne	MapDisk
MapExtended:
	mov	dx, es:[di+imgHandle]
	mov	bx, es:[di+imgNextPage]
	inc	word ptr es:[di+imgNextPage]
	mov	ax, window
	inc	window
	push	cx
	mov	cx, access
	mov	ah, 44h
	push	ax
	call	gxXMMFunc
	or	ah, ah
	pop	cx
	loope	MapExtended
	je	WindowAddress
	xor	dx, dx
	mov	ax, 0FFDBh
	jmp	short MapDone
MapDisk:
	mov	dx, es:[di+imgHandle]
	mov	bx, es:[di+imgNextPage]
	inc	word ptr es:[di+imgNextPage]
	mov	ax, window
	inc	window
	push	cx
	mov	cx, access
	mov	ah, 44h
	push	ax
	call	gxDMMFunc
	or	ah, ah
	pop	cx
	loope	MapDisk
	je	WindowAddress
	xor	dx, dx
	mov	result, -30
	jmp	short Finish
WindowAddress:
	mov	ax, 4000h
	mul	word ptr es:[di+imgFirstSlot]
	mov	cl, 4
	shr	ax, cl
	add	ax, es:[di+imgPixels+2]
	mov	dx, ax
	mov	ax, offsetLow
MapDone:
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxMapVirtual endp

; Move on to the next part of an image. DX:AX is its header. Carry clear means DS:SI
; is moving through it. Carry set means ES:DI is. On return, carry means an error.
savedBX	equ	<[bp-2]>
savedCX	equ	<[bp-4]>
savedDI	equ	<[bp-6]>
savedES	equ	<[bp-8]>
movingTarget	equ	<[bp-0Ah]>

gxBumpVirtual proc far
	push	bp
	mov	bp, sp
	push	bx
	push	cx
	push	di
	push	es
	mov	bx, 0
	jae	CheckConventional
	mov	bx, 1
CheckConventional:
	push	bx
	mov	es, dx
	mov	di, ax
	mov	ax, es:[di+imgMemoryType]
	cmp	ax, 0
	jne	BumpExpanded
	cmp	word ptr movingTarget, 0
	jne	NextTargetSegment
	mov	ax, ds
	add	ax, 1000h
	mov	ds, ax
	jmp	BumpSuccess
NextTargetSegment:
	add	word ptr savedES, 1000h
	jmp	BumpSuccess
BumpExpanded:
	cmp	ax, 1
	jne	BumpExtended
	mov	ax, es:[di+imgSlotCount]
	mov	bx, 4000h
	mul	bx
	cmp	word ptr movingTarget, 0
	jne	ExpandedTarget
	sub	si, ax
	jmp	short ExpandedPages
ExpandedTarget:
	sub	savedDI, ax
ExpandedPages:
	mov	cx, es:[di+imgPageCount]
	sub	cx, es:[di+imgNextPage]
	ja	ExpandedLimit
	mov	ax, 0FC19h
	jmp	BumpFailed
ExpandedLimit:
	mov	ax, es:[di+imgFirstSlot]
	dec	ax
	cmp	cx, es:[di+imgSlotCount]
	jbe	MapNextExpanded
	mov	cx, es:[di+imgSlotCount]
MapNextExpanded:
	mov	dx, es:[di+imgHandle]
	mov	bx, es:[di+imgNextPage]
	inc	word ptr es:[di+imgNextPage]
	inc	ax
	push	ax
	mov	ah, 44h
	int	67h
	or	ah, ah
	pop	ax
	loope	MapNextExpanded
	jne	BumpExpandedFailed
	jmp	BumpSuccess
BumpExpandedFailed:
	mov	ax, -16h
	jmp	BumpFailed
BumpExtended:
	cmp	ax, 3
	jne	BumpDisk
	mov	ax, es:[di+imgSlotCount]
	mov	bx, 4000h
	mul	bx
	cmp	word ptr movingTarget, 0
	jne	ExtendedTarget
	sub	si, ax
	jmp	short ExtendedPages
ExtendedTarget:
	sub	savedDI, ax
ExtendedPages:
	mov	cx, es:[di+imgPageCount]
	sub	cx, es:[di+imgNextPage]
	ja	ExtendedLimit
	mov	ax, 0FC19h
	jmp	BumpFailed
ExtendedLimit:
	mov	ax, es:[di+imgFirstSlot]
	dec	ax
	cmp	cx, es:[di+imgSlotCount]
	jbe	MapNextExtended
	mov	cx, es:[di+imgSlotCount]
MapNextExtended:
	mov	dx, es:[di+imgHandle]
	mov	bx, es:[di+imgNextPage]
	inc	word ptr es:[di+imgNextPage]
	inc	ax
	push	ax
	push	cx
	mov	cx, movingTarget
	mov	ah, 44h
	push	ax
	call	gxXMMFunc
	or	ah, ah
	pop	cx
	pop	ax
	loope	MapNextExtended
	je	BumpSuccess
	mov	ax, 0FFDBh
	jmp	short BumpExit
BumpDisk:
	cmp	ax, 2
	jne	BadMemoryType
	mov	ax, es:[di+imgSlotCount]
	mov	bx, 4000h
	mul	bx
	cmp	word ptr movingTarget, 0
	jne	DiskTarget
	sub	si, ax
	jmp	short DiskPages
DiskTarget:
	sub	savedDI, ax
DiskPages:
	mov	cx, es:[di+imgPageCount]
	sub	cx, es:[di+imgNextPage]
	ja	DiskLimit
	mov	ax, 0FC19h
	jmp	short BumpFailed
DiskLimit:
	mov	ax, es:[di+imgFirstSlot]
	dec	ax
	cmp	cx, es:[di+imgSlotCount]
	jbe	MapNextDisk
	mov	cx, es:[di+imgSlotCount]
MapNextDisk:
	mov	dx, es:[di+imgHandle]
	mov	bx, es:[di+imgNextPage]
	inc	word ptr es:[di+imgNextPage]
	inc	ax
	push	ax
	push	cx
	mov	cx, movingTarget
	mov	ah, 44h
	push	ax
	call	gxDMMFunc
	or	ah, ah
	pop	cx
	pop	ax
	loope	MapNextDisk
	je	BumpSuccess
	mov	ax, -1Eh
	jmp	short BumpFailed
BadMemoryType:
	mov	ax, -18h
BumpFailed:
	stc
	jmp	short BumpExit
BumpSuccess:
	clc
BumpExit:
	mov	es, savedES
	mov	di, savedDI
	mov	cx, savedCX
	mov	bx, savedBX
	mov	sp, bp
	pop	bp
	retf
gxBumpVirtual endp

; Return the bytes needed for an image in DX:AX.
gxVirtualSize proc far uses ds es si di, display:word, imageWidth_:word, imageHeight_:word
	local	result:word
	LoadData
	mov	ax, display
	push	ax
	call	gxGetDispStruc
	jae	RowBytes
	mov	ax, 0FC19h
	cwd
	jmp	short StoreSize
RowBytes:
	mov	di, ax
	mov	es, dx
	xor	ax, ax
	mov	al, es:[di+dispBits]
	mov	bx, imageWidth_
	mul	bx
	mov	bx, 8
	div	bx
	or	dx, dx
	je	EvenRowBytes
	inc	ax
EvenRowBytes:
	test	ax, 1
	je	TimesPlanes
	inc	ax
TimesPlanes:
	xor	bx, bx
	mov	bl, es:[di+dispPlanes]
	mul	bx
	mov	bx, imageHeight_
	mul	bx
StoreSize:
	mov	result, ax
	mov	ax, result
	ret
gxVirtualSize endp

; Return the free bytes of one memory type in DX:AX.
gxVirtualFree proc far uses ds es si di, memoryType:word
	local	result:word
	LoadData
	mov	ax, memoryType
	cmp	ax, 0
	jne	FreeExpanded
	call	gxFarAvail
	jmp	short StoreFree
FreeExpanded:
	cmp	ax, 1
	jne	FreeExtended
	mov	ah, 42h
	int	67h
	or	ah, ah
	jne	FreeExpandedFailed
	mov	ax, 4000h
	mul	bx
	jmp	short StoreFree
FreeExpandedFailed:
	mov	ax, -16h
	cwd
	jmp	short StoreFree
FreeExtended:
	cmp	ax, 3
	jne	FreeDisk
	mov	ah, 42h
	push	ax
	call	gxXMMFunc
	or	ah, ah
	jne	FreeExtendedFailed
	mov	ax, 4000h
	mul	bx
	jmp	short StoreFree
FreeExtendedFailed:
	mov	ax, 0FFDBh
	cwd
	jmp	short StoreFree
FreeDisk:
	cmp	ax, 2
	jne	FreeBadType
	mov	ah, 42h
	push	ax
	call	gxDMMFunc
	or	ah, ah
	jne	FreeDiskFailed
	mov	ax, 4000h
	mul	bx
	jmp	short StoreFree
FreeDiskFailed:
	mov	ax, -1Eh
	cwd
	jmp	short StoreFree
FreeBadType:
	mov	ax, -18h
	cwd
StoreFree:
	mov	result, ax
	mov	ax, result
	ret
gxVirtualFree endp
	end
