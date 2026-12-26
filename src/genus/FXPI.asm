; Draw an image with a transparent color on the screen.
;
; The mask has ones where the image is transparent. Each row is drawn in passes. First
; AND with the mask keeps the background there and clears the rest. The key color was
; already cleared in the image, so XOR then adds its other pixels. Displays with 256
; colors need no mask. Their pixels are copied one at a time, skipping the key color.
;
; fxPutImage clips the image, works out how the pixels line up and jumps to the routine
; for the display.

	.model large, pascal
	include genus.inc

	extrn gxBumpVirtual:far
	extrn gxBumpXGA:far
	extrn gxGetBIOSMode:far
	extrn gxGetDisplay:far
	extrn gxGetDispStruc:far
	extrn gxMapToKernel:far
	extrn gxMapVirtual:far
	extrn gxResetXGA:far
	extrn gxSetXGA:far
	.data
	extrn fxPIInit:word
	extrn gxMcheck:word
	extrn gxRCheck:word

; The routine for each entry in modeRecords. See InstallDrivers.
drivers		dw	17 dup (-1)

	.code
	public fxPutImage

; Draw "sprite" with its top left corner at x,y, which can be negative. Returns 0 or an
; error. An image that is entirely off the screen draws nothing and returns 0.
fxPutImage proc far uses ds es si di, sprite:dword, x:word, y:word, pageNumber:word
	local	result:word
	local	x1:word
	local	y1:word
	local	passState:dword
	local	keyColor:word
	local	currentDisplay:word
	local	bitsPerPixel:word
	local	planes:word
	local	columns:word
	local	rowBits:word
	local	rows:word
	local	rowsLeft:word
	local	sourceBytes:word
	local	targetBytes:word
	local	sourceSkip:word
	local	targetSkip:word
	local	edgeMasks[8]:byte
	local	bitShift:word
	local	firstBits:word
	local	firstReads:word
	local	middleBytes:word
	local	lastRead:word
	local	displayRecord:dword
	local	sourceSeg:word
	local	sourceOff:word
	local	maskHeaderSeg:word
	local	maskHeaderOff:word
	local	sourcePixels[8]:byte
	local	maskPixelsSeg:word
	local	maskPixelsOff:word
	local	bankEnd[6]:byte
	local	statusPort[8]:byte
	local	waitRetrace:word
	LoadData
	mov	word ptr bankEnd, 0
	mov	ax, gxRCheck
	mov	waitRetrace, ax
	; The BIOS keeps the address of the display controller at 40h:63h. The status port
	; is six higher.
	push	dx
	mov	dx, 40h
	mov	es, dx
	pop	dx
	mov	dx, es:[63h]
	add	dx, 6
	mov	word ptr statusPort, dx
	cmp	byte ptr fxPIInit, 1
	je	CheckDisplay
	call	InstallDrivers
CheckDisplay:
	call	gxGetDisplay
	or	ax, ax
	jge	FindRecord
	mov	result, ax
	jmp	PutImageExit
FindRecord:
	mov	currentDisplay, ax
	push	ax
	call	gxGetDispStruc
	jae	CheckMode
	mov	result, -999
	jmp	PutImageExit
CheckMode:
	mov	es, dx
	mov	di, ax
	mov	word ptr displayRecord+2, dx
	mov	word ptr displayRecord, ax
	cmp	gxMcheck, 1
	jne	CheckSprite
	cmp	byte ptr es:[di+dispNumber], 9
	je	CheckSprite
	call	gxGetBIOSMode
	cmp	al, es:[di+dispBIOSMode]
	je	CheckSprite
	mov	result, -7
	jmp	PutImageExit
CheckSprite:
	lds	si, sprite
	cmp	word ptr [si+fxiSignature], FXI_SIGNATURE
	je	CheckBits
	mov	result, -28
	jmp	PutImageExit
