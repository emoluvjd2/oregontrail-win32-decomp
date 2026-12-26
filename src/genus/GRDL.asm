; Draw lines, with one routine for each kind of display memory.
;
; grDrawLine clips the line, puts its left end first and jumps to a driver. A driver
; uses grDrawLine's variables and returns for it. The device drivers draw solid lines in
; replace mode, and the EGA one supports every operation. Everything else goes to
; PixelLine, which calls a routine for each pixel. Wide lines are made of many thin ones
; by ThickLine.
;
; All of them use the Bresenham method. The sign of a running error value decides
; whether the next step along the longer direction also moves one pixel in the shorter
; one. Each decision adds one of two constants, here called the straight and diagonal
; steps.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn grClipL:far
	extrn grWorldLocalX:far
	extrn grWorldLocalY:far
	extrn grWorldLocalYD:far
	extrn gxBumpVirtual:far
	extrn gxBumpXGA:far
	extrn gxMapVirtual:far
	extrn gxPixelAddr04:far
	extrn gxPixelAddr06:far
	extrn gxPixelAddr13:far
	extrn gxPixelAddrHGC:far
	extrn gxResetXGA:far
	extrn gxSetXGA:far

	.data
	extrn grDisps:word
	extrn grDlInit:word
	extrn grPPDJTbl:word
	extrn grPPVJTbl:word
	extrn grStatus:word
	extrn grVirts:word
	extrn gxDisp:word
	extrn gxKDisp:word

; The byte that fills a row with each color, on displays with fewer than eight bits per
; pixel. The driver sets it before every line.
colorBytes	db	4 dup (0)

	.code
	public grDrawLine
	public grLineRel
	public grLineTo
	public grMoveRel
	public grMoveTo

; Move the current position to (x, y) without drawing. Returns 0.
grMoveTo proc far uses ds es si di, x:word, y:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	StorePosition
	push	x
	call	grWorldLocalX
	mov	x, ax
	push	y
	call	grWorldLocalY
	mov	y, ax
StorePosition:
	mov	ax, x
	mov	[si+grsX], ax
	mov	ax, y
	mov	[si+grsY], ax
	mov	result, 0
	mov	ax, result
	ret
grMoveTo endp

; Move the current position by a distance. In world coordinates the rows are always
; subtracted, as if y grew upward, whatever grSetWorldOrientation chose. The columns go
; through grWorldLocalX, which converts a position and not a distance, so they are only
; right when the left edge of the world is 0.
grMoveRel proc far uses ds es si di, distanceX:word, distanceY:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	AddDistance
	push	distanceX
	call	grWorldLocalX
	mov	distanceX, ax
	push	distanceY
	call	grWorldLocalYD
	mov	distanceY, ax
AddDistance:
	mov	ax, distanceX
	add	[si+grsX], ax
	mov	ax, distanceY
	cmp	word ptr [si+grsWorld], 1
	jne	AddRows
	neg	ax
AddRows:
	add	[si+grsY], ax
	mov	result, 0
	mov	ax, result
	ret
grMoveRel endp

; Draw a line from the current position to (x, y) and move there. Returns the world
; coordinate setting, 0 or 1, and not the result of grDrawLine.
grLineTo proc far uses ds es si di, x:word, y:word
	local	result:word
	local	savedWorldMode:word
	LoadData
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	LineFromPosition
	push	x
	call	grWorldLocalX
	mov	x, ax
	push	y
	call	grWorldLocalY
	mov	y, ax
LineFromPosition:
	mov	ax, [si+grsWorld]
	mov	savedWorldMode, ax
	mov	word ptr [si+grsWorld], 0
	push	word ptr [si+grsX]
	push	word ptr [si+grsY]
	mov	ax, x
	push	ax
	mov	[si+grsX], ax
	mov	ax, y
	push	ax
	mov	[si+grsY], ax
	call	grDrawLine
	mov	ax, savedWorldMode
	mov	[si+grsWorld], ax
	mov	result, ax
	mov	ax, result
	ret
grLineTo endp

; Draw a line from the current position over a distance and move there. World distances
; and the return value behave as in grMoveRel and grLineTo.
grLineRel proc far uses ds es si di, distanceX:word, distanceY:word
	local	result:word
	local	savedWorldMode:word
	LoadData
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	LineByDistance
	push	distanceX
	call	grWorldLocalX
	mov	distanceX, ax
	push	distanceY
	call	grWorldLocalYD
	mov	distanceY, ax
LineByDistance:
	mov	dx, [si+grsWorld]
	mov	savedWorldMode, dx
	mov	word ptr [si+grsWorld], 0
	mov	ax, [si+grsX]
	push	ax
	mov	bx, [si+grsY]
	push	bx
	add	ax, distanceX
	push	ax
	mov	[si+grsX], ax
	cmp	dx, 0
	je	AddLineRows
	neg	distanceY
AddLineRows:
	add	bx, distanceY
	push	bx
	mov	[si+grsY], bx
	call	grDrawLine
	mov	ax, savedWorldMode
	mov	[si+grsWorld], ax
	mov	result, ax
	mov	ax, result
	ret
grLineRel endp

; Draw a line between two points, both included, with the current color, pattern, width
; and operation. Returns 0, also for a line that was clipped away, or -6 for a display
; Genus does not know. The ends trade places if needed so that the line runs to the
; right. PixelLine is the only driver that can leave out the first point.
grDrawLine proc far uses ds es si di, left:word, top:word, right:word, bottom:word
	local	result:word
	local	driverSpace[28]:byte
	local	rowBytes:word
	local	pageStart:word
	local	operation:word
	local	color:word
	local	firstPixel:word
	local	pattern:word
	local	halfWidth:word
	local	moreDriverSpace[33]:byte
	local	reversed:byte
	LoadData
	cld
	cmp	byte ptr grDlInit, 1
	je	DriversReady
	call	InstallDrivers
DriversReady:
	mov	reversed, 0
	mov	si, offset grStatus
	mov	ax, [si+grsLinePattern]
	mov	pattern, ax
	cmp	word ptr [si+grsWorld], 1
	jne	AddScreenOrigin
	push	left
	call	grWorldLocalX
	mov	left, ax
	push	top
	call	grWorldLocalY
	mov	top, ax
	push	right
	call	grWorldLocalX
	mov	right, ax
	push	bottom
	call	grWorldLocalY
	mov	bottom, ax
AddScreenOrigin:
	mov	ax, [si+grsScreenX]
	mov	bx, ax
	or	bx, [si+grsScreenY]
	je	OrderEnds
	mov	bx, [si+grsScreenY]
	add	left, ax
	add	top, bx
	add	right, ax
	add	bottom, bx
OrderEnds:
	mov	ax, left
	cmp	ax, right
	jle	CheckClipping
	xchg	right, ax
	mov	left, ax
	mov	ax, top
	xchg	bottom, ax
	mov	top, ax
	mov	reversed, 1
CheckClipping:
	cmp	word ptr [si+grsClipping], 1
	jne	CopySettings
	push	left
	push	top
	push	right
	push	bottom
	call	grClipL
	jae	ShiftPattern
	mov	result, 0
	jmp	DrawLineExit
; Turn the pattern to match the pixels cut off at the left. Only the count within a byte
; is used, so a pattern whose two bytes differ can end up shifted by eight pixels.
ShiftPattern:
	cmp	ax, left
	je	StoreClipped
	push	cx
	mov	cl, byte ptr left
	sub	cl, al
	and	cl, 7
	ror	pattern, cl
	pop	cx
StoreClipped:
	mov	left, ax
	mov	top, bx
	mov	right, cx
	mov	bottom, dx
CopySettings:
	mov	ax, [si+grsOperation]
	mov	operation, ax
	mov	ax, [si+grsColor]
	mov	color, ax
	mov	ax, [si+grsFirstPixel]
	mov	firstPixel, ax
	mov	ax, [si+grsLineWidth]
	shr	ax, 1
	mov	halfWidth, ax
	cmp	word ptr [si+grsTarget], 1
	jne	ScreenDevice
	mov	dx, [si+grsKind]
	mov	si, offset grVirts
	jmp	short FindDevice
ScreenDevice:
	mov	si, offset grDisps
	mov	dx, gxKDisp
	cmp	dx, 0
	jb	UnknownDevice
	cmp	dx, 10h
	jbe	FindDevice
