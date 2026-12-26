; Draw an image with a transparent color into another image.
;
; The mask has ones where the image is transparent. AND with the mask keeps the
; background there and clears the rest. The key color was already cleared in the image,
; so XOR then adds its other pixels. Images with 256 colors have no mask. Their pixels
; are copied one at a time, skipping the key color.
;
; fxImageVirtual clips the image, works out how the pixels line up and jumps to the
; routine for the color format.

	.model large, pascal
	include genus.inc

	extrn gxBumpVirtual:far
	extrn gxGetBuffer:far
	extrn gxMapVirtual:far
	extrn gxVirtualVirtual:far
	.data
	extrn fxIVInit:word

; The routine for each color format: 2, 4, 16 and 256 colors. See InstallDrivers.
drivers		dw	4 dup (-1)

	.code
	public fxImageVirtual

; Draw "sprite" on "target" with its top left corner at x,y, which can be negative. The
; two must have the same pixel format and can be in different kinds of memory. Returns 0
; or an error. An image that is entirely outside the target draws nothing and returns 0.
fxImageVirtual proc far uses ds es si di, sprite:dword, target:dword, x:word, y:word
	local	result:word
	local	colorFormat:word
	local	keyColor:word
	local	maskHeader:dword
	local	bitsPerPixel:word
	local	columns:word
	local	rowBits:word
	local	rows:word
	local	rowsLeft:word
	local	sourceBytes:word
	local	targetBytes:word
	local	sourceSkip:dword
	local	targetSkip:word
	local	planes[6]:byte
	local	edgeMasks[6]:byte
	local	bitShift:word
	local	firstBits:word
	local	firstReads:word
	local	middleBytes:word
	local	lastRead:word
	local	sourceBankEnd:word
	local	targetBankEnd:word
	local	x1:word
	local	y1:word
	local	x2:word
	local	y2:word
	local	buffer[8]:byte
	local	bufferSize:word
	LoadData
	mov	sourceBankEnd, 0
	mov	targetBankEnd, 0
	cmp	byte ptr fxIVInit, 1
	je	CheckSprite
	call	InstallDrivers
CheckSprite:
	lds	si, sprite
	cmp	word ptr [si+fxiSignature], FXI_SIGNATURE
	je	FindHeaders
	mov	result, -2004
	jmp	ImageVirtualExit
FindHeaders:
	mov	ax, [si+fxiKeyColor]
	mov	keyColor, ax
	mov	dx, ds
	mov	ax, si
	add	ax, fxiMask
	mov	word ptr maskHeader+2, dx
	mov	word ptr maskHeader, ax
	lds	si, dword ptr [si+fxiSource]
	les	di, target
	mov	al, [si+imgPlanes]
	xor	ah, ah
	mov	word ptr planes, ax
	cmp	al, es:[di+imgPlanes]
	je	CheckBits
	mov	result, -6
	jmp	ImageVirtualExit
CheckBits:
	mov	bl, [si+imgBitsPerPixel]
	xor	bh, bh
	mov	bitsPerPixel, bx
	cmp	bl, es:[di+imgBitsPerPixel]
	je	ClipLeft
	mov	result, -6
	jmp	ImageVirtualExit
ClipLeft:
	mov	x1, 0
	mov	ax, x
	or	ax, ax
	jge	CheckLeft
	neg	ax
	mov	x1, ax
	xor	ax, ax
	mov	x, ax
CheckLeft:
	cmp	ax, es:[di+imgRight]
	jbe	CheckSourceX
	mov	result, 0
	jmp	ImageVirtualExit
CheckSourceX:
	mov	ax, [si+imgRight]
	cmp	x1, ax
	jbe	FindWidth
	mov	result, 0
	jmp	ImageVirtualExit
FindWidth:
	sub	ax, x1
	inc	ax
	mov	bx, es:[di+imgRight]
	sub	bx, x
	inc	bx
	cmp	ax, bx
	jbe	CountBits
	mov	ax, bx
CountBits:
	mov	columns, ax
	mov	bx, x1
	add	bx, ax
	dec	bx
	mov	x2, bx
	mul	bitsPerPixel
	mov	rowBits, ax
	mov	bx, 8
	div	bx
	or	dx, dx
	je	StoreRowBytes
	inc	ax
