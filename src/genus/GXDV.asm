; Copy part of the screen to an offscreen image.
;
; gxDisplayVirtual clips the rectangle, works out how the pixels line up and jumps to
; the routine for the display.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxBumpVirtual:far
	extrn gxBumpXGA:far
	extrn gxGetBIOSMode:far
	extrn gxGetDisplay:far
	extrn gxGetDispStruc:far
	extrn gxMapVirtual:far
	extrn gxResetXGA:far
	extrn gxSetXGA:far
	.data
	extrn gxDvInit:word
	extrn gxMcheck:word

	.code
	public gxDisplayVirtual

; Copy screen rectangle x1,y1 to x2,y2 so that its corner lands on x,y.
gxDisplayVirtual proc far uses ds es si di, x1:word, y1:word, x2:word, y2:word, pageNumber:word, target:dword, x:word, y:word
	local	result:word
	local	modeCheck:word
	local	targetSeg:dword
	local	targetOff:word
	local	display:word
	local	bitsPerPixel:word
	local	planes:word
	local	columns:word
	local	rowBits:word
	local	rows:word
	local	rowsLeft:word
	local	sourceBytes:word
	local	targetBytes:word
	local	screenRowBytes:word
	local	sourceSkip:word
	local	targetSkip:word
	local	targetLastFit[8]:byte
	local	edgeMasks:word
	local	bitShift:word
	local	firstBits:word
	local	firstReads:word
	local	middleBytes:word
	local	lastRead:word
	LoadData
	cmp	byte ptr gxDvInit, 1
	je	CheckDisplay
	call	InstallDrivers
CheckDisplay:
	mov	ax, gxMcheck
	mov	modeCheck, ax
	call	gxGetDisplay
	or	ax, ax
	jge	FindRecord
	mov	result, ax
	jmp	Finish
FindRecord:
	mov	display, ax
	push	ax
	call	gxGetDispStruc
	jae	CheckMode
	mov	result, -999
	jmp	Finish
CheckMode:
	mov	ds, dx
	mov	si, ax
	cmp	modeCheck, 1
	jne	CheckBits
	cmp	byte ptr [si+dispNumber], 9
	je	CheckBits
	call	gxGetBIOSMode
	cmp	al, [si+dispBIOSMode]
	je	CheckBits
	mov	result, -7
	jmp	Finish
CheckBits::
	les	di, target
	mov	al, [si+dispBits]
	xor	ah, ah
	mov	bitsPerPixel, ax
	cmp	al, es:[di+imgBitsPerPixel]
	je	ClipLeft
	mov	result, -6
	jmp	Finish
ClipLeft:
	mov	ax, x1
	or	ax, ax
	jge	CheckLeft
	neg	ax
	add	x, ax
	xor	ax, ax
	mov	x1, ax
CheckLeft:
	cmp	ax, [si+dispWidth]
	jb	ClipRight
	mov	result, 0
	jmp	Finish
ClipRight:
	mov	ax, x2
	or	ax, ax
	jge	LimitRight
	mov	result, 0
	jmp	Finish
LimitRight:
	cmp	ax, [si+dispWidth]
	jb	ClipTargetX
	mov	ax, [si+dispWidth]
	dec	ax
	mov	x2, ax
ClipTargetX:
	mov	ax, es:[di+imgRight]
	cmp	x, ax
	jbe	FindWidth
	mov	result, 0
	jmp	Finish
FindWidth:
	sub	ax, x
	inc	ax
	mov	bx, x2
	sub	bx, x1
	inc	bx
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
	je	ClipTop
	inc	ax
ClipTop:
	mov	sourceBytes, ax
	mov	targetBytes, ax
	mov	ax, y1
	or	ax, ax
	jge	CheckTop
	neg	ax
	add	y, ax
	xor	ax, ax
	mov	y1, ax
CheckTop:
	cmp	ax, [si+dispHeight]
	jb	ClipBottom
	mov	result, 0
	jmp	Finish