UnknownDevice:
	mov	result, -6
	jmp	short DrawLineExit
; Patterned lines need PixelLine, except for one case that EgaLine can draw itself.
FindDevice:
	mov	ax, DEVICE_SIZE
	mul	dx
	add	si, ax
	cmp	halfWidth, 0
	jne	UseThickLine
	cmp	pattern, -1
	je	CallDriver
	mov	ax, top
	cmp	ax, bottom
	jne	UsePixelLine
	mov	ax, [si+devDrawLine]
	cmp	ax, offset EgaLine
	jne	UsePixelLine
	mov	ax, pattern
	cmpb	ah, al
	jne	UsePixelLine
CallDriver:
	mov	ax, [si+devRowBytes]
	mov	rowBytes, ax
	jmp	dword ptr [si+devDrawLine]
UseThickLine:
	FarJump	ThickLine
UsePixelLine:
	FarJump	PixelLine
	mov	result, ax
DrawLineExit:
	mov	ax, result
	ret
grDrawLine endp

; Store the drivers in the device tables on the first call. The name is ours.
InstallDrivers proc far
	mov	bx, offset grDisps
	mov	word ptr [bx+devDrawLine], offset Cga4Line
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset Cga2Line
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset EgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset EgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset MonoLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset EgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset MonoLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset EgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset VgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset HerculesLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset SvgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset EgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset SvgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset SvgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset EgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset SvgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset SvgaLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	bx, offset grVirts
	mov	word ptr [bx+devDrawLine], offset VirtualLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset VirtualLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset VirtualLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	word ptr [bx+devDrawLine], offset VirtualLine
	mov	word ptr [bx+devDrawLine+2], @code
	add	bx, DEVICE_SIZE
	mov	byte ptr grDlInit, 1
	retf
InstallDrivers endp

; Draw a line wider than one pixel. Horizontal and vertical lines become a stack of thin
; lines. Others are followed step by step, with a short stroke across the line at each
; step. Half the width goes on each side of the center, so widths 2 and 3 look the same.
; The name is ours.

; Variables of grDrawLine, which every driver below shares. Some offsets have other uses
; in ThickLine, and those names follow.
x1	equ	<[bp+0Ch]>
y1	equ	<[bp+0Ah]>
x2	equ	<[bp+8]>
y2	equ	<[bp+6]>
result	equ	<[bp-2]>
otherStep	equ	<[bp-0Ah]>
rowStep	equ	<[bp-16h]>
straightStep	equ	<[bp-18h]>
diagonalStep	equ	<[bp-1Ah]>
steep	equ	<[bp-1Ch]>
bank	equ	<[bp-1Eh]>
rowBytes	equ	<[bp-20h]>
pageStart	equ	<[bp-22h]>
operation	equ	<[bp-24h]>
color	equ	<[bp-26h]>
firstPixel	equ	<[bp-28h]>
pattern	equ	<[bp-2Ah]>
halfWidth	equ	<[bp-2Ch]>
reversed	equ	<[bp-4Eh]>

distanceX	equ	<[bp-4]>
distanceY	equ	<[bp-6]>
longest	equ	<[bp-8]>
stepX	equ	<[bp-0Ch]>
stepY	equ	<[bp-0Eh]>
moved	equ	<[bp-10h]>
currentX	equ	<[bp-12h]>
currentY	equ	<[bp-14h]>
savedPattern	equ	<[bp-2Eh]>
savedWidth	equ	<[bp-30h]>
savedScreenX	equ	<[bp-32h]>
savedScreenY	equ	<[bp-34h]>
savedWorld	equ	<[bp-44h]>

ThickLine proc far
	mov	si, offset grStatus
	mov	ax, [si+grsWorld]
	mov	savedWorld, ax
	mov	word ptr [si+grsWorld], 0
	mov	ax, [si+grsScreenX]
	mov	savedScreenX, ax
	mov	ax, [si+grsScreenY]
	mov	savedScreenY, ax
	mov	word ptr [si+grsScreenX], 0
	mov	word ptr [si+grsScreenY], 0
	mov	ax, [si+grsLinePattern]
	mov	savedPattern, ax
	mov	ax, [si+grsLineWidth]
	mov	savedWidth, ax
	mov	word ptr [si+grsLineWidth], 1
	mov	ax, x2
	sub	ax, x1
	mov	bx, ax
	or	bx, bx
	jge	ThickHaveDistanceX
	neg	bx
ThickHaveDistanceX:
	mov	distanceX, bx
	or	ax, ax
	je	ThickVertical
	jl	ThickLeft
	mov	ax, 1
	jmp	short ThickHaveStepX
ThickLeft:
	mov	ax, -1
	jmp	short ThickHaveStepX
ThickVertical:
	mov	di, halfWidth
	neg	di
ThickNextColumn:
	mov	ax, x1
	add	ax, di
	push	ax
	push	word ptr y1
	push	ax
	push	word ptr y2
	call	grDrawLine
	inc	di
	cmp	di, halfWidth
	jle	ThickNextColumn
	jmp	ThickRestore
ThickHaveStepX:
	mov	stepX, ax
	mov	ax, y2
	sub	ax, y1
	mov	bx, ax
	or	bx, bx
	jge	ThickHaveDistanceY
	neg	bx
ThickHaveDistanceY:
	mov	distanceY, bx
	or	ax, ax
	je	ThickHorizontal
	jl	ThickUp
	mov	ax, 1
	jmp	short ThickHaveStepY
ThickUp:
	mov	ax, -1
	jmp	short ThickHaveStepY
ThickHorizontal:
	mov	di, halfWidth
	neg	di
ThickNextRow:
	push	word ptr x1
	mov	bx, y1
	add	bx, di
	push	bx
	push	word ptr x2
	push	bx
	call	grDrawLine
	inc	di
	cmp	di, halfWidth
	jle	ThickNextRow
	jmp	ThickRestore
ThickHaveStepY:
	mov	stepY, ax
	mov	ax, distanceY
	cmp	ax, distanceX
	ja	ThickHaveLongest
	mov	ax, distanceX
ThickHaveLongest:
	mov	longest, ax
	cmp	word ptr operation, 0
	jne	ThickBrush
	jmp	short ThickBrush

; Nothing reaches this older method, which drew parallel copies of the whole line.
	mov	ax, distanceX
	cmp	ax, distanceY
	ja	ThickOffsetRows
	mov	si, halfWidth
	neg	si
	xor	di, di
	mov	word ptr distanceX, 1
	jmp	short ThickParallel
ThickOffsetRows:
	xor	si, si
	mov	di, halfWidth
	neg	di
	mov	word ptr distanceX, 0
ThickParallel:
	mov	ax, x1
	add	ax, si
	push	ax
	mov	ax, y1
	add	ax, di
	push	ax
	mov	ax, x2
	add	ax, si
	push	ax
	mov	ax, y2
	add	ax, di
	push	ax
	call	grDrawLine
	cmp	word ptr distanceX, 1
	jne	ThickParallelRow
	inc	si
	cmp	si, halfWidth
	jle	ThickParallel
	jmp	ThickRestore
ThickParallelRow:
	inc	di
	cmp	di, halfWidth
	jl	ThickParallel
	jmp	ThickRestore
; Follow the line with a solid brush. The pattern decides which steps leave a stroke.
ThickBrush:
	mov	word ptr [si+grsLinePattern], -1
	mov	ax, x1
	mov	currentX, ax
	mov	ax, y1
	mov	currentY, ax
	xor	si, si
	xor	di, di
	mov	cx, longest
	inc	cx
ThickNextStep:
	add	si, distanceX
	add	di, distanceY
	mov	word ptr moved, 0
	cmp	si, longest
	jle	ThickCheckY
	mov	word ptr moved, 1
	sub	si, longest
	mov	ax, stepX
	add	currentX, ax
ThickCheckY:
	cmp	di, longest
	jle	ThickCheckMoved
	mov	word ptr moved, 1
	sub	di, longest
	mov	ax, stepY
	add	currentY, ax