CheckBits:
	lds	si, dword ptr [si+fxiSource]
	mov	al, es:[di+dispBits]
	xor	ah, ah
	mov	bitsPerPixel, ax
	cmp	al, [si+imgBitsPerPixel]
	je	ClipLeft
	mov	result, -6
	jmp	PutImageExit
ClipLeft:
	mov	x1, 0
	mov	ax, x
	or	ax, ax
	jge	CheckLeft
	neg	ax
	add	x1, ax
	xor	ax, ax
	mov	x, ax
CheckLeft:
	cmp	ax, es:[di+dispWidth]
	jb	CheckSourceX
	mov	result, 0
	jmp	PutImageExit
CheckSourceX:
	mov	ax, [si+imgRight]
	cmp	x1, ax
	jbe	FindWidth
	mov	result, 0
	jmp	PutImageExit
FindWidth:
	sub	ax, x1
	inc	ax
	mov	bx, es:[di+dispWidth]
	sub	bx, x
	cmp	ax, bx
	jbe	CountBits
	mov	ax, bx
CountBits:
	mov	columns, ax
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
	add	y1, ax
	xor	ax, ax
	mov	y, ax
CheckTop:
	cmp	ax, es:[di+dispHeight]
	jb	CheckSourceY
	mov	result, 0
	jmp	PutImageExit
CheckSourceY:
	mov	ax, [si+imgBottom]
	cmp	y1, ax
	jbe	FindHeight
	mov	result, 0
	jmp	PutImageExit
FindHeight:
	sub	ax, y1
	inc	ax
	mov	bx, es:[di+dispHeight]
	sub	bx, y
	cmp	ax, bx
	jbe	CountRows
	mov	ax, bx
CountRows:
	mov	rows, ax
	mov	bl, [si+imgPlanes]
	xor	bh, bh
	mov	planes, bx
	mul	bx
	mov	rowsLeft, ax
	les	di, sprite
	mov	ax, es:[di+fxiKeyColor]
	mov	keyColor, ax
	add	di, fxiMask
	mov	ax, [si+imgWidth]
	cmp	ax, es:[di+imgWidth]
	je	CompareHeight
	mov	result, -27
	jmp	PutImageExit
CompareHeight:
	mov	ax, [si+imgHeight]
	cmp	ax, es:[di+imgHeight]
	je	FindMasks
	mov	result, -27
	jmp	PutImageExit
FindMasks:
	mov	word ptr edgeMasks, -1
	mov	bitShift, 0
	cmp	byte ptr bitsPerPixel, 8
	jne	ShareWindow
	jmp	MapImage
	; If the image and its mask are in the same kind of memory, they get two pages of the
	; window each.
ShareWindow:
	mov	ax, [si+imgMemoryType]
	cmp	ax, es:[di+imgMemoryType]
	jne	FirstMask
	cmp	ax, 0
	je	FirstMask
	mov	bx, 8000h
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 2
	mov	word ptr es:[di+imgFirstSlot], 2
	mov	word ptr es:[di+imgSlotCount], 2
	mov	word ptr bankEnd, bx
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
MapImage:
	mov	ax, ds
	mov	sourceSeg, ax
	mov	sourceOff, si
	push	ds
	push	si
	push	x1
	push	y1
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	mov	word ptr sourcePixels+2, dx
	mov	word ptr sourcePixels, ax
	or	dx, dx
	jne	MapMask
	mov	result, ax
	jmp	short ResetWindows
MapMask:
	mov	ax, es
	mov	maskHeaderSeg, ax
	mov	maskHeaderOff, di
	push	es
	push	di
	push	x1
	push	y1
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	mov	maskPixelsSeg, dx
	mov	maskPixelsOff, ax
	or	dx, dx
	jne	FindSkips
	mov	result, ax
	jmp	short ResetWindows
FindSkips:
	les	di, displayRecord
	mov	ax, [si+imgStride]
	sub	ax, sourceBytes
	mov	sourceSkip, ax
	mov	ax, es:[di+dispRowBytes]
	sub	ax, targetBytes
	mov	targetSkip, ax
	lds	si, dword ptr sourcePixels
	mov	byte ptr passState, 0
	push	currentDisplay
	call	gxMapToKernel
	or	ax, ax
	jge	Dispatch
	mov	result, -999
	jmp	short PutImageExit
