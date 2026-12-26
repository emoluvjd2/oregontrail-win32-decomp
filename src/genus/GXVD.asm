; Copy part of an offscreen image to the screen.
;
; gxVirtualDisplay clips the rectangle, works out how the pixels line up and jumps to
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
	extrn gxRcheck:word
	extrn gxVdInit:word

	.code
	public gxVirtualDisplay

; Copy from x,y in the image to screen rectangle x1,y1 to x2,y2.
gxVirtualDisplay proc far uses ds es si di, source:dword, x:word, y:word, x1:word, y1:word, x2:word, y2:word, pageNumber:word
	local	result:word
	local	modeCheck:word
	local	sourceSeg:dword
	local	sourceOff:word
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
	local	sourceLastFit[6]:byte
	local	edgeMasks:word
	local	bitShift:word
	local	firstBits:word
	local	firstReads:word
	local	middleBytes:word
	local	lastRead:word
	local	statusPort:word
	local	retraceCheck:word
	LoadData
	mov	ax, gxRcheck
	mov	retraceCheck, ax
	push	dx
	mov	dx, 40h
	mov	es, dx
	pop	dx
	mov	dx, es:[63h]
	add	dx, 6
	mov	statusPort, dx
	cmp	byte ptr gxVdInit, 1
	je	CheckDisplay
	call	InstallDrivers
CheckDisplay:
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
	; modeCheck is never set in this routine, so this test uses whatever was on the stack.
	; We keep the bug to match the original.
CheckMode:
	mov	es, dx
	mov	di, ax
	cmp	modeCheck, 1
	jne	CheckBits
	cmp	byte ptr es:[di+dispNumber], 9
	je	CheckBits
	call	gxGetBIOSMode
	cmp	al, es:[di+dispBIOSMode]
	je	CheckBits
	mov	result, -7
	jmp	Finish
CheckBits:
	lds	si, source
	mov	al, es:[di+dispBits]
	xor	ah, ah
	mov	bitsPerPixel, ax
	cmp	al, [si+imgBitsPerPixel]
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
CheckLeft::
	cmp	ax, es:[di+dispWidth]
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
	cmp	ax, es:[di+dispWidth]
	jb	ClipSourceX
	mov	ax, es:[di+dispWidth]
	dec	ax
	mov	x2, ax
ClipSourceX:
	mov	ax, [si+imgRight]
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
	cmp	ax, es:[di+dispHeight]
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
	cmp	ax, es:[di+dispHeight]
	jb	ClipSourceY
	mov	ax, es:[di+dispHeight]
	dec	ax
	mov	y2, ax
ClipSourceY:
	mov	ax, [si+imgBottom]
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
	mov	bl, [si+imgPlanes]
	xor	bh, bh
	mov	planes, bx
	mul	bx
	mov	rowsLeft, ax
	mov	edgeMasks, -1
	mov	bitShift, 0
	cmp	byte ptr bitsPerPixel, 8
	jne	FirstMask
	jmp	MapSource
FirstMask:
	mov	ax, x1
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
	mov	ax, x1
	sub	ax, x
	mul	bitsPerPixel
	and	ax, 7
	mov	bitShift, ax
	mov	firstReads, 1
	mov	ax, x
	mul	bitsPerPixel
	and	ax, 7
	mov	bx, ax
	mov	ax, x1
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
MapSource:
	push	ds
	push	si
	push	x
	push	y
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	Dispatch
	mov	result, ax
	jmp	short Finish
Dispatch:
	mov	word ptr sourceSeg, dx
	mov	sourceOff, ax
	mov	ax, [si+imgStride]
	neg	ax
	mov	word ptr sourceLastFit, ax
	mov	ax, [si+imgStride]
	sub	ax, sourceBytes
	mov	sourceSkip, ax
	mov	ax, es:[di+dispRowBytes]
	mov	screenRowBytes, ax
	sub	ax, targetBytes
	mov	targetSkip, ax
	cld
	jmp	word ptr es:[di+dispFromVirtual]
Finish:
	mov	ax, result
	ret
gxVirtualDisplay endp