ThickCheckMoved:
	cmp	word ptr moved, 1
	jne	ThickCountStep
	rol	word ptr pattern, 1
	jae	ThickCountStep
	mov	dx, halfWidth
	mov	ax, distanceX
	cmp	ax, distanceY
	jl	ThickStrokeAcross
	push	cx
	push	word ptr currentX
	mov	ax, currentY
	sub	ax, dx
	push	ax
	push	word ptr currentX
	mov	ax, currentY
	add	ax, dx
	push	ax
	call	grDrawLine
	pop	cx
	jmp	short ThickCountStep
ThickStrokeAcross:
	push	cx
	mov	ax, currentX
	sub	ax, dx
	push	ax
	push	word ptr currentY
	mov	ax, currentX
	add	ax, dx
	push	ax
	push	word ptr currentY
	call	grDrawLine
	pop	cx
ThickCountStep:
	dec	cx
	je	ThickRestore
	jmp	short ThickNextStep
ThickRestore:
	mov	bx, offset grStatus
	mov	ax, savedWorld
	mov	[bx+grsWorld], ax
	mov	ax, savedScreenX
	mov	[bx+grsScreenX], ax
	mov	ax, savedScreenY
	mov	[bx+grsScreenY], ax
	mov	ax, savedPattern
	mov	[bx+grsLinePattern], ax
	mov	ax, savedWidth
	mov	[bx+grsLineWidth], ax
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
ThickLine endp

; Draw a line one pixel at a time through the display's pixel routine, which handles
; every operation. The line pattern is rotated once per pixel and draws where the top
; bit is 1. If firstPixel is 0, the point the caller gave first is left out. After
; grDrawLine has exchanged the ends, that is the last pixel. The name is ours.
diagonalChange	equ	<[bp-46h]>
straightChange	equ	<[bp-48h]>
pixelSegment	equ	<[bp-4Ah]>
pixelRoutine	equ	<[bp-4Ch]>

PixelLine proc far
	mov	si, offset grStatus
	cmp	word ptr [si+grsTarget], 1
	jne	PixelScreenRoutine
	mov	ax, [si+grsKind]
	mov	si, offset grPPVJTbl
	jmp	short PixelRoutineChosen
PixelScreenRoutine:
	mov	si, offset grPPDJTbl
	mov	ax, gxDisp
PixelRoutineChosen:
	shl	ax, 1
	shl	ax, 1
	add	si, ax
	mov	ax, y2
	cmp	ax, y1
	jne	PixelSloped
	mov	ax, [si]
	mov	pixelRoutine, ax
	mov	ax, [si+2]
	mov	pixelSegment, ax
	mov	es, color
	mov	ds, y1
	mov	di, x1
	mov	si, pattern
	cmp	word ptr firstPixel, 1
	je	PixelRowPattern
	cmp	byte ptr reversed, 1
	jne	PixelRowNext
	dec	word ptr x2
; ES holds the color and DS the row here.
PixelRowPattern:
	rol	si, 1
	jae	PixelRowNext
	push	di
	push	ds
	push	es
	call	dword ptr pixelRoutine
PixelRowNext:
	inc	di
	cmp	di, x2
	jle	PixelRowPattern
	jmp	PixelDone
PixelSloped:
	mov	ax, x2
	sub	ax, x1
	jns	PixelOrdered
	neg	ax
	mov	bx, x1
	xchg	x2, bx
	mov	x1, bx
	mov	bx, y1
	xchg	y2, bx
	mov	y1, bx
PixelOrdered:
	mov	bx, y2
	sub	bx, y1
	jns	PixelDown
	jmp	PixelUp
PixelDown:
	cmp	ax, bx
	jl	PixelDownSteepStart
	shl	bx, 1
	mov	straightChange, bx
	mov	dx, bx
	sub	dx, ax
	mov	cx, dx
	sub	cx, ax
	mov	diagonalChange, cx
	mov	cx, ax
	inc	cx
	mov	bx, si
	mov	si, x1
	mov	di, y1
	cmp	word ptr firstPixel, 1
	je	PixelDownFlat
	cmp	byte ptr reversed, 1
	jne	PixelDownFlatStep
	dec	cx
PixelDownFlat:
	rol	word ptr pattern, 1
	jae	PixelDownFlatStep
	push	bx
	push	cx
	push	dx
	push	si
	push	di
	push	word ptr color
	call	dword ptr [bx]
	pop	dx
	pop	cx
	pop	bx
PixelDownFlatStep:
	inc	si
	or	dx, dx
	jns	PixelDownFlatRow
	add	dx, straightChange
	loop	PixelDownFlat
	jmp	PixelDone
PixelDownFlatRow:
	inc	di
	add	dx, diagonalChange
	loop	PixelDownFlat
	jmp	PixelDone
PixelDownSteepStart:
	shl	ax, 1
	mov	straightChange, ax
	mov	dx, ax
	sub	dx, bx
	mov	cx, dx
	sub	cx, bx
	mov	diagonalChange, cx
	mov	cx, bx
	inc	cx
	mov	bx, si
	mov	si, x1
	mov	di, y1
	cmp	word ptr firstPixel, 1
	je	PixelDownSteep
	cmp	byte ptr reversed, 1
	jne	PixelDownSteepStep
	dec	cx
PixelDownSteep:
	rol	word ptr pattern, 1
	jae	PixelDownSteepStep
	push	bx
	push	cx
	push	dx
	push	si
	push	di
	push	word ptr color
	call	dword ptr [bx]
	pop	dx
	pop	cx
	pop	bx
PixelDownSteepStep:
	inc	di
	or	dx, dx
	jns	PixelDownSteepColumn
	add	dx, straightChange
	loop	PixelDownSteep
	jmp	PixelDone
PixelDownSteepColumn:
	inc	si
	add	dx, diagonalChange
	loop	PixelDownSteep
	jmp	PixelDone
PixelUp:
	neg	bx
	cmp	bx, ax
	jge	PixelUpSteepStart
	shl	bx, 1
	mov	straightChange, bx
	mov	dx, bx
	sub	dx, ax
	mov	cx, dx
	sub	cx, ax
	mov	diagonalChange, cx
	mov	cx, ax
	inc	cx
	mov	bx, si
	mov	si, x1
	mov	di, y1
	cmp	word ptr firstPixel, 1
	je	PixelUpFlat
	cmp	byte ptr reversed, 1
	jne	PixelUpFlatStep
	dec	cx
PixelUpFlat:
	rol	word ptr pattern, 1
	jae	PixelUpFlatStep
	push	bx
	push	cx
	push	dx
	push	si
	push	di
	push	word ptr color
	call	dword ptr [bx]
	pop	dx
	pop	cx
	pop	bx
PixelUpFlatStep:
	inc	si
	or	dx, dx
	jns	PixelUpFlatRow
	add	dx, straightChange
	loop	PixelUpFlat
	jmp	short PixelDone
PixelUpFlatRow:
	dec	di
	add	dx, diagonalChange
	loop	PixelUpFlat
	jmp	short PixelDone
PixelUpSteepStart:
	shl	ax, 1
	mov	straightChange, ax
	mov	dx, ax
	sub	dx, bx
	mov	cx, dx
	sub	cx, bx
	mov	diagonalChange, cx
	mov	cx, bx
	inc	cx
	mov	bx, si
	mov	si, x1
	mov	di, y1
	cmp	word ptr firstPixel, 1
	je	PixelUpSteep
	cmp	byte ptr reversed, 1
	jne	PixelUpSteepStep
	dec	cx
PixelUpSteep:
	rol	word ptr pattern, 1
	jae	PixelUpSteepStep
	push	bx
	push	cx
	push	dx
	push	si
	push	di
	push	word ptr color
	call	dword ptr [bx]
	pop	dx
	pop	cx
	pop	bx
PixelUpSteepStep:
	dec	di
	or	dx, dx
	jns	PixelUpSteepColumn
	add	dx, straightChange
	loop	PixelUpSteep
	jmp	short PixelDone
PixelUpSteepColumn:
	inc	si
	add	dx, diagonalChange
	loop	PixelUpSteep
PixelDone:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
PixelLine endp

; CGA, 320 by 200 with 4 colors. Even rows are in the first 8 KB and odd rows in the
; second, so the step to the next row alternates between two values. SI holds the one to
; use now and otherStep the other. The name is ours.
Cga4Line proc far
	cmp	word ptr operation, 0
	je	Cga4Solid
	FarJump	PixelLine