StoreRowBytes:
	mov	sourceBytes, ax
	mov	targetBytes, ax
	mov	y1, 0
	mov	ax, y
	or	ax, ax
	jge	CheckTop
	neg	ax
	mov	y1, ax
	xor	ax, ax
	mov	y, ax
CheckTop:
	cmp	ax, es:[di+imgBottom]
	jbe	CheckSourceY
	mov	result, 0
	jmp	ImageVirtualExit
CheckSourceY:
	mov	ax, [si+imgBottom]
	cmp	y1, ax
	jbe	FindHeight
	mov	result, 0
	jmp	ImageVirtualExit
FindHeight:
	sub	ax, y1
	inc	ax
	mov	bx, es:[di+imgBottom]
	sub	bx, y
	inc	bx
	cmp	ax, bx
	jbe	CountRows
	mov	ax, bx
CountRows:
	mov	rows, ax
	mov	bx, y1
	add	bx, ax
	dec	bx
	mov	y2, bx
	mul	word ptr planes
	mov	rowsLeft, ax
	mov	ax, [si+imgColorFormat]
	mov	colorFormat, ax
	cmp	ax, 2
	jae	ShareWindow
	jmp	Dispatch
	; Two images in the same kind of memory get two pages of the window each.
ShareWindow:
	lds	si, maskHeader
	mov	ax, [si+imgMemoryType]
	cmp	ax, es:[di+imgMemoryType]
	jne	FindMasks
	cmp	ax, 0
	je	FindMasks
	mov	bx, 8000h
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 2
	mov	sourceBankEnd, bx
	mov	word ptr es:[di+imgFirstSlot], 2
	mov	word ptr es:[di+imgSlotCount], 2
	mov	targetBankEnd, bx
FindMasks:
	mov	word ptr edgeMasks, 0FFh
	mov	bitShift, 0
	cmp	byte ptr bitsPerPixel, 8
	jne	CheckBuffer
	jmp	FindSkips
CheckBuffer:
	push	ss
	lea	ax, buffer
	push	ax
	push	ss
	lea	ax, bufferSize
	push	ax
	call	gxGetBuffer
	mov	ax, bufferSize
	cmp	ax, sourceBytes
	jae	FirstMask
	mov	result, -2
	jmp	PlanarExit
FirstMask:
	mov	ax, x
	mul	bitsPerPixel
	mov	cx, ax
	and	cx, 7
	mov	bx, 8
	sub	bx, cx
	mov	firstBits, bx
	mov	dl, 0FFh
	shr	dl, cl
	mov	edgeMasks, dl
	add	ax, rowBits
	mov	cx, ax
	and	cx, 7
	mov	dh, 0FFh
	shr	dh, cl
	not	dh
	mov	edgeMasks+1, dh
	cmp	bx, rowBits
	jl	FindShift
	mov	bx, rowBits
	mov	firstBits, bx
	or	dh, dh
	je	FindShift
	and	edgeMasks, dh
	mov	edgeMasks+1, 0
FindShift:
	mov	ax, x
	sub	ax, x1
	mul	bitsPerPixel
	and	ax, 7
	mov	bitShift, ax
	mov	firstReads, 1
	mov	ax, x1
	mul	bitsPerPixel
	and	ax, 7
	mov	bx, ax
	mov	ax, x
	mul	bitsPerPixel
	and	ax, 7
	cmp	bx, ax
	jle	CountMiddle
	inc	firstReads
CountMiddle:
	mov	ax, rowBits
	sub	ax, firstBits
	mov	bx, 8
	xor	dx, dx
	div	bx
	mov	middleBytes, ax
	or	dx, dx
	jne	CheckLastRead
	mov	edgeMasks+1, 0
CheckLastRead:
	mov	lastRead, 0
	cmp	dx, bitShift
	jbe	CountReads
	inc	lastRead
CountReads:
	mov	ax, firstReads
	add	ax, middleBytes
	add	ax, lastRead
	mov	sourceBytes, ax
	mov	ax, middleBytes
	inc	ax
	cmp	edgeMasks+1, 0
	je	CountWrites
	inc	ax
CountWrites:
	mov	targetBytes, ax