; Store the routine for each entry in modeRecords. Runs once.
source	equ	<[bp+14h]>
x1	equ	<[bp+0Eh]>
y1	equ	<[bp+0Ch]>
pageNumber	equ	<[bp+6]>
result	equ	<[bp-2]>
rowStep	equ	<[bp-4]>
bankRow	equ	<[bp-6]>
sourceOff	equ	<[bp-0Ah]>
display	equ	<[bp-0Ch]>
planes	equ	<[bp-10h]>
rowsLeft	equ	<[bp-18h]>
targetBytes	equ	<[bp-1Ch]>
screenRowBytes	equ	<[bp-1Eh]>
sourceSkip	equ	<[bp-20h]>
targetSkip	equ	<[bp-22h]>
bank	equ	<[bp-24h]>
planeState	equ	<[bp-26h]>
sourceLastFit	equ	<[bp-28h]>
edgeMasks	equ	<[bp-2Ah]>
bitShift	equ	<[bp-2Ch]>
firstReads	equ	<[bp-30h]>
middleBytes	equ	<[bp-32h]>
lastRead	equ	<[bp-34h]>
statusPort	equ	<[bp-36h]>
retraceCheck	equ	<[bp-38h]>

InstallDrivers proc far
	xor	ax, ax
	push	ax
	call	gxGetDispStruc
	mov	bx, ax
	mov	word ptr [bx+dispFromVirtual], offset ShowCga
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowCga
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowVga256
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowHercules
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispFromVirtual], offset ShowBanked
	add	bx, DISPLAY_SIZE
	mov	byte ptr gxVdInit, 1
	retf
	; CGA. Even rows are in the first 8 KB of screen memory and odd rows in the second.
ShowCga::
	mov	bx, x1
	mov	ax, y1
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	lds	si, dword ptr sourceOff
	mov	ax, y1
	and	al, 1
	mov	bankRow, al
	mov	ax, 2000h
	sub	ax, targetBytes
	mov	rowStep, ax
	cmp	word ptr retraceCheck, 0
	je	CgaRow
	mov	dx, statusPort
CgaRetrace:
	in	al, dx
	test	al, 8
	je	CgaRetrace
CgaRow:
	mov	cx, bitShift
	cmp	byte ptr firstReads, 1
	je	CgaFirst
	lodsb
	mov	ch, al
	or	si, si
	jne	CgaFirst
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	CgaFirst
	mov	result, ax
	jmp	CgaExit
CgaFirst:
	lodsb
	mov	ah, ch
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
	cmp	si, sourceLastFit
	jbe	CgaFast
CgaMiddleByte:
	or	si, si
	jne	CgaShiftByte
	mov	dx, source[2]
	mov	ax, source
	clc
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
	or	si, si
	jne	CgaCopy
	mov	dx, source[2]
	mov	ax, source
	clc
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
	cmp	byte ptr lastRead, 0
	je	CgaStoreLast
	or	si, si
	jne	CgaReadLast
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	CgaReadLast
	mov	result, ax
	jmp	short CgaExit
CgaReadLast:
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
	or	si, si
	jne	CgaSkipSource
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	CgaSkipSource
	mov	result, ax
	jmp	short CgaExit
CgaSkipSource:
	add	si, sourceSkip
	jae	CgaNextRow
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	CgaNextRow
	mov	result, ax
	jmp	short CgaExit
CgaNextRow:
	xor	byte ptr bankRow, 1
	je	CgaEvenRow
	add	di, rowStep
	jmp	short CgaLoop
CgaEvenRow:
	sub	di, 1FB0h
	sub	di, targetBytes
CgaLoop:
	jmp	CgaRow
CgaSuccess:
	mov	word ptr result, 0
CgaExit:
	mov	ax, result
	LeaveDriver 12h
	; EGA and VGA, 16 colors or fewer. Write one plane at a time. The high byte of
	; planeState is the last plane and the low byte is the current one.