Cga4Solid:
	mov	byte ptr colorBytes, 0
	mov	byte ptr colorBytes+1, 55h
	mov	byte ptr colorBytes+2, 0AAh
	mov	byte ptr colorBytes+3, 0FFh
	and	byte ptr color, 3
	mov	si, 2000h
	mov	di, 0E050h
	mov	cx, x2
	sub	cx, x1
	je	Cga4Vertical
	mov	bx, y2
	sub	bx, y1
	jne	Cga4Sloped
	jmp	Cga4Horizontal
Cga4Sloped:
	jns	Cga4Down
	neg	bx
	neg	si
	neg	di
	xchg	si, di
Cga4Down:
	mov	otherStep, di
	mov	word ptr steep, 0
	cmp	bx, cx
	jle	Cga4Steps
	mov	word ptr steep, 1
	xchg	bx, cx
Cga4Steps:
	shl	bx, 1
	mov	straightStep, bx
	sub	bx, cx
	mov	di, bx
	sub	bx, cx
	mov	diagonalStep, bx
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	gxPixelAddr04
	mov	al, color
	shl	ax, cl
	mov	dx, ax
	not	dh
	pop	cx
	inc	cx
	test	bx, 2000h
	je	Cga4ChooseLoop
	xchg	otherStep, si
Cga4ChooseLoop:
	cmp	word ptr steep, 0
	jne	Cga4GoSteep
	jmp	Cga4LoadByte
Cga4GoSteep:
	jmp	Cga4SteepPixel
Cga4Vertical:
	mov	ax, y1
	mov	bx, y2
	mov	cx, bx
	sub	cx, ax
	jge	Cga4VerticalCount
	neg	cx
	mov	ax, bx
Cga4VerticalCount:
	inc	cx
	mov	bx, x1
	push	cx
	call	gxPixelAddr04
	mov	al, color
	shl	ax, cl
	not	ah
	pop	cx
	test	bx, si
	je	Cga4VerticalRow
	xchg	si, di
; SI and DI alternate as the step to the next row.
Cga4VerticalRow:
	and	es:[bx], ah
	or	es:[bx], al
	add	bx, si
	xchg	si, di
	loop	Cga4VerticalRow
	jmp	Cga4Done
Cga4Horizontal:
	mov	ax, y1
	mov	bx, x1
	call	gxPixelAddr04
	mov	di, bx
	mov	dh, ah
	not	dh
	mov	dl, 0FFh
	shl	dh, cl
	not	dh
	mov	cx, x2
	and	cl, 3
	xor	cl, 3
	shl	cl, 1
	shl	dl, cl
	mov	ax, x2
	mov	bx, x1
	mov	cl, 2
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, offset colorBytes
	mov	al, color
	xlat
	or	dh, dh
	js	Cga4MiddleBytes
	or	cx, cx
	jne	Cga4FirstByte
	and	dl, dh
	jmp	short Cga4LastByte
Cga4FirstByte:
	mov	ah, al
	and	ah, dh
	not	dh
	and	es:[di], dh
	or	es:[di], ah
	inc	di
	dec	cx
Cga4MiddleBytes:
	rep stosb
Cga4LastByte:
	and	al, dl
	not	dl
	and	es:[di], dl
	or	es:[di], al
	jmp	short Cga4Done
Cga4LoadByte:
	mov	ah, es:[bx]
Cga4NextPixel:
	and	ah, dh
	or	ah, dl
	ror	dl, 1
	ror	dl, 1
	ror	dh, 1
	ror	dh, 1
	jae	Cga4NextByte
	or	di, di
	jns	Cga4StepRow
	add	di, straightStep
	loop	Cga4NextPixel
	mov	es:[bx], ah
	jmp	short Cga4Done
Cga4StepRow:
	add	di, diagonalStep
	mov	es:[bx], ah
	add	bx, si
	xchg	otherStep, si
	loop	Cga4LoadByte
	jmp	short Cga4Done
Cga4NextByte:
	mov	es:[bx], ah
	inc	bx
	or	di, di
	jns	Cga4NextByteRow
	add	di, straightStep
	loop	Cga4LoadByte
	jmp	short Cga4Done
Cga4NextByteRow:
	add	di, diagonalStep
	add	bx, si
	xchg	otherStep, si
	loop	Cga4LoadByte
	jmp	short Cga4Done
Cga4SteepPixel:
	and	es:[bx], dh
	or	es:[bx], dl
	add	bx, si
	xchg	otherStep, si
	or	di, di
	jns	Cga4SteepColumn
	add	di, straightStep
	loop	Cga4SteepPixel
	jmp	short Cga4Done
; Moving the mask past the end of a byte clears the carry. Inverting the carry then adds
; 1 to the address.
Cga4SteepColumn:
	add	di, diagonalStep
	ror	dl, 1
	ror	dl, 1
	ror	dh, 1
	ror	dh, 1
	cmc
	adc	bx, 0
	loop	Cga4SteepPixel
Cga4Done:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
Cga4Line endp

; CGA, 640 by 200 with 2 colors. The rows are arranged as in Cga4Line. The name is ours.
Cga2Line proc far
	cmp	word ptr operation, 0
	je	Cga2Solid
	FarJump	PixelLine
Cga2Solid:
	mov	byte ptr colorBytes, 0
	mov	byte ptr colorBytes+1, 0FFh
	and	byte ptr color, 1
	mov	si, 2000h
	mov	di, 0E050h
	mov	cx, x2
	sub	cx, x1
	je	Cga2Vertical
	mov	bx, y2
	sub	bx, y1
	jne	Cga2Sloped
	jmp	Cga2Horizontal
Cga2Sloped:
	jns	Cga2Down
	neg	bx
	neg	si
	neg	di
	xchg	si, di
Cga2Down:
	mov	otherStep, di
	mov	word ptr steep, 0
	cmp	bx, cx
	jle	Cga2Steps
	mov	word ptr steep, 1
	xchg	bx, cx
Cga2Steps:
	shl	bx, 1
	mov	straightStep, bx
	sub	bx, cx
	mov	di, bx
	sub	bx, cx
	mov	diagonalStep, bx
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	gxPixelAddr06
	mov	al, color
	shl	ax, cl
	mov	dx, ax
	not	dh
	pop	cx
	inc	cx
	test	bx, 2000h
	je	Cga2ChooseLoop
	xchg	otherStep, si
Cga2ChooseLoop:
	cmp	word ptr steep, 0
	jne	Cga2GoSteep
	jmp	Cga2LoadByte
Cga2GoSteep:
	jmp	Cga2SteepPixel
Cga2Vertical:
	mov	ax, y1
	mov	bx, y2
	mov	cx, bx
	sub	cx, ax
	jge	Cga2VerticalCount
	neg	cx
	mov	ax, bx
Cga2VerticalCount:
	inc	cx
	mov	bx, x1
	push	cx
	call	gxPixelAddr06
	mov	al, color
	shl	ax, cl
	not	ah
	pop	cx
	test	bx, si
	je	Cga2VerticalColor
	xchg	si, di
Cga2VerticalColor:
	test	al, al
	je	Cga2VerticalClear
Cga2VerticalSet:
	or	es:[bx], al
	add	bx, si
	xchg	si, di
	loop	Cga2VerticalSet
	jmp	short Cga2VerticalDone
Cga2VerticalClear:
	and	es:[bx], ah
	add	bx, si
	xchg	si, di
	loop	Cga2VerticalClear
Cga2VerticalDone:
	jmp	Cga2Done
Cga2Horizontal:
	mov	ax, y1
	mov	bx, x1
	call	gxPixelAddr06
	mov	di, bx
	mov	dh, ah
	not	dh
	mov	dl, 0FFh
	shl	dh, cl
	not	dh
	mov	cx, x2
	and	cl, 7
	xor	cl, 7
	shl	dl, cl
	mov	ax, x2
	mov	bx, x1
	mov	cl, 3
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, offset colorBytes
	mov	al, color
	xlat
	or	dh, dh
	js	Cga2MiddleBytes
	or	cx, cx
	jne	Cga2FirstByte
	and	dl, dh
	jmp	short Cga2LastByte