FindSkips:
	mov	ax, [si+imgStride]
	sub	ax, sourceBytes
	mov	word ptr sourceSkip, ax
	mov	ax, es:[di+imgStride]
	sub	ax, targetBytes
	mov	targetSkip, ax
	push	ds
	push	si
	push	x1
	push	y1
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	mov	ds, dx
	mov	si, ax
	or	dx, dx
	jne	MapTarget
	mov	result, ax
	jmp	short ResetWindows
MapTarget:
	push	es
	push	di
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	mov	es, dx
	mov	di, ax
	or	dx, dx
	jne	Dispatch
	mov	result, ax
	jmp	short ResetWindows
	; With 2 or 4 colors, gxVirtualVirtual lines up the pixels and maps the images, so the
	; code above was skipped.
Dispatch:
	cld
	mov	bx, colorFormat
	shl	bx, 1
	push	ds
	LoadData
	add	bx, offset drivers
	mov	bx, [bx]
	pop	ds
	jmp	bx
ResetWindows:
	lds	si, maskHeader
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, target
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
ImageVirtualExit:
	mov	ax, result
	ret
fxImageVirtual endp

; Fill in the "drivers" table. Runs once. The routines themselves follow. They are
; reached from fxImageVirtual by a jump, so BP still points at its variables. These are
; names for the ones they use. The name of this routine is ours.
spritePtr	equ	<[bp+0Eh]>
targetSeg	equ	<[bp+0Ch]>
targetOff	equ	<[bp+0Ah]>
targetX	equ	<[bp+8]>
targetY	equ	<[bp+6]>
status	equ	<[bp-2]>
skipColor	equ	<[bp-6]>
maskHeaderSeg	equ	<[bp-8]>
maskHeaderOff	equ	<[bp-0Ah]>
rowCount	equ	<[bp-14h]>
maskBytes	equ	<[bp-16h]>
maskSkip	equ	<[bp-1Ch]>
rowSkip	equ	<[bp-1Eh]>
planeNumber	equ	<[bp-22h]>
maskLastFit	equ	<[bp-26h]>
lastEdge	equ	<[bp-29h]>
firstEdge	equ	<[bp-2Ah]>
shiftCount	equ	<[bp-2Ch]>
firstReadCount	equ	<[bp-30h]>
middleCount	equ	<[bp-32h]>
readsLast	equ	<[bp-34h]>
maskBankEnd	equ	<[bp-36h]>
destBankEnd	equ	<[bp-38h]>
sourceLeft	equ	<[bp-3Ah]>
sourceTop	equ	<[bp-3Ch]>
sourceRight	equ	<[bp-3Eh]>
sourceBottom	equ	<[bp-40h]>
maskSeg	equ	<[bp-42h]>
maskOff	equ	<[bp-44h]>
rowBuffer	equ	<[bp-48h]>

InstallDrivers proc far
	mov	bx, offset drivers
	mov	word ptr [bx], offset DrawPacked
	add	bx, 2
	mov	word ptr [bx], offset DrawPacked
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawBytes
	add	bx, 2
	mov	byte ptr fxIVInit, 1
	retf
	; Add the visible pixels of the image. Both kinds with a mask end here.
XorImage:
	lds	si, dword ptr spritePtr
	lds	si, dword ptr [si+fxiSource]
	push	ds
	push	si
	push	word ptr sourceLeft
	push	word ptr sourceTop
	push	word ptr sourceRight
	push	word ptr sourceBottom
	push	word ptr targetSeg
	push	word ptr targetOff
	push	word ptr targetX
	push	word ptr targetY
	mov	ax, 3
	push	ax
	call	gxVirtualVirtual
	mov	status, ax
	mov	ax, status
	LeaveDriver 0Ch
	; CGA and other images with one plane. gxVirtualVirtual can apply the mask, because it
	; has the same format as the image.
DrawPacked:
	push	word ptr maskHeaderSeg
	push	word ptr maskHeaderOff
	push	word ptr sourceLeft
	push	word ptr sourceTop
	push	word ptr sourceRight
	push	word ptr sourceBottom
	push	word ptr targetSeg
	push	word ptr targetOff
	push	word ptr targetX
	push	word ptr targetY
	mov	ax, 1
	push	ax
	call	gxVirtualVirtual
	or	ax, ax
	je	PackedXor
	mov	status, ax
	jmp	short PackedExit