ClipBottom:
	mov	ax, y2
	or	ax, ax
	jge	LimitBottom
	mov	result, 0
	jmp	Finish
LimitBottom:
	cmp	ax, [si+dispHeight]
	jb	ClipTargetY
	mov	ax, [si+dispHeight]
	dec	ax
	mov	y2, ax
ClipTargetY:
	mov	ax, es:[di+imgBottom]
	cmp	y, ax
	jbe	FindHeight
	mov	result, 0
	jmp	Finish
FindHeight:
	sub	ax, y
	inc	ax
	mov	bx, y2
	sub	bx, y1
	inc	bx
	cmp	ax, bx
	jbe	CountRows
	mov	ax, bx
CountRows:
	mov	rows, ax
	mov	bl, es:[di+imgPlanes]
	xor	bh, bh
	mov	planes, bx
	mul	bx
	mov	rowsLeft, ax
	mov	edgeMasks, -1
	mov	bitShift, 0
	cmp	byte ptr bitsPerPixel, 8
	jne	FirstMask
	jmp	MapTarget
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
	mov	byte ptr edgeMasks, dl
	add	ax, rowBits
	mov	cx, ax
	and	cx, 7
	mov	dh, 0FFh
	shr	dh, cl
	not	dh
	mov	byte ptr edgeMasks+1, dh
	cmp	bx, rowBits
	jl	FindShift
	mov	bx, rowBits
	mov	firstBits, bx
	or	dh, dh
	je	FindShift
	and	byte ptr edgeMasks, dh
	mov	byte ptr edgeMasks+1, 0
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
	mov	byte ptr edgeMasks+1, 0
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
	cmp	byte ptr edgeMasks+1, 0
	je	CountWrites
	inc	ax
CountWrites:
	mov	targetBytes, ax
MapTarget:
	push	es
	push	di
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	Dispatch
	mov	result, ax
	jmp	short Finish
Dispatch:
	mov	word ptr targetSeg, dx
	mov	targetOff, ax
	mov	ax, [si+dispRowBytes]
	mov	screenRowBytes, ax
	sub	ax, sourceBytes
	mov	sourceSkip, ax
	mov	ax, es:[di+imgStride]
	neg	ax
	mov	word ptr targetLastFit, ax
	mov	ax, es:[di+imgStride]
	sub	ax, targetBytes
	mov	targetSkip, ax
	cld
	jmp	word ptr [si+dispToVirtual]
Finish:
	mov	ax, result
	ret
gxDisplayVirtual endp

; Store the routine for each entry in modeRecords. Runs once.
x1	equ	<[bp+16h]>
y1	equ	<[bp+14h]>
pageNumber	equ	<[bp+0Eh]>
target	equ	<[bp+0Ah]>
result	equ	<[bp-2]>
rowStep	equ	<[bp-4]>
bankRow	equ	<[bp-6]>
targetOff	equ	<[bp-0Ah]>
display	equ	<[bp-0Ch]>
planes	equ	<[bp-10h]>
rowsLeft	equ	<[bp-18h]>
sourceBytes	equ	<[bp-1Ah]>
targetBytes	equ	<[bp-1Ch]>
screenRowBytes	equ	<[bp-1Eh]>
sourceSkip	equ	<[bp-20h]>
targetSkip	equ	<[bp-22h]>
bank	equ	<[bp-24h]>
planeState	equ	<[bp-26h]>
targetLastFit	equ	<[bp-2Ah]>
edgeMasks	equ	<[bp-2Ch]>
bitShift	equ	<[bp-2Eh]>
firstReads	equ	<[bp-32h]>
middleBytes	equ	<[bp-34h]>
lastRead	equ	<[bp-36h]>

InstallDrivers proc far
	xor	ax, ax
	push	ax
	call	gxGetDispStruc
	mov	bx, ax
	mov	word ptr [bx+dispToVirtual], offset GetCga
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetCga
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetVga256
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetHercules
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispToVirtual], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	byte ptr gxDvInit, 1
	retf
	; CGA. Even rows are in the first 8 KB of screen memory and odd rows in the second.