Cga2FirstByte:
	mov	ah, al
	and	ah, dh
	not	dh
	and	es:[di], dh
	or	es:[di], ah
	inc	di
	dec	cx
Cga2MiddleBytes:
	rep stosb
Cga2LastByte:
	and	al, dl
	not	dl
	and	es:[di], dl
	or	es:[di], al
	jmp	short Cga2Done
Cga2LoadByte:
	mov	ah, es:[bx]
Cga2NextPixel:
	and	ah, dh
	or	ah, dl
	ror	dl, 1
	ror	dh, 1
	jae	Cga2NextByte
	or	di, di
	jns	Cga2StepRow
	add	di, straightStep
	loop	Cga2NextPixel
	mov	es:[bx], ah
	jmp	short Cga2Done
Cga2StepRow:
	add	di, diagonalStep
	mov	es:[bx], ah
	add	bx, si
	xchg	otherStep, si
	loop	Cga2LoadByte
	jmp	short Cga2Done
Cga2NextByte:
	mov	es:[bx], ah
	inc	bx
	or	di, di
	jns	Cga2NextByteRow
	add	di, straightStep
	loop	Cga2LoadByte
	jmp	short Cga2Done
Cga2NextByteRow:
	add	di, diagonalStep
	add	bx, si
	xchg	otherStep, si
	loop	Cga2LoadByte
	jmp	short Cga2Done
Cga2SteepPixel:
	and	es:[bx], dh
	or	es:[bx], dl
	add	bx, si
	xchg	otherStep, si
	or	di, di
	jns	Cga2SteepColumn
	add	di, straightStep
	loop	Cga2SteepPixel
	jmp	short Cga2Done
Cga2SteepColumn:
	add	di, diagonalStep
	ror	dl, 1
	ror	dh, 1
	cmc
	adc	bx, 0
	loop	Cga2SteepPixel
Cga2Done:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
Cga2Line endp

; Hercules, 720 by 348. The rows are in four groups 8 KB apart. Adding 8 KB reaches the
; next row until the offset passes 32 KB, and otherStep then returns to the first group.
; The name is ours.
HerculesLine proc far
	cmp	word ptr operation, 0
	je	HerculesSolid
	FarJump	PixelLine
HerculesSolid:
	mov	byte ptr colorBytes, 0
	mov	byte ptr colorBytes+1, 0FFh
	and	byte ptr color, 1
	mov	si, offset grStatus
	mov	ax, [si+grsPageStart]
	mov	pageStart, ax
	mov	si, 2000h
	mov	di, 805Ah
	mov	cx, x2
	sub	cx, x1
	je	HerculesVertical
	mov	bx, y2
	sub	bx, y1
	jne	HerculesSloped
	jmp	HerculesHorizontal
HerculesSloped:
	jns	HerculesDown
	neg	bx
	neg	si
	neg	di
HerculesDown:
	mov	otherStep, di
	mov	word ptr steep, 0
	cmp	bx, cx
	jle	HerculesSteps
	mov	word ptr steep, 1
	xchg	bx, cx
HerculesSteps:
	shl	bx, 1
	mov	straightStep, bx
	sub	bx, cx
	mov	di, bx
	sub	bx, cx
	mov	diagonalStep, bx
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	gxPixelAddrHGC
	add	bx, pageStart
	mov	al, color
	shl	ax, cl
	mov	dx, ax
	not	dh
	pop	cx
	inc	cx
	cmp	word ptr steep, 0
	jne	HerculesGoSteep
	jmp	HerculesLoadByte
HerculesGoSteep:
	jmp	HerculesSteepPixel
HerculesVertical:
	mov	ax, y1
	mov	bx, y2
	mov	cx, bx
	sub	cx, ax
	jge	HerculesVerticalCount
	neg	cx
	mov	ax, bx
HerculesVerticalCount:
	inc	cx
	mov	bx, x1
	push	cx
	call	gxPixelAddrHGC
	add	bx, pageStart
	mov	al, color
	shl	ax, cl
	not	ah
	pop	cx
	test	al, al
	je	HerculesVerticalClear
HerculesVerticalSet:
	or	es:[bx], al
	add	bx, si
	jns	HerculesVerticalSetNext
	add	bx, di
HerculesVerticalSetNext:
	loop	HerculesVerticalSet
	jmp	short HerculesVerticalDone
HerculesVerticalClear:
	and	es:[bx], ah
	add	bx, si
	jns	HerculesVerticalClearNext
	add	bx, di
HerculesVerticalClearNext:
	loop	HerculesVerticalClear
HerculesVerticalDone:
	jmp	HerculesDone
HerculesHorizontal:
	mov	ax, y1
	mov	bx, x1
	call	gxPixelAddrHGC
	add	bx, pageStart
	mov	di, bx
	mov	dh, ah
	not	dh
	mov	dl, 0FFh
	shl	dh, cl
	not	dh
	mov	cx, x2
	and	cl, 7
	xor	cl, 7
	shl	dl, cl
	mov	ax, x2
	mov	bx, x1
	mov	cl, 3
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, offset colorBytes
	mov	al, color
	xlat
	or	dh, dh
	js	HerculesMiddleBytes
	or	cx, cx
	jne	HerculesFirstByte
	and	dl, dh
	jmp	short HerculesLastByte
HerculesFirstByte:
	mov	ah, al
	and	ah, dh
	not	dh
	and	es:[di], dh
	or	es:[di], ah
	inc	di
	dec	cx
HerculesMiddleBytes:
	rep stosb
HerculesLastByte:
	and	al, dl
	not	dl
	and	es:[di], dl
	or	es:[di], al
	jmp	short HerculesDone
HerculesLoadByte:
	mov	ah, es:[bx]
HerculesNextPixel:
	and	ah, dh
	or	ah, dl
	ror	dl, 1
	ror	dh, 1
	jae	HerculesNextByte
	or	di, di
	jns	HerculesStepRow
	add	di, straightStep
	loop	HerculesNextPixel
	mov	es:[bx], ah
	jmp	short HerculesDone
HerculesStepRow:
	add	di, diagonalStep
	mov	es:[bx], ah
	add	bx, si
	jns	HerculesStepRowNext
	add	bx, otherStep
HerculesStepRowNext:
	loop	HerculesLoadByte
	jmp	short HerculesDone
HerculesNextByte:
	mov	es:[bx], ah
	inc	bx
	or	di, di
	jns	HerculesNextByteRow
	add	di, straightStep
	loop	HerculesLoadByte
	jmp	short HerculesDone
HerculesNextByteRow:
	add	di, diagonalStep
	add	bx, si
	jns	HerculesNextByteRowNext
	add	bx, otherStep
HerculesNextByteRowNext:
	loop	HerculesLoadByte
	jmp	short HerculesDone
HerculesSteepPixel:
	and	es:[bx], dh
	or	es:[bx], dl
	add	bx, si
	jns	HerculesSteepStep
	add	bx, otherStep
HerculesSteepStep:
	or	di, di
	jns	HerculesSteepColumn
	add	di, straightStep
	loop	HerculesSteepPixel
	jmp	short HerculesDone
HerculesSteepColumn:
	add	di, diagonalStep
	ror	dl, 1
	ror	dh, 1
	cmc
	adc	bx, 0
	loop	HerculesSteepPixel
HerculesDone:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
HerculesLine endp

; Find the pixel at column BX of row AX on an EGA or VGA screen with eight pixels per
; byte. Returns its address in ES:BX, a mask of 1 in AH and in CL the shift that moves
; the mask to the pixel. The name is ours.
EgaPixelAddr proc far
	push	si
	mov	cl, bl
	push	dx
	mov	dx, rowBytes
	mul	dx
	pop	dx
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	mov	si, offset grStatus
	add	bx, [si+grsPageStart]
	push	dx
	mov	dx, 0A000h
	mov	es, dx
	pop	dx
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	pop	si
	retf
EgaPixelAddr endp