Dispatch:
	cld
	mov	bx, ax
	shl	bx, 1
	push	ds
	LoadData
	add	bx, offset drivers
	mov	bx, [bx]
	pop	ds
	jmp	bx
ResetWindows:
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
PutImageExit:
	mov	ax, result
	ret
fxPutImage endp

; Fill in the "drivers" table. Runs once. The routines themselves follow. They are
; reached from fxPutImage by a jump, so BP still points at its variables. These are
; names for the ones they use. The name of this routine is ours.
screenX	equ	<[bp+0Ah]>
screenY	equ	<[bp+8]>
screenPage	equ	<[bp+6]>
status	equ	<[bp-2]>
rowStep	equ	<[bp-8]>
bankRow	equ	<[bp-9]>
maskPass	equ	<[bp-0Ah]>
skipColor	equ	<[bp-0Ch]>
displayNumber	equ	<[bp-0Eh]>
planeCount	equ	<[bp-12h]>
rowTotal	equ	<[bp-18h]>
passesLeft	equ	<[bp-1Ah]>
screenBytes	equ	<[bp-1Eh]>
imageSkip	equ	<[bp-20h]>
screenSkip	equ	<[bp-22h]>
bank	equ	<[bp-24h]>
planeState	equ	<[bp-26h]>
lastEdge	equ	<[bp-29h]>
firstEdge	equ	<[bp-2Ah]>
shiftCount	equ	<[bp-2Ch]>
firstReadCount	equ	<[bp-30h]>
middleCount	equ	<[bp-32h]>
readsLast	equ	<[bp-34h]>
rowStart	equ	<[bp-38h]>
imageHeaderSeg	equ	<[bp-3Ah]>
imageHeaderOff	equ	<[bp-3Ch]>
maskSeg	equ	<[bp-3Eh]>
maskOff	equ	<[bp-40h]>
passHeaderSeg	equ	<[bp-42h]>
passHeaderOff	equ	<[bp-44h]>
imagePosSeg	equ	<[bp-46h]>
imagePosOff	equ	<[bp-48h]>
maskPosSeg	equ	<[bp-4Ah]>
maskPosOff	equ	<[bp-4Ch]>
windowEnd	equ	<[bp-52h]>
firstRoutine	equ	<[bp-54h]>
middleRoutine	equ	<[bp-56h]>
lastRoutine	equ	<[bp-58h]>
retracePort	equ	<[bp-5Ah]>
retraceCheck	equ	<[bp-5Ch]>

InstallDrivers proc far
	mov	bx, offset drivers
	mov	word ptr [bx], offset PutCga
	add	bx, 2
	mov	word ptr [bx], offset PutCga
	add	bx, 2
	mov	word ptr [bx], offset PutPlanar
	add	bx, 2
	mov	word ptr [bx], offset PutPlanar
	add	bx, 2
	mov	word ptr [bx], offset PutPlanar
	add	bx, 2
	mov	word ptr [bx], offset PutPlanar
	add	bx, 2
	mov	word ptr [bx], offset PutPlanar
	add	bx, 2
	mov	word ptr [bx], offset PutPlanar
	add	bx, 2
	mov	word ptr [bx], offset PutVga256
	add	bx, 2
	mov	word ptr [bx], offset PutHercules
	add	bx, 2
	mov	word ptr [bx], offset PutBanked
	add	bx, 2
	mov	word ptr [bx], offset PutPlanar
	add	bx, 2
	mov	word ptr [bx], offset PutBanked
	add	bx, 2
	mov	word ptr [bx], offset PutBanked
	add	bx, 2
	mov	word ptr [bx], offset PutPlanar
	add	bx, 2
	mov	word ptr [bx], offset PutBanked
	add	bx, 2
	mov	word ptr [bx], offset PutBanked
	add	bx, 2
	mov	byte ptr fxPIInit, 1
	retf
	; CGA. Even rows are in the first 8 KB of screen memory and odd rows in the second. Each
	; row takes two passes, first the mask and then the image.
