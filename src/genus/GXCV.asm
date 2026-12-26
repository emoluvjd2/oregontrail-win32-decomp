; Create and destroy offscreen images.
;
; The memory type is 0 for conventional, 1 for expanded, 2 for disk and 3 for extended.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxDMMFunc:far
	extrn gxFarFree:far
	extrn gxFarMalloc:far
	extrn gxGetDispStruc:far
	extrn gxVirtualSize:far
	extrn gxXMMFunc:far

	.code
	public gxCreateVirtual
	public gxDestroyVirtual
	public gxSetVirtualHeader

; Fill in the 128-byte header for memory that already exists. The address is a handle
; for every type except conventional.
gxSetVirtualHeader proc far uses ds es si di, memoryType:word, header:dword, addressHigh:word, addressLow:word, display:word, imageWidth_:word, imageHeight_:word
	local	result:word
	LoadData
	mov	result, -24
	les	di, header
	mov	ax, display
	push	ax
	call	gxGetDispStruc
	jae	FillHeader
	mov	result, -999
	jmp	Finish
FillHeader:
	mov	ds, dx
	mov	si, ax
	mov	word ptr es:[di+imgSignature], IMAGE_SIGNATURE
	mov	byte ptr es:[di+imgVersion], 2
	mov	byte ptr es:[di+3], 2
	mov	ax, display
	mov	es:[di+imgMode], ax
	xor	ax, ax
	mov	es:[di+imgLeft], ax
	mov	es:[di+imgTop], ax
	mov	ax, imageWidth_
	mov	es:[di+imgWidth], ax
	dec	ax
	mov	es:[di+imgRight], ax
	mov	ax, imageHeight_
	mov	es:[di+imgHeight], ax
	dec	ax
	mov	es:[di+imgBottom], ax
	xor	ah, ah
	mov	al, [si+dispPlanes]
	mov	es:[di+imgPlanes], al
	mul	imageHeight_
	mov	es:[di+imgPlaneRows], ax
	mov	ax, [si+dispWidth]
	mov	es:[di+imgDisplayWidth], ax
	mov	ax, [si+dispHeight]
	mov	es:[di+imgDisplayHeight], ax
	xor	ah, ah
	mov	al, [si+dispBits]
StoreBits::
	mov	es:[di+imgBitsPerPixel], al
	mul	imageWidth_
	mov	bx, 8
	div	bx
	or	dx, dx
	je	EvenRowBytes
	inc	ax
EvenRowBytes:
	mov	es:[di+imgRowBytes], ax
	test	ax, 1
	je	LastByteMask
	inc	ax
LastByteMask:
	mov	es:[di+imgStride], ax
	mov	cl, dl
	xor	cl, 7
MakeMask::
	inc	cl
	and	cl, 7
	mov	ch, 0FFh
	shl	ch, cl
	mov	cl, ch
	not	ch
	mov	es:[di+imgEdgeMask], cx
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, memoryType
	mov	es:[di+imgMemoryType], ax
	cmp	ax, 0
	jne	CheckExpanded
	mov	bx, addressHigh
	mov	ax, addressLow
	jmp	StoreAddress
CheckExpanded:
	cmp	ax, 1
	jne	CheckExtended
	mov	dx, addressLow
	mov	es:[di+imgHandle], dx
	mov	ah, 4Ch
	int	67h
	or	ah, ah
	jne	ExpandedFailed
	mov	es:[di+imgPageCount], bx
	mov	word ptr es:[di+imgNextPage], 0
	mov	ah, 41h
	int	67h
	and	ax, 0FF00h
	je	StoreAddress
ExpandedFailed:
	mov	result, -22
	jmp	Finish
CheckExtended:
	cmp	ax, 3
	jne	CheckDisk
	mov	dx, addressLow
	mov	es:[di+imgHandle], dx
	mov	ah, 4Ch
	push	ax
	call	gxXMMFunc
	or	ax, ax
	jne	ExtendedFailed
	mov	es:[di+imgPageCount], bx
	mov	word ptr es:[di+imgNextPage], 0
	mov	ah, 41h
	push	ax
	call	gxXMMFunc
	or	ax, ax
	je	StoreAddress
ExtendedFailed:
	mov	result, -37
	jmp	short Finish
CheckDisk:
	cmp	ax, 2
	jne	Finish
	mov	dx, addressLow
	mov	es:[di+imgHandle], dx
	mov	ah, 4Ch
	push	ax
	call	gxDMMFunc
	or	ax, ax
	jne	DiskFailed
	mov	es:[di+imgPageCount], bx
	mov	word ptr es:[di+imgNextPage], 0
	mov	ah, 41h
	push	ax
	call	gxDMMFunc
	or	ax, ax
	je	StoreAddress
DiskFailed:
	mov	result, ax
	jmp	short Finish
StoreAddress:
	mov	es:[di+imgPixels+2], bx
	mov	es:[di+imgPixels], ax
	mov	ax, [si+dispPaletteType]
	mov	es:[di+imgPaletteType], ax
	xor	ax, ax
	mov	es:[di+imgPalette], ax
	mov	es:[di+imgPalette+2], ax
	mov	al, [si+15h]
	xor	ah, ah
	mov	es:[di+imgColorFormat], ax
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxSetVirtualHeader endp