; EGA and VGA with 16 colors. The set/reset registers supply the color, the bit mask
; register chooses the pixels and the function register applies the operation. This
; driver also draws horizontal lines whose pattern repeats every eight pixels. The name
; is ours.
EgaLine proc far
	mov	dx, 3CEh
	mov	ah, color
	xor	al, al
	out	dx, ax
	mov	ax, 0F01h
	out	dx, ax
	mov	ah, operation
	mov	cl, 3
	shl	ah, cl
	mov	al, 3
	out	dx, ax
	mov	si, rowBytes
	mov	cx, x2
	sub	cx, x1
	jne	EgaCheckRows
	mov	bx, y1
	cmp	bx, y2
	je	EgaCheckRows
	je	EgaVertical			; never true, JNE was probably meant
EgaCheckRows:
	mov	bx, y2
	sub	bx, y1
	je	EgaHorizontal
	jns	EgaDown
	neg	bx
	neg	si
EgaDown:
	mov	rowStep, si
	mov	word ptr steep, 0
	cmp	bx, cx
	jle	EgaSteps
	mov	word ptr steep, 1
	xchg	bx, cx
EgaSteps:
	shl	bx, 1
	mov	straightStep, bx
	sub	bx, cx
	mov	si, bx
	sub	bx, cx
	mov	diagonalStep, bx
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	EgaPixelAddr
	mov	di, bx
	shl	ah, cl
	mov	bl, ah
	mov	al, 8
	pop	cx
	inc	cx
	cmp	word ptr steep, 0
	jne	EgaGoSteep
	jmp	EgaNewByte
EgaGoSteep:
	jmp	EgaSteep
; Fast vertical lines. Nothing reaches this code, because the test above is wrong.
EgaVertical:
	mov	ax, y1
	mov	bx, y2
	mov	cx, bx
	sub	cx, ax
	jge	EgaVerticalCount
	neg	cx
	mov	ax, bx
EgaVerticalCount:
	inc	cx
	mov	bx, x1
	push	cx
	call	EgaPixelAddr
	shl	ah, cl
	mov	al, 8
	out	dx, ax
	pop	cx
EgaVerticalRow:
	or	es:[bx], al
	add	bx, si
	loop	EgaVerticalRow
	jmp	EgaDone
; Reading a byte fills the latches with all four planes. Writing any value back then
; changes only the pixels in the bit mask, so MOVSB with equal addresses is enough.
EgaHorizontal:
	push	ds
	mov	cx, x1
	and	cx, 7
	ror	byte ptr pattern, cl
	mov	ax, y1
	mov	bx, x1
	call	EgaPixelAddr
	mov	di, bx
	mov	dh, ah
	not	dh
	shl	dh, cl
	not	dh
	and	dh, pattern
	mov	cx, x2
	and	cl, 7
	xor	cl, 7
	mov	dl, 0FFh
	shl	dl, cl
	and	dl, pattern
	mov	ax, x2
	mov	bx, x1
	mov	cl, 3
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, dx
	mov	dx, 3CEh
	mov	al, 8
	push	es
	pop	ds
	mov	si, di
	or	bh, bh
	js	EgaMiddleBytes
	or	cx, cx
	jne	EgaFirstByte
	and	bl, bh
	jmp	short EgaLastByte
EgaFirstByte:
	mov	ah, bh
	out	dx, ax
	movsb
	dec	cx
EgaMiddleBytes:
	mov	ah, pattern
	out	dx, ax
	rep movsb
EgaLastByte:
	mov	ah, bl
	out	dx, ax
	movsb
	pop	ds
	jmp	short EgaDone
EgaNewByte:
	mov	ah, bl
EgaNextPixel:
	or	ah, bl
	ror	bl, 1
	jb	EgaNextByte
	or	si, si
	jns	EgaStepRow
	add	si, straightStep
	loop	EgaNextPixel
	out	dx, ax
	or	es:[di], al
	jmp	short EgaDone
EgaStepRow:
	add	si, diagonalStep
	out	dx, ax
	or	es:[di], al
	add	di, rowStep
	loop	EgaNewByte
	jmp	short EgaDone
EgaNextByte:
	out	dx, ax
	or	es:[di], al
	inc	di
	or	si, si
	jns	EgaNextByteRow
	add	si, straightStep
	loop	EgaNewByte
	jmp	short EgaDone
EgaNextByteRow:
	add	si, diagonalStep
	add	di, rowStep
	loop	EgaNewByte
	jmp	short EgaDone
EgaSteep:
	mov	bx, rowStep
EgaSteepPixel:
	out	dx, ax
	or	es:[di], al
	add	di, bx
	or	si, si
	jns	EgaSteepColumn
	add	si, straightStep
	loop	EgaSteepPixel
	jmp	short EgaDone
EgaSteepColumn:
	add	si, diagonalStep
	ror	ah, 1
	adc	di, 0
	loop	EgaSteepPixel
EgaDone:
	xor	ax, ax
	out	dx, ax
	inc	ax
	out	dx, ax
	mov	al, 3
	out	dx, ax
	mov	ax, 0FF08h
	out	dx, ax
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
EgaLine endp

; EGA and VGA modes with 2 colors. The memory has one bit per pixel and is written
; directly. The name is ours.
MonoLine proc far
	cmp	word ptr operation, 0
	je	MonoSolid
	FarJump	PixelLine
MonoSolid:
	mov	byte ptr colorBytes, 0
	mov	byte ptr colorBytes+1, 0FFh
	and	byte ptr color, 1
	mov	si, rowBytes
	mov	cx, x2
	sub	cx, x1
	je	MonoVertical
	mov	bx, y2
	sub	bx, y1
	jne	MonoSloped
	jmp	short MonoHorizontal
MonoSloped:
	jns	MonoDown
	neg	bx
	neg	si
MonoDown:
	mov	word ptr steep, 0
	cmp	bx, cx
	jle	MonoSteps
	mov	word ptr steep, 1
	xchg	bx, cx
MonoSteps:
	shl	bx, 1
	mov	straightStep, bx
	sub	bx, cx
	mov	di, bx
	sub	bx, cx
	mov	diagonalStep, bx
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	EgaPixelAddr
	mov	al, color
	shl	ax, cl
	mov	dx, ax
	not	dh
	pop	cx
	inc	cx
	cmp	word ptr steep, 0
	jne	MonoGoSteep
	jmp	MonoLoadByte
MonoGoSteep:
	jmp	MonoSteepPixel
MonoVertical:
	mov	ax, y1
	mov	bx, y2
	mov	cx, bx
	sub	cx, ax
	jge	MonoVerticalCount
	neg	cx
	mov	ax, bx
MonoVerticalCount:
	inc	cx
	mov	bx, x1
	push	cx
	call	EgaPixelAddr
	mov	al, color
	shl	ax, cl
	not	ah
	pop	cx
	test	al, al
	je	MonoVerticalClear
MonoVerticalSet:
	or	es:[bx], al
	add	bx, si
	loop	MonoVerticalSet
	jmp	short MonoVerticalDone
MonoVerticalClear:
	and	es:[bx], ah
	add	bx, si
	loop	MonoVerticalClear
MonoVerticalDone:
	jmp	MonoDone
MonoHorizontal:
	mov	ax, y1
	mov	bx, x1
	call	EgaPixelAddr
	mov	di, bx
	mov	dh, ah
	not	dh
	mov	dl, 0FFh
	shl	dh, cl
	not	dh
	mov	cx, x2
	and	cl, 7
	xor	cl, 7
	shl	dl, cl
	mov	ax, x2
	mov	bx, x1
	mov	cl, 3
	shr	ax, cl
	shr	bx, cl
	mov	cx, ax
	sub	cx, bx
	mov	bx, offset colorBytes
	mov	al, color
	xlat
	or	dh, dh
	js	MonoMiddleBytes
	or	cx, cx
	jne	MonoFirstByte
	and	dl, dh
	jmp	short MonoLastByte
MonoFirstByte:
	mov	ah, al
	and	ah, dh
	not	dh
	and	es:[di], dh
	or	es:[di], ah
	inc	di
	dec	cx
MonoMiddleBytes:
	rep stosb
MonoLastByte:
	and	al, dl
	not	dl
	and	es:[di], dl
	or	es:[di], al
	jmp	short MonoDone
MonoLoadByte:
	mov	ah, es:[bx]
MonoNextPixel:
	and	ah, dh
	or	ah, dl
	ror	dl, 1
	ror	dh, 1
	jae	MonoNextByte
	or	di, di
	jns	MonoStepRow
	add	di, straightStep
	loop	MonoNextPixel
	mov	es:[bx], ah
	jmp	short MonoDone