PackedXor:
	jmp	short XorImage
PackedExit:
	mov	ax, status
	LeaveDriver 0Ch
	; 16 colors. The mask has one plane and the target four, so copy each row of the mask to
	; the shared buffer and use it four times.
DrawPlanar:
	mov	ax, ds
	mov	maskSeg, ax
	mov	maskOff, si
	mov	ax, maskBankEnd
	sub	ax, maskBytes
	mov	maskLastFit, ax
	mov	byte ptr planeNumber, 0
PlanarRow:
	cmp	byte ptr planeNumber, 0
	jne	PlanarMask
	push	es
	push	di
	les	di, dword ptr rowBuffer
	lds	si, dword ptr maskOff
	mov	cx, maskBytes
	cmp	si, maskLastFit
	jbe	CopyMaskRest
	; The row crosses into the next bank, so copy it in two parts.
	mov	bx, maskBankEnd
	sub	bx, si
	sub	cx, bx
	xchg	cx, bx
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
	mov	cx, bx
	mov	dx, maskHeaderSeg
	mov	ax, maskHeaderOff
	clc
	call	gxBumpVirtual
	jae	CopyMaskRest
	pop	di
	pop	es
	mov	status, ax
	jmp	PlanarExit
	; Remember where the mask continues, because SI is about to point at the buffer.
CopyMaskRest:
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
	mov	ax, ds
	mov	maskSeg, ax
	mov	maskOff, si
	pop	di
	pop	es
PlanarMask:
	lds	si, dword ptr rowBuffer
	mov	cx, shiftCount
	cmp	byte ptr firstReadCount, 1
	je	PlanarFirst
	lodsb
	mov	ah, al
PlanarFirst:
	lodsb
	mov	ch, al
	ror	ax, cl
	mov	bl, firstEdge
	and	al, bl
	not	bl
	or	al, bl
	and	es:[di], al
	inc	di
	mov	bx, middleCount
	or	bx, bx
	je	PlanarLast
PlanarMiddleByte:
	cmp	di, destBankEnd
	jne	PlanarMiddleShift
	mov	dx, targetSeg
	mov	ax, targetOff
	stc
	call	gxBumpVirtual
	jae	PlanarMiddleShift
	mov	status, ax
	jmp	PlanarExit
PlanarMiddleShift:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	and	es:[di], al
	inc	di
	dec	bx
	jne	PlanarMiddleByte
PlanarLast:
	mov	bh, lastEdge
	or	bh, bh
	je	PlanarPlaneDone
	cmp	di, destBankEnd
	jne	PlanarReadLast
	mov	dx, targetSeg
	mov	ax, targetOff
	stc
	call	gxBumpVirtual
	jae	PlanarReadLast
	mov	status, ax
	jmp	PlanarExit
PlanarReadLast:
	cmp	byte ptr readsLast, 0
	je	PlanarStoreLast
	lodsb
PlanarStoreLast:
	mov	ah, ch
	ror	ax, cl
	mov	dx, bx
	not	dx
	and	al, bh
	or	al, dh
	and	es:[di], al
	inc	di
PlanarPlaneDone:
	dec	word ptr rowCount
	jne	PlanarEndTarget
	jmp	PlanarSuccess
PlanarEndTarget:
	cmp	di, destBankEnd
	jne	PlanarSkipTarget
	mov	dx, targetSeg
	mov	ax, targetOff
	stc
	call	gxBumpVirtual
	jae	PlanarSkipTarget
	mov	status, ax
	jmp	PlanarExit
PlanarSkipTarget:
	add	di, rowSkip
	jb	PlanarBumpTarget
	cmp	word ptr destBankEnd, 0
	je	PlanarNextPlane
	cmp	di, destBankEnd
	jb	PlanarNextPlane
PlanarBumpTarget:
	mov	dx, targetSeg
	mov	ax, targetOff
	stc
	call	gxBumpVirtual
	jae	PlanarNextPlane
	mov	status, ax
	jmp	short PlanarExit