PutCga:
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	ax, screenY
	and	al, 1
	mov	bankRow, al
	mov	ax, 2000h
	sub	ax, screenBytes
	mov	rowStep, ax
	shl	word ptr passesLeft, 1
	mov	cx, shiftCount
	cmp	word ptr retraceCheck, 0
	je	CgaPass
	mov	dx, retracePort
	; Bit 3 is set while the beam returns to the top of the screen.
CgaWaitRetrace:
	in	al, dx
	test	al, 8
	je	CgaWaitRetrace
CgaPass:
	xor	byte ptr maskPass, 1
	jne	CgaMaskPass
	mov	ax, ds
	mov	maskPosSeg, ax
	mov	maskPosOff, si
	mov	ax, imageHeaderSeg
	mov	passHeaderSeg, ax
	mov	ax, imageHeaderOff
	mov	passHeaderOff, ax
	lds	si, dword ptr imagePosOff
	mov	di, rowStart
	mov	ax, offset CgaFirstXor
	mov	firstRoutine, ax
	mov	ax, offset CgaMiddleXor
	mov	middleRoutine, ax
	mov	ax, offset CgaLastXor
	mov	lastRoutine, ax
	jmp	short CgaRow
	; Save the position in the image, then continue with the mask.
CgaMaskPass:
	mov	ax, ds
	mov	imagePosSeg, ax
	mov	imagePosOff, si
	mov	ax, maskSeg
	mov	passHeaderSeg, ax
	mov	ax, maskOff
	mov	passHeaderOff, ax
	lds	si, dword ptr maskPosOff
	mov	rowStart, di
	mov	ax, offset CgaFirstAnd
	mov	firstRoutine, ax
	mov	ax, offset CgaMiddleAnd
	mov	middleRoutine, ax
	mov	ax, offset CgaLastAnd
	mov	lastRoutine, ax
	; passHeader belongs to whichever of the two is being read. The test below should
	; compare SI with windowEnd, as the others do. If the first byte ends a bank of a shared
	; window, the change of bank is missed.
CgaRow:
	cmp	byte ptr firstReadCount, 1
	je	CgaFirst
	lodsb
	mov	ch, al
	or	si, si
	jne	CgaFirst
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	CgaFirst
	mov	status, ax
	jmp	CgaExit
	; This should rotate AX, as the planar routine does. When the image is cut off by the
	; left edge of the screen, some of the leftmost pixels come out wrong.
CgaFirst:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	al, cl
	mov	bl, firstEdge
	jmp	word ptr firstRoutine
CgaFirstAnd:
	not	bl
	or	al, bl
	and	es:[di], al
	jmp	short CgaFirstDone
CgaFirstXor:
	and	al, bl
	xor	es:[di], al
CgaFirstDone:
	inc	di
	mov	bx, middleCount
	or	bx, bx
	je	CgaLast
CgaMiddleByte:
	cmp	si, windowEnd
	jne	CgaMiddleShift
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	CgaMiddleShift
	mov	status, ax
	jmp	CgaExit
CgaMiddleShift:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	jmp	word ptr middleRoutine
CgaMiddleAnd:
	and	es:[di], al
	jmp	short CgaMiddleDone
CgaMiddleXor:
	xor	es:[di], al
CgaMiddleDone:
	inc	di
	dec	bx
	jne	CgaMiddleByte
CgaLast:
	mov	bh, lastEdge
	or	bh, bh
	je	CgaPassDone
	cmp	byte ptr readsLast, 0
	je	CgaShiftLast
	cmp	si, windowEnd
	jne	CgaReadLast
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	CgaReadLast
	mov	status, ax
	jmp	short CgaExit
CgaReadLast:
	lodsb
CgaShiftLast:
	mov	ah, ch
	ror	ax, cl
	jmp	word ptr lastRoutine