ShowPlanar::
	mov	al, 5
	mov	ah, 8
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 3
	mov	ah, 0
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
	mov	al, 2
	mov	ah, 0Fh
	mov	dx, 3C4h
	out	dx, ax
	cmp	byte ptr planes, 1
	je	PlanarAddress
	mov	word ptr planeState, 801h
	mov	al, 2
	mov	ah, 1
	mov	dx, 3C4h
	out	dx, ax
PlanarAddress:
	mov	ax, es:[di+dispPageSize]
	mov	dx, pageNumber
	mul	dx
	push	ax
	mov	bx, x1
	mov	ax, y1
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	lds	si, dword ptr sourceOff
	cmp	word ptr retraceCheck, 0
	je	PlanarRow
	mov	dx, statusPort
PlanarRetrace:
	in	al, dx
	test	al, 8
	je	PlanarRetrace
PlanarRow:
	mov	al, 8
	mov	ah, edgeMasks
	mov	dx, 3CEh
	out	dx, ax
	mov	cx, bitShift
	cmp	byte ptr firstReads, 1
	je	PlanarFirst
	lodsb
	mov	ch, al
	or	si, si
	jne	PlanarFirst
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	PlanarFirst
	mov	result, ax
	jmp	PlanarExit
PlanarFirst:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	and	es:[di], al
	inc	di
	mov	bx, middleBytes
	or	bx, bx
	je	PlanarLast
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	or	cl, cl
	jne	PlanarMiddleByte
	cmp	si, sourceLastFit
	jbe	PlanarFast
PlanarMiddleByte:
	or	si, si
	jne	PlanarShiftByte
	mov	dx, source[2]
	mov	ax, source
	clc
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
	or	si, si
	jne	PlanarCopy
	mov	dx, source[2]
	mov	ax, source
	clc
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
	mov	ah, edgeMasks[1]
	or	ah, ah
	je	PlanarRowDone
	mov	al, 8
	mov	dx, 3CEh
	out	dx, ax
	cmp	byte ptr lastRead, 0
	je	PlanarStoreLast
	or	si, si
	jne	PlanarReadLast
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	PlanarReadLast
	mov	result, ax
	jmp	short PlanarExit
PlanarReadLast:
	lodsb
PlanarStoreLast:
	mov	ah, ch
	ror	ax, cl
	and	es:[di], al
	inc	di
PlanarRowDone:
	dec	word ptr rowsLeft
	je	PlanarSuccess
	or	si, si
	jne	PlanarSkipSource
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	PlanarSkipSource
	mov	result, ax
	jmp	short PlanarExit
PlanarSkipSource:
	add	si, sourceSkip
	jae	PlanarNextRow
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	PlanarNextRow
	mov	result, ax
	jmp	short PlanarExit
PlanarNextRow:
	add	di, targetSkip
	mov	dx, planeState
	cmp	dh, 1
	je	PlanarLoop
	sub	di, screenRowBytes
	shl	dl, 1
	cmpb	dh, dl
	jae	PlanarSelect
	mov	dl, 1
	add	di, screenRowBytes
PlanarSelect:
	mov	planeState, dl
	mov	al, 2
	mov	ah, dl
	mov	dx, 3C4h
	out	dx, ax
PlanarLoop:
	jmp	PlanarRow
PlanarSuccess:
	mov	word ptr result, 0
PlanarExit:
	mov	al, 5
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 3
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
	mov	ax, result
	LeaveDriver 12h
	; VGA, 256 colors. Each pixel is one byte.
ShowVga256::
	mov	bx, x1
	mov	ax, y1
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	lds	si, dword ptr sourceOff
	mov	bx, rowsLeft
	cmp	word ptr retraceCheck, 0
	je	VgaRow
	mov	dx, statusPort
VgaRetrace:
	in	al, dx
	test	al, 8
	je	VgaRetrace
VgaRow:
	mov	cx, targetBytes
	cmp	si, sourceLastFit
	jbe	VgaFast
VgaByte:
	or	si, si
	jne	VgaCopyByte
	mov	dx, source[2]
	mov	ax, source
	clc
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
	or	si, si
	jne	VgaSkipSource
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	VgaSkipSource
	mov	result, ax
	jmp	short VgaExit