GetCga::
	mov	bx, x1
	mov	ax, y1
	call	dword ptr [si+dispPixelAddr]
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	les	di, dword ptr targetOff
	mov	ax, y1
	and	al, 1
	mov	bankRow, al
	mov	ax, 2000h
	sub	ax, sourceBytes
	mov	rowStep, ax
CgaRow:
	mov	cx, bitShift
	cmp	byte ptr firstReads, 1
	je	CgaFirst
	lodsb
	mov	ah, al
CgaFirst:
	lodsb
	mov	ch, al
	ror	ax, cl
	mov	bl, edgeMasks
	and	al, bl
	not	bl
	and	es:[di], bl
	or	es:[di], al
	inc	di
	mov	bx, middleBytes
	or	bx, bx
	je	CgaLast
	or	cl, cl
	jne	CgaMiddleByte
	cmp	di, targetLastFit
	jbe	CgaFast
CgaMiddleByte:
	or	di, di
	jne	CgaShiftByte
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	CgaShiftByte
	mov	result, ax
	jmp	CgaExit
CgaShiftByte:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	stosb
	dec	bx
	jne	CgaMiddleByte
	jmp	short CgaLast
CgaFast:
	or	di, di
	jne	CgaCopy
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	CgaCopy
	mov	result, ax
	jmp	CgaExit
CgaCopy:
	mov	cx, bx
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
CgaLast:
	mov	bh, edgeMasks[1]
	or	bh, bh
	je	CgaRowDone
	or	di, di
	jne	CgaReadLast
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	CgaReadLast
	mov	result, ax
	jmp	short CgaExit
CgaReadLast:
	cmp	byte ptr lastRead, 0
	je	CgaStoreLast
	lodsb
CgaStoreLast:
	mov	ah, ch
	ror	ax, cl
	and	al, bh
	not	bh
	and	es:[di], bh
	or	es:[di], al
	inc	di
CgaRowDone:
	dec	word ptr rowsLeft
	je	CgaSuccess
	or	di, di
	jne	CgaNextRow
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	CgaNextRow
	mov	result, ax
	jmp	short CgaExit
CgaNextRow:
	xor	byte ptr bankRow, 1
	je	CgaEvenRow
	add	si, rowStep
	jmp	short CgaSkip
CgaEvenRow:
	sub	si, 1FB0h
	sub	si, sourceBytes
CgaSkip:
	add	di, targetSkip
	jae	CgaLoop
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	CgaLoop
	mov	result, ax
	jmp	short CgaExit
CgaLoop:
	jmp	CgaRow
CgaSuccess:
	mov	word ptr result, 0
CgaExit:
	mov	ax, result
	LeaveDriver 12h
	; EGA and VGA, 16 colors or fewer. Read one plane at a time. The high byte of
	; planeState is the number of planes and the low byte is the current one.
GetPlanar::
	mov	al, 5
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	word ptr planeState, 100h
	mov	al, 4
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	cmp	byte ptr planes, 1
	je	PlanarAddress
	mov	word ptr planeState, 400h
PlanarAddress:
	mov	ax, [si+dispPageSize]
	mov	dx, pageNumber
	mul	dx
	push	ax
	mov	bx, x1
	mov	ax, y1
	call	dword ptr [si+dispPixelAddr]
	pop	ax
	add	bx, ax
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	les	di, dword ptr targetOff
PlanarRow:
	mov	cx, bitShift
	cmp	byte ptr firstReads, 1
	je	PlanarFirst
	lodsb
	mov	ah, al
PlanarFirst:
	lodsb
	mov	ch, al
	ror	ax, cl
	mov	bl, edgeMasks
	and	al, bl
	not	bl
	and	es:[di], bl
	or	es:[di], al
	inc	di
	mov	bx, middleBytes
	or	bx, bx
	je	PlanarLast
	or	cl, cl
	jne	PlanarMiddleByte
	cmp	di, targetLastFit
	jbe	PlanarFast