PlanarNextPlane:
	inc	byte ptr planeNumber
	cmp	byte ptr planeNumber, 3
	jbe	PlanarLoop
	mov	byte ptr planeNumber, 0
	lds	si, dword ptr maskOff
	cmp	si, maskBankEnd
	jne	PlanarSkipMask
	mov	dx, maskHeaderSeg
	mov	ax, maskHeaderOff
	clc
	call	gxBumpVirtual
	jae	PlanarSkipMask
	mov	status, ax
	jmp	short PlanarExit
PlanarSkipMask:
	add	si, maskSkip
	jb	PlanarBumpMask
	cmp	word ptr maskBankEnd, 0
	je	PlanarSaveMask
	cmp	si, maskBankEnd
	jb	PlanarSaveMask
PlanarBumpMask:
	mov	dx, maskHeaderSeg
	mov	ax, maskHeaderOff
	clc
	call	gxBumpVirtual
	jae	PlanarSaveMask
	mov	status, ax
	jmp	short PlanarExit
PlanarSaveMask:
	mov	ax, ds
	mov	maskSeg, ax
	mov	maskOff, si
PlanarLoop:
	jmp	PlanarRow
PlanarSuccess:
	lds	si, dword ptr maskHeaderOff
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, dword ptr targetOff
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	FarJump	XorImage
PlanarExit:
	lds	si, dword ptr maskHeaderOff
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, dword ptr targetOff
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, status
	LeaveDriver 0Ch
	; 256 colors. Each pixel is one byte. The mask header refers to the pixels of the image
	; itself.
DrawBytes:
	mov	bx, rowCount
BytesRow:
	mov	ah, skipColor
	mov	cx, maskBytes
	jmp	short BytesCopy
BytesCheckSource:
	cmp	si, maskBankEnd
	jne	BytesCheckTarget
	push	ax
	mov	dx, maskHeaderSeg
	mov	ax, maskHeaderOff
	clc
	call	gxBumpVirtual
	mov	status, ax
	pop	ax
	jae	BytesCheckTarget
	jmp	BytesExit
BytesCheckTarget:
	cmp	di, destBankEnd
	jne	BytesCopy
	push	ax
	mov	dx, targetSeg
	mov	ax, targetOff
	stc
	call	gxBumpVirtual
	mov	status, ax
	pop	ax
	jae	BytesCopy
	jmp	BytesExit
BytesCopy:
	lodsb
	cmp	al, ah
	je	BytesNext
	mov	es:[di], al
BytesNext:
	inc	di
	loop	BytesCheckSource
	dec	bx
	je	BytesSuccess
	cmp	di, destBankEnd
	jne	BytesEndSource
	mov	dx, targetSeg
	mov	ax, targetOff
	stc
	call	gxBumpVirtual
	jae	BytesEndSource
	mov	status, ax
	jmp	short BytesExit
BytesEndSource:
	cmp	si, maskBankEnd
	jne	BytesSkipSource
	mov	dx, maskHeaderSeg
	mov	ax, maskHeaderOff
	clc
	call	gxBumpVirtual
	jae	BytesSkipSource
	mov	status, ax
	jmp	short BytesExit
BytesSkipSource:
	add	si, maskSkip
	jb	BytesBumpSource
	cmp	word ptr maskBankEnd, 0
	je	BytesSkipTarget
	cmp	si, maskBankEnd
	jb	BytesSkipTarget
BytesBumpSource:
	mov	dx, maskHeaderSeg
	mov	ax, maskHeaderOff
	clc
	call	gxBumpVirtual
	jae	BytesSkipTarget
	mov	status, ax
	jmp	short BytesExit
BytesSkipTarget:
	add	di, rowSkip
	jb	BytesBumpTarget
	cmp	word ptr destBankEnd, 0
	je	BytesLoop
	cmp	di, destBankEnd
	jb	BytesLoop
BytesBumpTarget:
	mov	dx, targetSeg
	mov	ax, targetOff
	stc
	call	gxBumpVirtual
	jae	BytesLoop
	mov	status, ax
	jmp	short BytesExit
BytesLoop:
	jmp	BytesRow
BytesSuccess:
	mov	word ptr status, 0
BytesExit:
	lds	si, dword ptr maskHeaderOff
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, dword ptr targetOff
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, status
	LeaveDriver 0Ch
InstallDrivers endp
	end