CgaLastAnd:
	not	bh
	or	al, bh
	and	es:[di], al
	jmp	short CgaLastDone
CgaLastXor:
	and	al, bh
	xor	es:[di], al
CgaLastDone:
	inc	di
CgaPassDone:
	dec	word ptr passesLeft
	je	CgaSuccess
	cmp	si, windowEnd
	jne	CgaSkipSource
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	CgaSkipSource
	mov	status, ax
	jmp	short CgaExit
CgaSkipSource:
	add	si, imageSkip
	jb	CgaBumpSource
	cmp	word ptr windowEnd, 0
	je	CgaNextRow
	cmp	si, windowEnd
	jb	CgaNextRow
CgaBumpSource:
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	CgaNextRow
	mov	status, ax
	jmp	short CgaExit
CgaNextRow:
	cmp	byte ptr maskPass, 1
	je	CgaLoop
	xor	byte ptr bankRow, 1
	je	CgaEvenRow
	add	di, rowStep
	jmp	short CgaLoop
CgaEvenRow:
	sub	di, 1FB0h
	sub	di, screenBytes
CgaLoop:
	jmp	CgaPass
CgaSuccess:
	mov	word ptr status, 0
CgaExit:
	lds	si, dword ptr imageHeaderOff
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, dword ptr maskOff
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, status
	LeaveDriver 0Ah
	; EGA and VGA, 16 colors or fewer. The card combines each byte with the screen: function
	; 8 is AND and 18h is XOR. In the read mode chosen here every read returns 0FFh, so the
	; AND instructions write AL unchanged. The read also loads the card's copy of the old
	; byte.
	;
	; The low byte of planeState selects the plane for the next pass and the high byte is
	; the last plane. One pass draws the mask on all planes, then each plane of the image
	; has its own pass.
PutPlanar:
	mov	al, 5
	mov	ah, 8
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 7
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	word ptr planeState, 10Fh
	cmp	byte ptr planeCount, 1
	je	PlanarAddress
	mov	word ptr planeState, 801h
PlanarAddress:
	mov	ax, es:[di+dispPageSize]
	mov	dx, screenPage
	mul	dx
	push	ax
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	mov	ax, rowTotal
	add	passesLeft, ax
	mov	byte ptr maskPass, 1
	mov	cx, shiftCount
	cmp	word ptr retraceCheck, 0
	je	PlanarPass
	mov	dx, retracePort
PlanarWaitRetrace:
	in	al, dx
	test	al, 8
	je	PlanarWaitRetrace
PlanarPass:
	cmp	byte ptr maskPass, 1
	je	PlanarMaskPass
	test	byte ptr planeState, 1
	je	PlanarSelect
	mov	ax, ds
	mov	maskPosSeg, ax
	mov	maskPosOff, si
	mov	ax, imageHeaderSeg
	mov	passHeaderSeg, ax
	mov	ax, imageHeaderOff
	mov	passHeaderOff, ax
	lds	si, dword ptr imagePosOff
PlanarSelect:
	mov	di, rowStart
	mov	al, 2
	mov	ah, planeState
	mov	dx, 3C4h
	out	dx, ax
	mov	al, 3
	mov	ah, 18h
	mov	dx, 3CEh
	out	dx, ax
	mov	ax, planeState
	mov	bl, 1
	; This should go to PlanarRow. With one plane maskPass is never set again, so every
	; pass after the first two redraws the first row and the rest of the image is missing.
	cmp	ah, 1
	je	PlanarFirst
	shl	al, 1
	dec	bl
	cmp	ah, al
	jae	PlanarStorePlane
	mov	al, 1
	inc	bl
	; BL is 1 when the next pass is for the mask of the next row.
PlanarStorePlane:
	mov	planeState, al
	jmp	short PlanarRow