; Allocate memory for an image and fill in its header.
gxCreateVirtual proc far uses ds es si di, memoryType:word, header:dword, display:word, imageWidth_:word, imageHeight_:word
	local	result:word
	local	pages:word
	local	unused:dword
	LoadData
	mov	result, -24
	les	di, header
	mov	ax, display
	push	ax
	mov	ax, imageWidth_
	push	ax
	mov	ax, imageHeight_
	push	ax
	call	gxVirtualSize
	or	dx, dx
	jge	CheckConventional
	mov	result, ax
	jmp	Finish
CheckConventional:
	mov	bx, memoryType
	cmp	bx, 0
	jne	CheckExpanded
	cmp	dx, 10h
	jae	NoConventional
	push	dx
	push	ax
	call	gxFarMalloc
	or	dx, dx
	je	NoConventional
	jmp	MakeHeader
NoConventional:
	mov	result, -26
	jmp	Finish
CheckExpanded:
	cmp	bx, 1
	jne	CheckExtended
	mov	bx, 4000h
	div	bx
	or	dx, dx
	je	AllocateExpanded
	inc	ax
AllocateExpanded:
	mov	pages, ax
	mov	ah, 42h
	int	67h
	or	ah, ah
	jne	ExpandedFailed
	cmp	bx, pages
	jb	NoExpanded
	mov	bx, pages
	mov	ah, 43h
	int	67h
	or	ah, ah
	jne	ExpandedFailed
	jmp	UseHandle
NoExpanded:
	mov	result, -23
	jmp	Finish
ExpandedFailed:
	mov	result, -22
	jmp	Finish
CheckExtended:
	cmp	bx, 3
	jne	CheckDisk
	mov	bx, 4000h
	div	bx
	or	dx, dx
	je	AllocateExtended
	inc	ax
AllocateExtended:
	mov	pages, ax
	mov	ah, 42h
	push	ax
	call	gxXMMFunc
	or	ah, ah
	jne	ExtendedFailed
	cmp	bx, pages
	jb	NoExtended
	mov	bx, pages
	mov	ah, 43h
	push	ax
	call	gxXMMFunc
	or	ah, ah
	jne	ExtendedFailed
	jmp	short UseHandle
NoExtended:
	mov	result, -38
	jmp	short Finish
ExtendedFailed:
	mov	result, -37
	jmp	short Finish
CheckDisk:
	cmp	bx, 2
	jne	Finish
	mov	bx, 4000h
	div	bx
	or	dx, dx
	je	AllocateDisk
	inc	ax
AllocateDisk:
	mov	pages, ax
	mov	ah, 42h
	push	ax
	call	gxDMMFunc
	or	ah, ah
	jne	DiskFailed
	cmp	bx, pages
	jb	NoDisk
	mov	bx, pages
	add	di, 36h
	mov	ah, 43h
	push	ax
	call	gxDMMFunc
	or	ah, ah
	jne	DiskFailed
	jmp	short UseHandle
NoDisk:
	mov	result, -31
	jmp	short Finish
DiskFailed:
	mov	result, -30
	jmp	short Finish
UseHandle:
	xor	ax, ax
	xchg	ax, dx
MakeHeader:
	mov	bx, memoryType
	push	bx
	mov	bx, word ptr header+2
	push	bx
	mov	bx, word ptr header
	push	bx
	push	dx
	push	ax
	mov	ax, display
	push	ax
	mov	ax, imageWidth_
	push	ax
	mov	ax, imageHeight_
	push	ax
	call	gxSetVirtualHeader
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxCreateVirtual endp

; Free the memory and fill the header with FFh.
gxDestroyVirtual proc far uses ds es si di, header:dword
	local	result:word
	LoadData
	mov	result, -24
	les	di, header
	cmp	word ptr es:[di+imgSignature], IMAGE_SIGNATURE
	je	FreeMemory
	mov	result, -28
	jmp	Finish
FreeMemory:
	mov	ax, es:[di+imgMemoryType]
	cmp	ax, 0
	jne	CheckExpanded
	push	word ptr es:[di+imgPixels+2]
	push	word ptr es:[di+imgPixels]
	call	gxFarFree
	or	ah, ah
	je	ClearHeader
	mov	result, -25
	jmp	short Finish
CheckExpanded:
	cmp	ax, 1
	jne	CheckExtended
	mov	dx, es:[di+imgHandle]
	mov	ah, 45h
	int	67h
	or	ah, ah
	je	ClearHeader
	mov	result, -22
	jmp	short Finish
CheckExtended:
	cmp	ax, 3
	jne	CheckDisk
	mov	dx, es:[di+imgHandle]
	mov	ah, 45h
	push	ax
	call	gxXMMFunc
	or	ah, ah
	je	ClearHeader
	mov	result, -37
	jmp	short Finish
CheckDisk:
	cmp	ax, 2
	jne	Finish
	mov	dx, es:[di+imgHandle]
	add	di, 36h
	mov	ah, 45h
	push	ax
	call	gxDMMFunc
	or	ah, ah
	je	ClearHeader
	mov	result, -30
	jmp	short Finish
ClearHeader:
	les	di, header
	mov	cx, 80h
	mov	al, 0FFh
	cld
	rep stosb
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxDestroyVirtual endp
	end