PlanarMiddleByte:
	or	di, di
	jne	PlanarShiftByte
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	PlanarShiftByte
	mov	result, ax
	jmp	PlanarExit
PlanarShiftByte:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	stosb
	dec	bx
	jne	PlanarMiddleByte
	jmp	short PlanarLast
PlanarFast:
	or	di, di
	jne	PlanarCopy
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	PlanarCopy
	mov	result, ax
	jmp	PlanarExit
PlanarCopy:
	mov	cx, bx
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
PlanarLast:
	mov	bh, edgeMasks[1]
	or	bh, bh
	je	PlanarRowDone
	or	di, di
	jne	PlanarReadLast
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	PlanarReadLast
	mov	result, ax
	jmp	short PlanarExit
PlanarReadLast:
	cmp	byte ptr lastRead, 0
	je	PlanarStoreLast
	lodsb
PlanarStoreLast:
	mov	ah, ch
	ror	ax, cl
	and	al, bh
	not	bh
	and	es:[di], bh
	or	es:[di], al
	inc	di
PlanarRowDone:
	dec	word ptr rowsLeft
	je	PlanarSuccess
	or	di, di
	jne	PlanarNextRow
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	PlanarNextRow
	mov	result, ax
	jmp	short PlanarExit
PlanarNextRow:
	add	si, sourceSkip
	mov	dx, planeState
	cmp	dh, 1
	je	PlanarSkip
	sub	si, screenRowBytes
	inc	dl
	cmpb	dh, dl
	ja	PlanarSelect
	xor	dl, dl
	add	si, screenRowBytes
PlanarSelect:
	mov	planeState, dl
	mov	al, 4
	mov	ah, dl
	mov	dx, 3CEh
	out	dx, ax
PlanarSkip:
	add	di, targetSkip
	jae	PlanarLoop
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	PlanarLoop
	mov	result, ax
	jmp	short PlanarExit
PlanarLoop:
	jmp	PlanarRow
PlanarSuccess:
	mov	word ptr result, 0
PlanarExit:
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 4
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	ax, result
	LeaveDriver 12h
	; VGA, 256 colors. Each pixel is one byte.
GetVga256::
	mov	bx, x1
	mov	ax, y1
	call	dword ptr [si+dispPixelAddr]
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	les	di, dword ptr targetOff
	mov	bx, rowsLeft
VgaRow:
	mov	cx, targetBytes
	cmp	di, targetLastFit
	jbe	VgaFast
VgaByte:
	or	di, di
	jne	VgaCopyByte
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	VgaCopyByte
	mov	result, ax
	jmp	short VgaExit
VgaCopyByte:
	movsb
	loop	VgaByte
	jmp	short VgaRowDone
VgaFast:
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
VgaRowDone:
	dec	bx
	je	VgaSuccess
	or	di, di
	jne	VgaSkip
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	VgaSkip
	mov	result, ax
	jmp	short VgaExit
VgaSkip:
	add	si, sourceSkip
	add	di, targetSkip
	jae	VgaLoop
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	VgaLoop
	mov	result, ax
	jmp	short VgaExit
VgaLoop:
	jmp	short VgaRow
VgaSuccess:
	mov	word ptr result, 0
VgaExit:
	mov	ax, result
	LeaveDriver 12h
	; Hercules. Rows are spread over four 8 KB banks.
GetHercules::
	mov	ax, [si+dispPageSize]
	mov	dx, pageNumber
	mul	dx
	push	ax
	mov	bx, x1
	mov	ax, y1
	call	dword ptr [si+dispPixelAddr]
	pop	ax
	add	bx, ax
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	les	di, dword ptr targetOff
	mov	ax, y1
	xor	ah, ah
	and	al, 3
	mov	bankRow, al
HercRow:
	mov	cx, bitShift
	cmp	byte ptr firstReads, 1
	je	HercFirst
	lodsb
	mov	ah, al