MonoStepRow:
	add	di, diagonalStep
	mov	es:[bx], ah
	add	bx, si
	loop	MonoLoadByte
	jmp	short MonoDone
MonoNextByte:
	mov	es:[bx], ah
	inc	bx
	or	di, di
	jns	MonoNextByteRow
	add	di, straightStep
	loop	MonoLoadByte
	jmp	short MonoDone
MonoNextByteRow:
	add	di, diagonalStep
	add	bx, si
	loop	MonoLoadByte
	jmp	short MonoDone
MonoSteepPixel:
	and	es:[bx], dh
	or	es:[bx], dl
	add	bx, si
	or	di, di
	jns	MonoSteepColumn
	add	di, straightStep
	loop	MonoSteepPixel
	jmp	short MonoDone
MonoSteepColumn:
	add	di, diagonalStep
	ror	dl, 1
	ror	dh, 1
	cmc
	adc	bx, 0
	loop	MonoSteepPixel
MonoDone:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
MonoLine endp

; VGA, 320 by 200 with 256 colors and one byte per pixel. The name is ours.
VgaLine proc far
	cmp	word ptr operation, 0
	je	VgaSolid
	FarJump	PixelLine
VgaSolid:
	mov	si, 140h
	mov	cx, x2
	sub	cx, x1
	je	VgaVertical
	mov	bx, y2
	sub	bx, y1
	je	VgaHorizontal
	jns	VgaDown
	neg	bx
	neg	si
VgaDown:
	push	si
	mov	word ptr steep, 0
	cmp	bx, cx
	jle	VgaSteps
	mov	word ptr steep, 1
	xchg	bx, cx
VgaSteps:
	shl	bx, 1
	mov	straightStep, bx
	sub	bx, cx
	mov	si, bx
	sub	bx, cx
	mov	diagonalStep, bx
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	gxPixelAddr13
	mov	di, bx
	pop	cx
	inc	cx
	pop	bx
	cmp	word ptr steep, 0
	jne	VgaGoSteep
	jmp	short VgaFlat
VgaGoSteep:
	jmp	short VgaSteep
VgaVertical:
	mov	ax, y1
	mov	bx, y2
	mov	cx, bx
	sub	cx, ax
	jge	VgaVerticalCount
	neg	cx
	mov	ax, bx
VgaVerticalCount:
	inc	cx
	mov	bx, x1
	push	cx
	call	gxPixelAddr13
	pop	cx
	mov	di, bx
	dec	si
	mov	al, color
VgaVerticalRow:
	stosb
	add	di, si
	loop	VgaVerticalRow
	jmp	short VgaDone
VgaHorizontal:
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	gxPixelAddr13
	mov	di, bx
	pop	cx
	inc	cx
	mov	al, color
	rep stosb
	jmp	short VgaDone
VgaFlat:
	mov	al, color
VgaFlatPixel:
	stosb
	or	si, si
	jns	VgaFlatRow
	add	si, straightStep
	loop	VgaFlatPixel
	jmp	short VgaDone
VgaFlatRow:
	add	si, diagonalStep
	add	di, bx
	loop	VgaFlatPixel
	jmp	short VgaDone
VgaSteep:
	mov	al, color
VgaSteepPixel:
	stosb
	add	di, bx
	or	si, si
	jns	VgaSteepColumn
	add	si, straightStep
	dec	di
	loop	VgaSteepPixel
	jmp	short VgaDone
VgaSteepColumn:
	add	si, diagonalStep
	loop	VgaSteepPixel
VgaDone:
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
VgaLine endp

; Find the pixel at column BX of row AX on a 256-color SVGA screen. Returns the address
; in ES:BX and the 64 KB bank in DX. The name is ours.
SvgaPixelAddr proc far
	mov	dx, rowBytes
	mul	dx
	add	bx, ax
	adc	dx, 0
	push	dx
	mov	dx, 0A000h
	mov	es, dx
	pop	dx
	retf
SvgaPixelAddr endp

; SVGA with 256 colors. The screen is larger than the 64 KB window at A000h, so the bank
; must change whenever the offset wraps around. The name is ours.
SvgaLine proc far
	cmp	word ptr operation, 0
	je	SvgaSolid
	FarJump	PixelLine
SvgaSolid:
	mov	si, rowBytes
	mov	cx, x2
	sub	cx, x1
	je	SvgaVertical
	mov	bx, y2
	sub	bx, y1
	jne	SvgaSloped
	jmp	SvgaHorizontal
SvgaSloped:
	jns	SvgaDown
	neg	bx
	neg	si
SvgaDown:
	push	si
	mov	word ptr steep, 0
	cmp	bx, cx
	jle	SvgaSteps
	mov	word ptr steep, 1
	xchg	bx, cx
SvgaSteps:
	shl	bx, 1
	mov	straightStep, bx
	sub	bx, cx
	mov	si, bx
	sub	bx, cx
	mov	diagonalStep, bx
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	SvgaPixelAddr
	mov	di, bx
	xor	dh, dh
	mov	bank, dx
	push	dx
	push	dx
	call	gxSetXGA
	pop	cx
	inc	cx
	pop	bx
	cmp	word ptr steep, 0
	jne	SvgaGoSteep
	jmp	SvgaFlat
SvgaGoSteep:
	jmp	SvgaSteep
SvgaVertical:
	mov	ax, y1
	mov	bx, y2
	mov	cx, bx
	sub	cx, ax
	jge	SvgaVerticalCount
	neg	cx
	mov	ax, bx
SvgaVerticalCount:
	inc	cx
	mov	bx, x1
	push	cx
	call	SvgaPixelAddr
	mov	di, bx
	xor	dh, dh
	mov	bank, dx
	push	dx
	push	dx
	call	gxSetXGA
	pop	cx
	mov	dl, color
SvgaVerticalRow:
	mov	es:[di], dl
	add	di, si
	jae	SvgaVerticalNext
	inc	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
SvgaVerticalNext:
	loop	SvgaVerticalRow
	jmp	SvgaDone
SvgaHorizontal:
	push	cx
	mov	ax, y1
	mov	bx, x1
	call	SvgaPixelAddr
	mov	di, bx
	xor	dh, dh
	mov	bank, dx
	push	dx
	push	dx
	call	gxSetXGA
	pop	cx
	inc	cx
	mov	dl, color
	cmp	di, 0FBFFh
	jb	SvgaHorizontalFill
; The row may cross into the next bank, so check after every pixel.
SvgaHorizontalPixel:
	mov	es:[di], dl
	inc	di
	jne	SvgaHorizontalNext
	inc	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
SvgaHorizontalNext:
	loop	SvgaHorizontalPixel
SvgaHorizontalFill:
	mov	al, dl
	rep stosb
	jmp	SvgaDone
SvgaFlat:
	mov	dl, color
SvgaFlatPixel:
	mov	es:[di], dl
	inc	di
	jne	SvgaFlatStep
	inc	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
SvgaFlatStep:
	or	si, si
	jns	SvgaFlatRow
	add	si, straightStep
	loop	SvgaFlatPixel
	jmp	SvgaDone
SvgaFlatRow:
	add	si, diagonalStep
	add	di, bx
	jae	SvgaFlatCheckBack
	or	bx, bx
	js	SvgaFlatNext
	inc	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
	jmp	short SvgaFlatNext
SvgaFlatCheckBack:
	or	bx, bx
	jns	SvgaFlatNext
	cmp	word ptr bank, 0
	je	SvgaFlatNext
	dec	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
SvgaFlatNext:
	loop	SvgaFlatPixel
	jmp	short SvgaDone
SvgaSteep:
	mov	dl, color
SvgaSteepPixel:
	mov	es:[di], dl
	add	di, bx
	jae	SvgaSteepCheckBack
	or	bx, bx
	js	SvgaSteepStep
	inc	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
	jmp	short SvgaSteepStep
SvgaSteepCheckBack:
	or	bx, bx
	jns	SvgaSteepStep
	cmp	word ptr bank, 0
	je	SvgaSteepStep
	dec	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
SvgaSteepStep:
	or	si, si
	jns	SvgaSteepColumn
	add	si, straightStep
	loop	SvgaSteepPixel
	jmp	short SvgaDone