VgaSkipSource:
	add	si, sourceSkip
	jae	VgaSkipTarget
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	VgaSkipTarget
	mov	result, ax
	jmp	short VgaExit
VgaSkipTarget:
	add	di, targetSkip
	jmp	short VgaRow
VgaSuccess:
	mov	word ptr result, 0
VgaExit:
	mov	ax, result
	LeaveDriver 12h
	; Hercules. Rows are spread over four 8 KB banks.
ShowHercules::
	mov	ax, es:[di+dispPageSize]
	mov	dx, pageNumber
	mul	dx
	push	ax
	mov	bx, x1
	mov	ax, y1
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	lds	si, dword ptr sourceOff
	mov	ax, y1
	xor	ah, ah
	and	al, 3
	mov	bankRow, al
	cmp	word ptr retraceCheck, 0
	je	HercRow
	mov	dx, statusPort
HercRetrace:
	in	al, dx
	test	al, 8
	je	HercRetrace
HercRow:
	mov	cx, bitShift
	cmp	byte ptr firstReads, 1
	je	HercFirst
	lodsb
	mov	ch, al
	or	si, si
	jne	HercFirst
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	HercFirst
	mov	result, ax
	jmp	HercExit
HercFirst:
	lodsb
	mov	ah, ch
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
	cmp	si, sourceLastFit
	jbe	HercFast
HercMiddleByte:
	or	si, si
	jne	HercShiftByte
	mov	dx, source[2]
	mov	ax, source
	clc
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
	or	si, si
	jne	HercCopy
	mov	dx, source[2]
	mov	ax, source
	clc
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
	cmp	byte ptr lastRead, 0
	je	HercStoreLast
	or	si, si
	jne	HercReadLast
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	HercReadLast
	mov	result, ax
	jmp	short HercExit
HercReadLast:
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
	or	si, si
	jne	HercSkipSource
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	HercSkipSource
	mov	result, ax
	jmp	short HercExit
HercSkipSource:
	add	si, sourceSkip
	jae	HercNextRow
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	HercNextRow
	mov	result, ax
	jmp	short HercExit
HercNextRow:
	sub	di, targetBytes
	inc	byte ptr bankRow
	cmp	byte ptr bankRow, 4
	jb	HercNextBank
	sub	di, 5FA6h
	mov	byte ptr bankRow, 0
	jmp	short HercLoop
HercNextBank:
	add	di, 2000h
HercLoop:
	jmp	HercRow
HercSuccess:
	mov	word ptr result, 0
HercExit:
	mov	ax, result
	LeaveDriver 12h
	; Super VGA, 256 colors.
ShowBanked::
	mov	bx, x1
	mov	ax, y1
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bank, dl
	push	word ptr display
	push	word ptr bank
	call	gxSetXGA
	lds	si, dword ptr sourceOff
	mov	bx, rowsLeft
	cmp	word ptr retraceCheck, 0
	je	BankedRow
	mov	dx, statusPort
BankedRetrace:
	in	al, dx
	test	al, 8
	je	BankedRetrace
BankedRow:
	mov	cx, targetBytes
	cmp	si, sourceLastFit
	ja	BankedCopyByte
	cmp	di, sourceLastFit
	ja	BankedCopyByte
	jmp	short BankedFast
BankedByte:
	or	si, si
	jne	BankedTarget
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	BankedTarget
	mov	result, ax
	jmp	short BankedExit
BankedTarget:
	or	di, di
	jne	BankedCopyByte
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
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
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	BankedSkipSource
	mov	result, ax
	jmp	short BankedExit
BankedSkipSource:
	add	si, sourceSkip
	jae	BankedCheckTarget
	mov	dx, source[2]
	mov	ax, source
	clc
	call	gxBumpVirtual
	jae	BankedCheckTarget
	mov	result, ax
	jmp	short BankedExit
BankedCheckTarget:
	or	di, di
	jne	BankedSkipTarget
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
BankedSkipTarget:
	add	di, targetSkip
	jae	BankedLoop
	inc	byte ptr bank
	push	word ptr display
	push	word ptr bank
	call	gxBumpXGA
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