HercFirst:
	lodsb
	mov	ch, al
	ror	ax, cl
	mov	bl, edgeMasks
	and	al, bl
	not	bl
	and	es:[di], bl
	or	es:[di], al
	inc	di
	mov	bx, middleBytes
	or	bx, bx
	je	HercLast
	or	cl, cl
	jne	HercMiddleByte
	cmp	di, targetLastFit
	jbe	HercFast
HercMiddleByte:
	or	di, di
	jne	HercShiftByte
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	HercShiftByte
	mov	result, ax
	jmp	HercExit
HercShiftByte:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	stosb
	dec	bx
	jne	HercMiddleByte
	jmp	short HercLast
HercFast:
	or	di, di
	jne	HercCopy
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	HercCopy
	mov	result, ax
	jmp	HercExit
HercCopy:
	mov	cx, bx
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
HercLast:
	mov	bh, edgeMasks[1]
	or	bh, bh
	je	HercRowDone
	or	di, di
	jne	HercReadLast
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	HercReadLast
	mov	result, ax
	jmp	short HercExit
HercReadLast:
	cmp	byte ptr lastRead, 0
	je	HercStoreLast
	lodsb
HercStoreLast:
	mov	ah, ch
	ror	ax, cl
	and	al, bh
	not	bh
	and	es:[di], bh
	or	es:[di], al
	inc	di
HercRowDone:
	dec	word ptr rowsLeft
	je	HercSuccess
	or	di, di
	jne	HercNextRow
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	HercNextRow
	mov	result, ax
	jmp	short HercExit
HercNextRow:
	sub	si, sourceBytes
	inc	byte ptr bankRow
	cmp	byte ptr bankRow, 4
	jb	HercNextBank
	sub	si, 5FA6h
	mov	byte ptr bankRow, 0
	jmp	short HercSkip
HercNextBank:
	add	si, 2000h
HercSkip:
	add	di, targetSkip
	jae	HercLoop
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	HercLoop
	mov	result, ax
	jmp	short HercExit
HercLoop:
	jmp	HercRow
HercSuccess:
	mov	word ptr result, 0
HercExit:
	mov	ax, result
	LeaveDriver 12h
	; Super VGA, 256 colors.
GetBanked::
	mov	bx, x1
	mov	ax, y1
	call	dword ptr [si+dispPixelAddr]
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	mov	bank, dl
	push	word ptr display
	push	word ptr bank
	call	gxSetXGA
	les	di, dword ptr targetOff
	mov	bx, rowsLeft
BankedRow:
	mov	cx, targetBytes
	cmp	di, targetLastFit
	ja	BankedCopyByte
	cmp	si, targetLastFit
	ja	BankedCopyByte
	jmp	short BankedFast
BankedByte:
	or	si, si
	jne	BankedTarget
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedTarget:
	or	di, di
	jne	BankedCopyByte
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	BankedCopyByte
	mov	result, ax
	jmp	short BankedExit
BankedCopyByte:
	movsb
	loop	BankedByte
	jmp	short BankedRowDone
BankedFast:
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
BankedRowDone:
	dec	bx
	je	BankedSuccess
	or	si, si
	jne	BankedSkipSource
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedSkipSource:
	add	si, sourceSkip
	jae	BankedCheckTarget
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedCheckTarget:
	or	di, di
	jne	BankedSkipTarget
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	BankedSkipTarget
	mov	result, ax
	jmp	short BankedExit
BankedSkipTarget:
	add	di, targetSkip
	jae	BankedLoop
	mov	dx, target[2]
	mov	ax, target
	stc
	call	gxBumpVirtual
	jae	BankedLoop
	mov	result, ax
	jmp	short BankedExit
BankedLoop:
	jmp	BankedRow
BankedSuccess:
	mov	word ptr result, 0
BankedExit:
	push	word ptr display
	call	gxResetXGA
	mov	ax, result
	LeaveDriver 12h
InstallDrivers endp
	end