SvgaSteepColumn:
	add	si, diagonalStep
	inc	di
	jne	SvgaSteepNext
	inc	byte ptr bank
	push	word ptr bank
	push	word ptr bank
	call	gxBumpXGA
SvgaSteepNext:
	loop	SvgaSteepPixel
SvgaDone:
	push	ax
	call	gxResetXGA
	mov	word ptr result, 0
	mov	ax, result
	LeaveDriver 8
SvgaLine endp

; Draw a horizontal line in an offscreen image, filling whole bytes where possible.
; Other lines and operations go to PixelLine. Returns 0, -27 if the line starts outside
; the image, or the error from mapping its memory. The name is ours.
;
; SI counts the planes, but every call to gxBumpVirtual loads it with grStatus and the
; masks in DX are lost as well. After a call in the middle of a row the last byte is
; masked wrongly, and in a 16-color image the planes that follow are drawn with the
; wrong bytes.
lastSafe	equ	<[bp-36h]>
planes	equ	<[bp-38h]>
pixelCount	equ	<[bp-3Ah]>
edgeMasks	equ	<[bp-3Ch]>
spanBytes	equ	<[bp-3Eh]>
planeBytes	equ	<[bp-42h]>

VirtualLine proc far
	cmp	word ptr operation, 0
	jne	VirtualUsePixels
	mov	ax, y1
	cmp	ax, y2
	je	VirtualHorizontal
VirtualUsePixels:
	FarJump	PixelLine
VirtualHorizontal:
	mov	si, offset grStatus
	push	dx
	mov	dx, [si+grsImage+2]
	mov	es, dx
	pop	dx
	mov	di, [si+grsImage]
	mov	ax, es:[di+imgStride]
	mov	rowBytes, ax
	mov	bx, -1
	sub	bx, ax
	mov	lastSafe, bx
	mov	al, es:[di+imgPlanes]
	xor	ah, ah
	cmp	al, 1
	je	VirtualHavePlanes
	mov	al, 4
VirtualHavePlanes:
	mov	planes, ax
	mov	ax, x1
	cmp	ax, es:[di+imgRight]
	jbe	VirtualCountPixels
	mov	word ptr result, -1Bh
	jmp	VirtualExit
VirtualCountPixels:
	mov	ax, x2
	sub	ax, x1
	inc	ax
	mov	bx, es:[di+imgRight]
	sub	bx, es:[di+imgLeft]
	inc	bx
	cmp	ax, bx
	jbe	VirtualHavePixels
	mov	ax, bx
VirtualHavePixels:
	mov	pixelCount, ax
	add	ax, x1
	dec	ax
	mov	x2, ax
	mov	ax, x1
	mov	bl, es:[di+imgBitsPerPixel]
	xor	bh, bh
	mul	bx
	mov	bx, 8
	div	bx
	mov	cx, dx
	mov	ch, 0FFh
	shr	ch, cl
	mov	cl, ch
	xor	ch, ch
	mov	edgeMasks, cx
	push	dx
	mov	ax, pixelCount
	mov	bl, es:[di+imgBitsPerPixel]
	xor	bh, bh
	mul	bx
	pop	bx
	add	ax, bx
	adc	dx, 0
	mov	bx, 8
	div	bx
	or	dx, dx
	je	VirtualHaveBytes
	inc	ax
VirtualHaveBytes:
	mov	spanBytes, ax
	mov	ax, x2
	mov	bl, es:[di+imgBitsPerPixel]
	xor	bh, bh
	mul	bx
	mov	bx, 8
	div	bx
	add	dl, es:[di+imgBitsPerPixel]
	and	dl, 7
	mov	cl, dl
	xor	cl, 7
	inc	cl
	and	cl, 7
	mov	ch, 0FFh
	shl	ch, cl
	xor	cl, cl
	or	edgeMasks, cx
	mov	ax, y1
	cmp	ax, es:[di+imgBottom]
	jbe	VirtualFillBytes
	mov	word ptr result, -1Bh
	jmp	VirtualExit
VirtualFillBytes:
	mov	ax, color
	mov	byte ptr planeBytes, 0
	mov	byte ptr planeBytes[1], 55h
	mov	byte ptr planeBytes[2], 0AAh
	mov	byte ptr planeBytes[3], 0FFh
	cmp	word ptr planes, 1
	jne	VirtualSplitPlanes
	cmp	byte ptr es:[di+imgBitsPerPixel], 1
	jne	VirtualCheckTwoBits
	test	ax, 1
	je	VirtualMapImage
	mov	al, 0FFh
	mov	planeBytes, al
	jmp	short VirtualMapImage
VirtualCheckTwoBits:
	cmp	byte ptr es:[di+imgBitsPerPixel], 2
	jne	VirtualWholeByte
	longax	and, 3
	mov	si, ax
	mov	al, planeBytes[si]
	mov	planeBytes, al
	jmp	short VirtualMapImage
VirtualWholeByte:
	mov	planeBytes, al
	jmp	short VirtualMapImage
; With four planes, each bit of the color fills the whole byte of one plane.
VirtualSplitPlanes:
	xor	si, si
VirtualPlaneByte:
	mov	byte ptr planeBytes[si], 0FFh
	rcr	ax, 1
	jb	VirtualNextPlaneByte
	not	byte ptr planeBytes[si]
VirtualNextPlaneByte:
	inc	si
	cmp	si, planes
	jb	VirtualPlaneByte
VirtualMapImage:
	push	es
	push	di
	push	word ptr x1
	push	word ptr y1
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	VirtualMapped
	mov	result, ax
	jmp	VirtualExit
VirtualMapped:
	mov	es, dx
	mov	di, ax
	xor	si, si
	mov	bx, rowBytes
	sub	bx, spanBytes
	cld
VirtualPlane:
	mov	al, planeBytes[si]
	mov	cx, spanBytes
	mov	dx, edgeMasks
	cmp	cx, 1
	ja	VirtualFirstByte
	and	dh, dl
	jmp	short VirtualLastByte
VirtualFirstByte:
	push	ax
	and	al, dl
	not	dl
	mov	ah, es:[di]
	and	ah, dl
	or	al, ah
	stosb
	pop	ax
	dec	cx
	or	di, di
	jne	VirtualMiddleBytes
	push	ax
	mov	si, offset grStatus
	mov	dx, [si+grsImage+2]
	mov	ax, [si+grsImage]
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	ax
	jae	VirtualMiddleBytes
	jmp	VirtualExit
VirtualMiddleBytes:
	dec	cx
	je	VirtualLastByte
	cmp	di, lastSafe
	jbe	VirtualFastFill
; The memory page may end within the row, so check after every byte.
VirtualCarefulByte:
	stosb
	or	di, di
	jne	VirtualCarefulNext
	push	ax
	mov	si, offset grStatus
	mov	dx, [si+grsImage+2]
	mov	ax, [si+grsImage]
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	ax
	jb	VirtualExit
VirtualCarefulNext:
	loop	VirtualCarefulByte
	jmp	short VirtualLastByte
VirtualFastFill:
	test	cx, 1
	je	VirtualFillWords
	stosb
	dec	cx
	je	VirtualLastByte
VirtualFillWords:
	shr	cx, 1
	mov	ah, al
	rep stosw
VirtualLastByte:
	and	al, dh
	not	dh
	mov	ah, es:[di]
	and	ah, dh
	or	al, ah
	stosb
	or	di, di
	jne	VirtualSkipToPlane
	push	ax
	mov	si, offset grStatus
	mov	dx, [si+grsImage+2]
	mov	ax, [si+grsImage]
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	ax
	jb	VirtualExit
VirtualSkipToPlane:
	inc	si
	add	di, bx
	jae	VirtualPlaneDone
	push	ax
	mov	si, offset grStatus
	mov	dx, [si+grsImage+2]
	mov	ax, [si+grsImage]
	stc
	call	gxBumpVirtual
	mov	result, ax
	pop	ax
	jb	VirtualExit
VirtualPlaneDone:
	dec	word ptr planes
	je	VirtualSuccess
	jmp	VirtualPlane
VirtualSuccess:
	mov	word ptr result, 0
	jmp	short VirtualExit
VirtualExit:
	mov	ax, result
	LeaveDriver 8
VirtualLine endp
	end