PlanarMaskPass:
	mov	ax, ds
	mov	imagePosSeg, ax
	mov	imagePosOff, si
	mov	ax, maskSeg
	mov	passHeaderSeg, ax
	mov	ax, maskOff
	mov	passHeaderOff, ax
	lds	si, dword ptr maskPosOff
	mov	rowStart, di
	mov	al, 2
	mov	ah, 0Fh
	mov	dx, 3C4h
	out	dx, ax
	mov	al, 3
	mov	ah, 8
	mov	dx, 3CEh
	out	dx, ax
	xor	bl, bl
PlanarRow:
	mov	maskPass, bl
	mov	al, 8
	mov	ah, firstEdge
	mov	dx, 3CEh
	out	dx, ax
	cmp	byte ptr firstReadCount, 1
	je	PlanarFirst
	lodsb
	mov	ch, al
	or	si, si
	jne	PlanarFirst
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	PlanarFirst
	mov	status, ax
	jmp	PlanarExit
PlanarFirst:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	and	es:[di], al
	inc	di
	mov	bx, middleCount
	or	bx, bx
	je	PlanarLast
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
PlanarMiddleByte:
	cmp	si, windowEnd
	jne	PlanarMiddleShift
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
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
	mov	ah, lastEdge
	or	ah, ah
	je	PlanarPassDone
	mov	al, 8
	mov	dx, 3CEh
	out	dx, ax
	cmp	byte ptr readsLast, 0
	je	PlanarStoreLast
	cmp	si, windowEnd
	jne	PlanarReadLast
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	PlanarReadLast
	mov	status, ax
	jmp	short PlanarExit
PlanarReadLast:
	lodsb
PlanarStoreLast:
	mov	ah, ch
	ror	ax, cl
	and	es:[di], al
	inc	di
PlanarPassDone:
	dec	word ptr passesLeft
	je	PlanarSuccess
	cmp	si, windowEnd
	jne	PlanarSkipSource
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	PlanarSkipSource
	mov	status, ax
	jmp	short PlanarExit
PlanarSkipSource:
	add	si, imageSkip
	jb	PlanarBumpSource
	cmp	word ptr windowEnd, 0
	je	PlanarNextPass
	cmp	si, windowEnd
	jb	PlanarNextPass
PlanarBumpSource:
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	PlanarNextPass
	mov	status, ax
	jmp	short PlanarExit
PlanarNextPass:
	add	di, screenSkip
	jmp	PlanarPass
PlanarSuccess:
	mov	word ptr status, 0
PlanarExit:
	mov	al, 5
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 2
	mov	ah, 0Fh
	mov	dx, 3C4h
	out	dx, ax
	mov	al, 3
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	lds	si, dword ptr imageHeaderOff
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, dword ptr maskOff
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, status
	LeaveDriver 0Ah
	; VGA, 256 colors. Each pixel is one byte.
PutVga256:
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bx, passesLeft
	cmp	word ptr retraceCheck, 0
	je	VgaRow
	mov	dx, retracePort
VgaWaitRetrace:
	in	al, dx
	test	al, 8
	je	VgaWaitRetrace
VgaRow:
	mov	ah, skipColor
	mov	cx, screenBytes
	jmp	short VgaByte
VgaCheckSource:
	or	si, si
	jne	VgaByte
	push	ax
	mov	dx, imageHeaderSeg
	mov	ax, imageHeaderOff
	clc
	call	gxBumpVirtual
	mov	status, ax
	pop	ax
	jae	VgaByte
	jmp	short VgaExit
VgaByte:
	lodsb
	cmp	al, ah
	je	VgaNextByte
	mov	es:[di], al
VgaNextByte:
	inc	di
	loop	VgaCheckSource
	dec	bx
	je	VgaSuccess
	or	si, si
	jne	VgaSkipSource
	mov	dx, imageHeaderSeg
	mov	ax, imageHeaderOff
	clc
	call	gxBumpVirtual
	jae	VgaSkipSource
	mov	status, ax
	jmp	short VgaExit
VgaSkipSource:
	add	si, imageSkip
	jae	VgaNextRow
	mov	dx, imageHeaderSeg
	mov	ax, imageHeaderOff
	clc
	call	gxBumpVirtual
	jae	VgaNextRow
	mov	status, ax
	jmp	short VgaExit
VgaNextRow:
	add	di, screenSkip
	jmp	short VgaRow
VgaSuccess:
	mov	word ptr status, 0
VgaExit:
	lds	si, dword ptr imageHeaderOff
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, dword ptr maskOff
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, status
	LeaveDriver 0Ah
	; Hercules. Rows are spread over four 8 KB banks. The rest works like the CGA routine,
	; including its two mistakes in the first byte.
PutHercules:
	mov	ax, es:[di+dispPageSize]
	mov	dx, screenPage
	mul	dx
	push	ax
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	mov	ax, screenY
	and	al, 3
	mov	bankRow, al
	shl	word ptr passesLeft, 1
	mov	cx, shiftCount
	cmp	word ptr retraceCheck, 0
	je	HercPass
	mov	dx, retracePort
HercWaitRetrace:
	in	al, dx
	test	al, 8
	je	HercWaitRetrace
HercPass:
	xor	byte ptr maskPass, 1
	jne	HercMaskPass
	mov	ax, ds
	mov	maskPosSeg, ax
	mov	maskPosOff, si
	mov	ax, imageHeaderSeg
	mov	passHeaderSeg, ax
	mov	ax, imageHeaderOff
	mov	passHeaderOff, ax
	lds	si, dword ptr imagePosOff
	mov	di, rowStart
	mov	ax, offset HercFirstXor
	mov	firstRoutine, ax
	mov	ax, offset HercMiddleXor
	mov	middleRoutine, ax
	mov	ax, offset HercLastXor
	mov	lastRoutine, ax
	jmp	short HercRow
HercMaskPass:
	mov	ax, ds
	mov	imagePosSeg, ax
	mov	imagePosOff, si
	mov	ax, maskSeg
	mov	passHeaderSeg, ax
	mov	ax, maskOff
	mov	passHeaderOff, ax
	lds	si, dword ptr maskPosOff
	mov	rowStart, di
	mov	ax, offset HercFirstAnd
	mov	firstRoutine, ax
	mov	ax, offset HercMiddleAnd
	mov	middleRoutine, ax
	mov	ax, offset HercLastAnd
	mov	lastRoutine, ax
HercRow:
	cmp	byte ptr firstReadCount, 1
	je	HercFirst
	lodsb
	mov	ch, al
	or	si, si
	jne	HercFirst
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	HercFirst
	mov	status, ax
	jmp	HercExit
HercFirst:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	al, cl
	mov	bl, firstEdge
	jmp	word ptr firstRoutine
HercFirstAnd:
	not	bl
	or	al, bl
	and	es:[di], al
	jmp	short HercFirstDone
HercFirstXor:
	and	al, bl
	xor	es:[di], al
HercFirstDone:
	inc	di
	mov	bx, middleCount
	or	bx, bx
	je	HercLast
HercMiddleByte:
	cmp	si, windowEnd
	jne	HercMiddleShift
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	HercMiddleShift
	mov	status, ax
	jmp	HercExit
HercMiddleShift:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	jmp	word ptr middleRoutine
HercMiddleAnd:
	and	es:[di], al
	jmp	short HercMiddleDone
HercMiddleXor:
	xor	es:[di], al
HercMiddleDone:
	inc	di
	dec	bx
	jne	HercMiddleByte
HercLast:
	mov	bh, lastEdge
	or	bh, bh
	je	HercPassDone
	cmp	byte ptr readsLast, 0
	je	HercShiftLast
	cmp	si, windowEnd
	jne	HercReadLast
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	HercReadLast
	mov	status, ax
	jmp	short HercExit
HercReadLast:
	lodsb
HercShiftLast:
	mov	ah, ch
	ror	ax, cl
	jmp	word ptr lastRoutine
HercLastAnd:
	not	bh
	or	al, bh
	and	es:[di], al
	jmp	short HercLastDone
HercLastXor:
	and	al, bh
	xor	es:[di], al
HercLastDone:
	inc	di
HercPassDone:
	dec	word ptr passesLeft
	je	HercSuccess
	cmp	si, windowEnd
	jne	HercSkipSource
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	HercSkipSource
	mov	status, ax
	jmp	short HercExit
HercSkipSource:
	add	si, imageSkip
	jb	HercBumpSource
	cmp	word ptr windowEnd, 0
	je	HercNextRow
	cmp	si, windowEnd
	jb	HercNextRow
HercBumpSource:
	mov	dx, passHeaderSeg
	mov	ax, passHeaderOff
	clc
	call	gxBumpVirtual
	jae	HercNextRow
	mov	status, ax
	jmp	short HercExit
HercNextRow:
	cmp	byte ptr maskPass, 1
	je	HercLoop
	sub	di, screenBytes
	inc	byte ptr bankRow
	cmp	byte ptr bankRow, 4
	jb	HercNextBank
	sub	di, 5FA6h
	mov	byte ptr bankRow, 0
	jmp	short HercLoop
HercNextBank:
	add	di, 2000h
HercLoop:
	jmp	HercPass
HercSuccess:
	mov	word ptr status, 0
HercExit:
	lds	si, dword ptr imageHeaderOff
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, dword ptr maskOff
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, status
	LeaveDriver 0Ah
	; Super VGA, 256 colors. gxBumpXGA moves on to the next 64 KB of the screen.
PutBanked:
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bank, dl
	push	word ptr displayNumber
	push	word ptr bank
	call	gxSetXGA
	mov	bx, passesLeft
	cmp	word ptr retraceCheck, 0
	je	BankedRow
	mov	dx, retracePort
BankedWaitRetrace:
	in	al, dx
	test	al, 8
	je	BankedWaitRetrace
BankedRow:
	mov	ah, skipColor
	mov	cx, screenBytes
	jmp	short BankedByte
BankedCheckSource:
	or	si, si
	jne	BankedCheckTarget
	push	ax
	mov	dx, imageHeaderSeg
	mov	ax, imageHeaderOff
	clc
	call	gxBumpVirtual
	mov	status, ax
	pop	ax
	jae	BankedCheckTarget
	jmp	short BankedExit
BankedCheckTarget:
	or	di, di
	jne	BankedByte
	push	ax
	inc	byte ptr bank
	push	word ptr displayNumber
	push	word ptr bank
	call	gxBumpXGA
	pop	ax
BankedByte:
	lodsb
	cmp	al, ah
	je	BankedNextByte
	mov	es:[di], al
BankedNextByte:
	inc	di
	loop	BankedCheckSource
	dec	bx
	je	BankedSuccess
	or	si, si
	jne	BankedSkipSource
	mov	dx, imageHeaderSeg
	mov	ax, imageHeaderOff
	clc
	call	gxBumpVirtual
	jae	BankedSkipSource
	mov	status, ax
	jmp	short BankedExit
BankedSkipSource:
	add	si, imageSkip
	jae	BankedEndTarget
	mov	dx, imageHeaderSeg
	mov	ax, imageHeaderOff
	clc
	call	gxBumpVirtual
	jae	BankedEndTarget
	mov	status, ax
	jmp	short BankedExit
BankedEndTarget:
	or	di, di
	jne	BankedSkipTarget
	inc	byte ptr bank
	push	word ptr displayNumber
	push	word ptr bank
	call	gxBumpXGA
BankedSkipTarget:
	add	di, screenSkip
	jae	BankedLoop
	inc	byte ptr bank
	push	word ptr displayNumber
	push	word ptr bank
	call	gxBumpXGA
BankedLoop:
	jmp	BankedRow
BankedSuccess:
	mov	word ptr status, 0
BankedExit:
	push	word ptr displayNumber
	call	gxResetXGA
	lds	si, dword ptr imageHeaderOff
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, dword ptr maskOff
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, status
	LeaveDriver 0Ah
InstallDrivers endp
	end
