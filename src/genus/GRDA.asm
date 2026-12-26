; Draw arcs and pie slices of ellipses.
;
; Angles are in degrees. Zero points right and they grow counterclockwise. The shape is
; given by the rectangle around the whole ellipse. Arcs are drawn point by point. Pie
; slices, and arcs too large for the 32-bit arithmetic, are drawn as polygons.

	.model large, pascal
	include genus.inc
	extrn grClipP:far
	extrn grDrawPoly:far
	extrn grGetClipping:far
	extrn grLocalWorldX:far
	extrn grLocalWorldY:far
	extrn grWorldLocalX:far
	extrn grWorldLocalY:far
	extrn gxDivDwToDw:far
	extrn gxIdivDdToDd:far
	.data
	extrn grPPDJTbl:word
	extrn grPPVJTbl:word
	extrn grStatus:word
	extrn gxBufMax:word
	extrn gxBufPtr:dword
	extrn gxDisp:word

; Both ends of the last arc in screen coordinates.
arcStartX	dw	0
arcStartY	dw	0
arcEndX	dw	0
arcEndY	dw	0

; The tangents of 0 to 89 degrees, times 100.
tangents	label word
	dw	0, 2, 3, 5, 7, 9, 11, 12, 14, 16
	dw	18, 19, 21, 23, 25, 27, 29, 31, 33, 34
	dw	36, 38, 40, 42, 45, 47, 49, 51, 53, 55
	dw	58, 60, 63, 65, 67, 70, 73, 75, 78, 81
	dw	84, 86, 90, 93, 97, 100, 104, 107, 111, 115
	dw	119, 124, 128, 133, 138, 143, 148, 154, 160, 166
	dw	173, 180, 188, 196, 205, 215, 225, 236, 248, 261
	dw	275, 290, 308, 327, 349, 373, 401, 433, 471, 515
	dw	567, 631, 712, 814, 951, 1143, 1430, 1908, 2864, 5729

; The cosines of 0 to 90 degrees, times 10000. Read backward they are the sines.
cosines	label word
	dw	10000, 9998, 9993, 9986, 9975, 9961, 9945, 9925, 9902, 9876
	dw	9848, 9816, 9781, 9743, 9702, 9659, 9612, 9563, 9510, 9455
	dw	9396, 9335, 9271, 9205, 9135, 9063, 8987, 8910, 8829, 8746
	dw	8660, 8571, 8480, 8386, 8290, 8191, 8090, 7986, 7880, 7771
	dw	7660, 7547, 7431, 7313, 7193, 7071, 6946, 6819, 6691, 6560
	dw	6427, 6293, 6156, 6018, 5877, 5735, 5591, 5446, 5299, 5150
	dw	4999, 4848, 4694, 4539, 4383, 4226, 4067, 3907, 3746, 3583
	dw	3420, 3255, 3090, 2923, 2756, 2588, 2419, 2249, 2079, 1908
	dw	1736, 1564, 1391, 1218, 1045, 871, 697, 523, 348, 174
	dw	0

TRIG_SCALE	equ	10000

; Pie slices count angles in 10000ths of a turn, 112 (about 4 degrees) from point to point.
PIE_TURN	equ	10000
PIE_STEP	equ	112
OPEN_SHAPE	equ	8000h
LAST_DISPLAY	equ	40

	.code
	public grDrawArc
	public grDrawPieSlice
	public grGetArcEnds

; Draw part of an ellipse from one angle to another. An end below the start means the arc
; passes 0, so it is drawn in two parts. The current color is used, but not the line width.
; The result is 0 unless the arc had to be drawn as a polygon. A display number that is too
; high does not return an error: -6 is stored, then replaced by 0.
grDrawArc proc far uses ds es si di, left:word, top:word, right:word, bottom:word, startAngle:word, endAngle:word
	local	result:word
	local	errorHigh:word
	local	errorLow:word
	local	slopeXHigh:word
	local	slopeXLow:word
	local	slopeYHigh:word
	local	slopeYLow:word
	local	squareXHigh:word
	local	squareXLow:word
	local	squareYHigh:word
	local	squareYLow:word
	local	doubleXHigh:word
	local	doubleXLow:word
	local	doubleYHigh:word
	local	doubleYLow:word
	local	centerX:word
	local	centerY:word
	local	radiusX:word
	local	radiusY:word
	local	clipOn:word
	local	color:word
	local	wrappedEnd:word
	local	lowestAngle:word
	local	highestAngle:word
	local	firstStartX:word
	local	firstStartY:word
	local	secondPart:word
	local	savedWorld:word
	local	savedScreenX:word
	local	savedScreenY:word
	LoadData
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	OrderRows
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
OrderRows:
	mov	ax, bottom
	cmp	ax, top
	jge	OrderColumns
	xchg	top, ax
	mov	bottom, ax
OrderColumns:
	mov	ax, right
	cmp	ax, left
	jge	FindCenter
	xchg	left, ax
	mov	right, ax
FindCenter:
	mov	secondPart, 0
	xor	ax, ax
	mov	arcStartX, ax
	mov	arcStartY, ax
	mov	arcEndX, ax
	mov	arcEndY, ax
	mov	ax, right
	sub	ax, left
	inc	ax
	shr	ax, 1
	mov	radiusX, ax
	add	ax, left
	mov	centerX, ax
	mov	ax, bottom
	sub	ax, top
	inc	ax
	shr	ax, 1
	mov	radiusY, ax
	add	ax, top
	mov	centerY, ax
	mov	wrappedEnd, 0
	mov	ax, endAngle
	cmp	ax, startAngle
	jge	ReadSettings
	mov	wrappedEnd, ax
	mov	endAngle, 360
ReadSettings:
	mov	si, offset grStatus
	mov	ax, [si+grsColor]
	mov	color, ax
	mov	ax, [si+grsScreenX]
	mov	bx, [si+grsScreenY]
	add	centerX, ax
	add	centerY, bx
	cmp	word ptr [si+grsTarget], 1
	jne	UseDisplay
	mov	ax, [si+grsKind]
	mov	si, offset grPPVJTbl
	jmp	short FindPixelRoutine
UseDisplay:
	mov	si, offset grPPDJTbl
	mov	ax, gxDisp
	cmp	ax, LAST_DISPLAY
	jbe	FindPixelRoutine
	mov	result, -6
	jmp	PartDone
FindPixelRoutine:
	shl	ax, 1
	shl	ax, 1
	add	si, ax
	call	grGetClipping
	mov	clipOn, ax
	; The error is above zero while the point halfway to the next row is outside the
	; ellipse. It starts at Y squared plus a quarter of X squared minus X squared times Y,
	; where X and Y are the radii. The slopes grow with the current column and row.
DrawPart:
	mov	lowestAngle, 361
	mov	highestAngle, -1
	mov	ax, radiusX
	mul	ax
	mov	squareXLow, ax
	mov	squareXHigh, dx
	shl	ax, 1
	rcl	dx, 1
	mov	doubleXLow, ax
	mov	doubleXHigh, dx
	mov	ax, radiusY
	mul	ax
	mov	squareYLow, ax
	mov	squareYHigh, dx
	shl	ax, 1
	rcl	dx, 1
	mov	doubleYLow, ax
	mov	doubleYHigh, dx
	xor	ax, ax
	mov	slopeXLow, ax
	mov	slopeXHigh, ax
	mov	ax, doubleXLow
	mov	dx, doubleXHigh
	mov	cx, radiusY
	call	MultiplyLong
	jae	RadiiFit
	jmp	DrawAsPolygon
RadiiFit:
	mov	slopeYLow, ax
	mov	slopeYHigh, dx
	mov	ax, squareXLow
	mov	dx, squareXHigh
	sar	dx, 1
	rcr	ax, 1
	sar	dx, 1
	rcr	ax, 1
	add	ax, squareYLow
	adc	dx, squareYHigh
	mov	errorLow, ax
	mov	errorHigh, dx
	mov	ax, squareXLow
	mov	dx, squareXHigh
	mov	cx, radiusY
	call	MultiplyLong
	sub	errorLow, ax
	sbb	errorHigh, dx
	xor	bx, bx
	mov	cx, radiusY
	; Step one column at a time while the curve is closer to level.
FlatStep:
	mov	ax, slopeXLow
	mov	dx, slopeXHigh
	sub	ax, slopeYLow
	sbb	dx, slopeYHigh
	jns	SteepPart
	call	PlotArcPoints
	cmp	errorHigh, 0
	js	FlatNextX
	dec	cx
	mov	ax, slopeYLow
	mov	dx, slopeYHigh
	sub	ax, doubleXLow
	sbb	dx, doubleXHigh
	mov	slopeYLow, ax
	mov	slopeYHigh, dx
	sub	errorLow, ax
	sbb	errorHigh, dx
FlatNextX:
	inc	bx
	mov	ax, slopeXLow
	mov	dx, slopeXHigh
	add	ax, doubleYLow
	adc	dx, doubleYHigh
	mov	slopeXLow, ax
	mov	slopeXHigh, dx
	add	ax, squareYLow
	adc	dx, squareYHigh
	add	errorLow, ax
	adc	errorHigh, dx
	jmp	short FlatStep
SteepPart:
	push	bx
	push	cx
	mov	ax, squareXLow
	mov	dx, squareXHigh
	sub	ax, squareYLow
	sbb	dx, squareYHigh
	mov	bx, ax
	mov	cx, dx
	sar	dx, 1
	rcr	ax, 1
	add	ax, bx
	adc	dx, cx
	sub	ax, slopeXLow
	sbb	dx, slopeXHigh
	sub	ax, slopeYLow
	sbb	dx, slopeYHigh
	sar	dx, 1
	rcr	ax, 1
	add	errorLow, ax
	adc	errorHigh, dx
	pop	cx
	pop	bx
	; Step one row at a time for the rest.
SteepStep:
	call	PlotArcPoints
	cmp	errorHigh, 0
	jns	SteepNextY
	inc	bx
	mov	ax, slopeXLow
	mov	dx, slopeXHigh
	add	ax, doubleYLow
	adc	dx, doubleYHigh
	mov	slopeXLow, ax
	mov	slopeXHigh, dx
	add	errorLow, ax
	adc	errorHigh, dx
SteepNextY:
	mov	ax, slopeYLow
	mov	dx, slopeYHigh
	sub	ax, doubleXLow
	sbb	dx, doubleXHigh
	mov	slopeYLow, ax
	mov	slopeYHigh, dx
	mov	ax, squareXLow
	mov	dx, squareXHigh
	sub	ax, slopeYLow
	sbb	dx, slopeYHigh
	add	errorLow, ax
	adc	errorHigh, dx
	dec	cx
	jns	SteepStep
PartDone:
	cmp	wrappedEnd, 0
	je	RestoreStart
	mov	ax, arcStartX
	mov	firstStartX, ax
	mov	ax, arcStartY
	mov	firstStartY, ax
	mov	secondPart, 1
	mov	startAngle, 0
	mov	ax, wrappedEnd
	mov	endAngle, ax
	mov	wrappedEnd, 0
	jmp	DrawPart
RestoreStart:
	cmp	secondPart, 1
	jne	StoreEnds
	mov	ax, firstStartX
	mov	arcStartX, ax
	mov	ax, firstStartY
	mov	arcStartY, ax
StoreEnds:
	mov	ax, centerX
	mov	bx, centerY
	add	arcStartX, ax
	add	arcStartY, bx
	add	arcEndX, ax
	add	arcEndY, bx
	xor	ax, ax
	jmp	short DrawArcExit
	; The numbers do not fit in 32 bits. The rectangle is already converted to pixels.
	; If the arc passes 0, the part after 0 is left out.
DrawAsPolygon:
	mov	si, offset grStatus
	mov	dx, [si+grsWorld]
	mov	savedWorld, dx
	mov	word ptr [si+grsWorld], 0
	mov	ax, [si+grsScreenX]
	mov	bx, [si+grsScreenY]
	mov	savedScreenX, ax
	mov	savedScreenY, bx
	mov	word ptr [si+grsScreenX], 0
	mov	word ptr [si+grsScreenY], 0
	mov	dx, left
	add	dx, ax
	push	dx
	mov	dx, top
	add	dx, bx
	push	dx
	mov	dx, right
	add	dx, ax
	push	dx
	mov	dx, bottom
	add	dx, bx
	push	dx
	push	startAngle
	push	endAngle
	mov	ax, OPEN_SHAPE+1
	push	ax
	call	grDrawPieSlice
	mov	bx, offset grStatus
	mov	dx, savedWorld
	mov	[bx+grsWorld], dx
	mov	dx, savedScreenX
	mov	[bx+grsScreenX], dx
	mov	dx, savedScreenY
	mov	[bx+grsScreenY], dx
DrawArcExit:
	mov	result, ax
	mov	ax, result
	ret
grDrawArc endp

; The variables of grDrawArc that PlotArcPoints uses.
plotStart	equ	<[bp+8]>
plotEnd	equ	<[bp+6]>
plotCenterX	equ	<[bp-20h]>
plotCenterY	equ	<[bp-22h]>
plotClip	equ	<[bp-28h]>
plotColor	equ	<[bp-2Ah]>
plotLowest	equ	<[bp-2Eh]>
plotHighest	equ	<[bp-30h]>

; Draw the points at BX columns and CX rows from the center in all four quarters, leaving
; out those beyond the arc. This also keeps track of both ends of the arc. SI points to the
; address of the pixel routine. A distance of zero in either direction has its own path so
; no pixel is drawn twice, which matters for XOR. The name is ours.
PlotArcPoints proc far
	push	bx
	push	cx
	cmp	bx, 0
	jne	CheckLevel
	jmp	BottomPoint
CheckLevel:
	or	cx, cx
	jne	BottomRight
	jmp	RightPoint
BottomRight:
	call	PointAngle
	cmp	ax, plotStart
	jl	BottomLeft
	cmp	ax, plotEnd
	jg	BottomLeft
	cmp	ax, plotLowest
	jge	BottomRightEnd
	mov	plotLowest, ax
	mov	arcStartX, bx
	mov	arcStartY, cx
BottomRightEnd:
	cmp	ax, plotHighest
	jl	BottomRightPlot
	mov	plotHighest, ax
	mov	arcEndX, bx
	mov	arcEndY, cx
BottomRightPlot:
	mov	ax, plotCenterX
	add	ax, bx
	mov	bx, plotCenterY
	add	bx, cx
	cmp	word ptr plotClip, 1
	jne	BottomRightDraw
	call	grClipP
	jb	BottomLeft
BottomRightDraw:
	push	ax
	push	bx
	push	word ptr plotColor
	call	dword ptr [si]
BottomLeft:
	pop	cx
	pop	bx
	push	bx
	push	cx
	neg	bx
	call	PointAngle
	cmp	ax, plotStart
	jl	UpperHalf
	cmp	ax, plotEnd
	jg	UpperHalf
	cmp	ax, plotLowest
	jg	BottomLeftEnd
	mov	plotLowest, ax
	mov	arcStartX, bx
	mov	arcStartY, cx
BottomLeftEnd:
	cmp	ax, plotHighest
	jle	BottomLeftPlot
	mov	plotHighest, ax
	mov	arcEndX, bx
	mov	arcEndY, cx
BottomLeftPlot:
	mov	ax, plotCenterX
	add	ax, bx
	mov	bx, plotCenterY
	add	bx, cx
	cmp	word ptr plotClip, 1
	jne	BottomLeftDraw
	call	grClipP
	jb	UpperHalf
BottomLeftDraw:
	push	ax
	push	bx
	push	word ptr plotColor
	call	dword ptr [si]
UpperHalf:
	pop	cx
	pop	bx
	push	bx
	push	cx
	cmp	cx, 0
	jne	TopRight
	jmp	PlotArcExit
TopRight:
	neg	cx
	call	PointAngle
	cmp	ax, plotStart
	jl	TopLeft
	cmp	ax, plotEnd
	jg	TopLeft
	cmp	ax, plotLowest
	jg	TopRightEnd
	mov	plotLowest, ax
	mov	arcStartX, bx
	mov	arcStartY, cx
TopRightEnd:
	cmp	ax, plotHighest
	jle	TopRightPlot
	mov	plotHighest, ax
	mov	arcEndX, bx
	mov	arcEndY, cx
TopRightPlot:
	mov	ax, plotCenterX
	add	ax, bx
	mov	bx, plotCenterY
	add	bx, cx
	cmp	word ptr plotClip, 1
	jne	TopRightDraw
	call	grClipP
	jb	TopLeft
TopRightDraw:
	push	ax
	push	bx
	push	word ptr plotColor
	call	dword ptr [si]
TopLeft:
	pop	cx
	pop	bx
	push	bx
	push	cx
	neg	bx
	neg	cx
	call	PointAngle
	cmp	ax, plotStart
	jl	TopLeftDone
	cmp	ax, plotEnd
	jg	TopLeftDone
	cmp	ax, plotLowest
	jge	TopLeftEnd
	mov	plotLowest, ax
	mov	arcStartX, bx
	mov	arcStartY, cx
TopLeftEnd:
	cmp	ax, plotHighest
	jl	TopLeftPlot
	mov	plotHighest, ax
	mov	arcEndX, bx
	mov	arcEndY, cx
TopLeftPlot:
	mov	ax, plotCenterX
	add	ax, bx
	mov	bx, plotCenterY
	add	bx, cx
	cmp	word ptr plotClip, 1
	jne	TopLeftDraw
	call	grClipP
	jb	TopLeftDone
TopLeftDraw:
	push	ax
	push	bx
	push	word ptr plotColor
	call	dword ptr [si]
TopLeftDone:
	jmp	PlotArcExit
	; BX is zero: only the lowest and highest points.
BottomPoint:
	call	PointAngle
	cmp	ax, plotStart
	jl	CheckTop
	cmp	ax, plotEnd
	jg	CheckTop
	mov	plotLowest, ax
	mov	arcStartX, bx
	mov	arcStartY, cx
	mov	plotHighest, ax
	mov	arcEndX, bx
	mov	arcEndY, cx
	mov	ax, plotCenterX
	mov	bx, plotCenterY
	add	bx, cx
	cmp	word ptr plotClip, 1
	jne	BottomDraw
	call	grClipP
	jb	CheckTop
BottomDraw:
	push	ax
	push	bx
	push	word ptr plotColor
	call	dword ptr [si]
CheckTop:
	pop	cx
	pop	bx
	push	bx
	push	cx
	cmp	cx, 0
	jne	TopPoint
	jmp	PlotArcExit
TopPoint:
	neg	cx
	call	PointAngle
	cmp	ax, plotStart
	jge	TopCheckEnd
	jmp	PlotArcExit
TopCheckEnd:
	cmp	ax, plotEnd
	jle	TopStart
	jmp	PlotArcExit
TopStart:
	cmp	ax, plotLowest
	jge	TopEnd
	mov	plotLowest, ax
	mov	arcStartX, bx
	mov	arcStartY, cx
TopEnd:
	cmp	ax, plotHighest
	jl	TopPlot
	mov	plotHighest, ax
	mov	arcEndX, bx
	mov	arcEndY, cx
TopPlot:
	mov	ax, plotCenterX
	mov	bx, plotCenterY
	add	bx, cx
	cmp	word ptr plotClip, 1
	jne	TopDraw
	call	grClipP
	jae	TopDraw
	jmp	PlotArcExit
TopDraw:
	push	ax
	push	bx
	push	word ptr plotColor
	call	dword ptr [si]
	jmp	PlotArcExit
	; CX is zero: only the rightmost and leftmost points.
RightPoint:
	call	PointAngle
	cmp	ax, plotStart
	jl	LeftPoint
	cmp	ax, plotEnd
	jg	LeftPoint
	cmp	ax, plotLowest
	jg	RightEnd
	mov	plotLowest, ax
	mov	arcStartX, bx
	mov	arcStartY, cx
RightEnd:
	cmp	ax, plotHighest
	jl	RightPlot
	mov	plotHighest, ax
	mov	arcEndX, bx
	mov	arcEndY, cx
RightPlot:
	mov	ax, plotCenterX
	add	ax, bx
	mov	bx, plotCenterY
	cmp	word ptr plotClip, 1
	jne	RightDraw
	call	grClipP
	jb	LeftPoint
RightDraw:
	push	ax
	push	bx
	push	word ptr plotColor
	call	dword ptr [si]
LeftPoint:
	pop	cx
	pop	bx
	push	bx
	push	cx
	or	bx, bx
	je	PlotArcExit
	neg	bx
	call	PointAngle
	cmp	ax, plotStart
	jl	PlotArcExit
	cmp	ax, plotEnd
	jg	PlotArcExit
	cmp	ax, plotLowest
	jg	LeftEnd
	mov	plotLowest, ax
	mov	arcStartX, bx
	mov	arcStartY, cx
LeftEnd:
	cmp	ax, plotHighest
	jl	LeftPlot
	mov	plotHighest, ax
	mov	arcEndX, bx
	mov	arcEndY, cx
LeftPlot:
	mov	ax, plotCenterX
	add	ax, bx
	mov	bx, plotCenterY
	cmp	word ptr plotClip, 1
	jne	LeftDraw
	call	grClipP
	jb	PlotArcExit
LeftDraw:
	push	ax
	push	bx
	push	word ptr plotColor
	call	dword ptr [si]
PlotArcExit:
	pop	cx
	pop	bx
	retf
PlotArcPoints endp

; Return both ends of the last arc or pie slice, relative to the view origin and in world
; coordinates if those are on.
grGetArcEnds proc far uses ds es si di, startXOut:dword, startYOut:dword, endXOut:dword, endYOut:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	les	di, startXOut
	mov	ax, arcStartX
	sub	ax, [si+grsScreenX]
	test	word ptr [si+grsWorld], 1
	je	StoreStartX
	push	ax
	call	grLocalWorldX
StoreStartX:
	mov	es:[di], ax
	les	di, startYOut
	mov	ax, arcStartY
	sub	ax, [si+grsScreenY]
	test	word ptr [si+grsWorld], 1
	je	StoreStartY
	push	ax
	call	grLocalWorldY
StoreStartY:
	mov	es:[di], ax
	les	di, endXOut
	mov	ax, arcEndX
	sub	ax, [si+grsScreenX]
	test	word ptr [si+grsWorld], 1
	je	StoreEndX
	push	ax
	call	grLocalWorldX
StoreEndX:
	mov	es:[di], ax
	les	di, endYOut
	mov	ax, arcEndY
	sub	ax, [si+grsScreenY]
	test	word ptr [si+grsWorld], 1
	je	StoreEndY
	push	ax
	call	grLocalWorldY
StoreEndY:
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetArcEnds endp

; Multiply the 32-bit number in DX:AX by CX. The carry flag is set if the result does not
; fit. The name is ours.
MultiplyLong proc far
	push	ax
	mov	ax, dx
	mul	cx
	or	dx, dx
	je	HighWordFits
	pop	ax
	stc
	jmp	short MultiplyExit
HighWordFits:
	xchg	ax, cx
	pop	dx
	mul	dx
	add	dx, cx
MultiplyExit:
	retf
MultiplyLong endp

; Return in AX the angle of the point BX columns right of and CX rows below the center.
; The division overflows for a point one column from the center and more than 655 rows away.
; The processor then raises a divide error. The name is ours.
PointAngle proc far
	push	si
	push	bx
	push	cx
	push	dx
	neg	cx
	cmp	bx, 0
	jl	LeftSide
	cmp	cx, 0
	jl	LowerRight
	mov	dx, 0
	jmp	short KeepBase
LeftSide:
	mov	dx, 180
	jmp	short KeepBase
LowerRight:
	mov	dx, 360
KeepBase:
	push	dx
	cmp	bx, 0
	jne	FindSlope
	mov	ax, 90
	cmp	cx, 0
	jge	AddBase
	neg	ax
	jmp	short AddBase
FindSlope:
	mov	ax, cx
	xor	dx, dx
	xor	cx, bx
	jge	KeepSign
	dec	dx
KeepSign:
	push	dx
	cmp	ax, 0
	jge	SizeOfX
	neg	ax
SizeOfX:
	cmp	bx, 0
	jge	DivideSlope
	neg	bx
DivideSlope:
	mov	dx, 100
	mul	dx
	div	bx
	mov	si, offset tangents
	mov	cx, 90
	; The first entry that is at least the slope gives the angle.
SearchTangents:
	cmp	ax, [si]
	jbe	FoundTangent
	inc	si
	inc	si
	loop	SearchTangents
FoundTangent:
	mov	ax, si
	sub	ax, offset tangents
	shr	ax, 1
	pop	bx
	cmp	bx, 0
	jge	AddBase
	neg	ax
AddBase:
	pop	dx
	add	ax, dx
	pop	dx
	pop	cx
	pop	bx
	pop	si
	retf
PointAngle endp

; Draw a pie slice. The style is passed on to grDrawPoly: 1 outlines, 2 fills and 3 does
; both. Adding 8000h leaves out the lines to the center, which grDrawArc uses. An end at or
; below the start is taken to be a full turn later.
;
; The points go in the Genus work buffer. Returns -2 if it is too small. If that happens
; partway, the view origin and the world setting stay at zero.
grDrawPieSlice proc far uses ds es si di, left:word, top:word, right:word, bottom:word, startAngle:word, endAngle:word, style:word
	local	result:word
	local	savedWorld:word
	local	savedScreenX:word
	local	savedScreenY:word
	local	pointsSegment:word
	local	pointsOffset:word
	local	savedBufMax:word
	local	centerX:word
	local	centerY:word
	local	pointCount:word
	local	radiusX:word
	local	radiusY:word
	local	angle:word
	local	lastAngle:word
	local	lastStep:word
	local	maxPoints:word
	LoadData
	cld
	mov	ax, word ptr gxBufPtr
	mov	pointsOffset, ax
	mov	di, ax
	mov	ax, word ptr gxBufPtr+2
	mov	pointsSegment, ax
	mov	es, ax
	mov	ax, gxBufMax
	mov	savedBufMax, ax
	shr	ax, 1
	shr	ax, 1
	sub	ax, 4
	jge	ConvertPie
	mov	result, -2
	jmp	DrawPieSliceExit
ConvertPie:
	mov	maxPoints, ax
	mov	pointCount, 0
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	OrderPieRows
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
OrderPieRows:
	mov	ax, bottom
	cmp	ax, top
	jge	OrderPieColumns
	xchg	top, ax
	mov	bottom, ax
OrderPieColumns:
	mov	ax, right
	cmp	ax, left
	jge	FindPieCenter
	xchg	left, ax
	mov	right, ax
FindPieCenter:
	mov	ax, [si+grsScreenX]
	mov	savedScreenX, ax
	add	left, ax
	add	right, ax
	mov	ax, [si+grsScreenY]
	mov	savedScreenY, ax
	add	top, ax
	add	bottom, ax
	mov	word ptr [si+grsScreenX], 0
	mov	word ptr [si+grsScreenY], 0
	mov	ax, [si+grsWorld]
	mov	savedWorld, ax
	mov	word ptr [si+grsWorld], 0
	mov	ax, right
	sub	ax, left
	inc	ax
	shr	ax, 1
	mov	radiusX, ax
	add	ax, left
	mov	centerX, ax
	mov	ax, bottom
	sub	ax, top
	inc	ax
	shr	ax, 1
	mov	radiusY, ax
	add	ax, top
	mov	centerY, ax
	mov	ax, startAngle
	mov	dx, PIE_TURN
	imul	dx
	mov	bx, 360
	call	gxDivDwToDw
	mov	angle, ax
	mov	ax, endAngle
	cmp	ax, startAngle
	jg	FindPieEnd
	add	ax, 360
FindPieEnd:
	mov	dx, PIE_TURN
	imul	dx
	mov	bx, 360
	call	gxDivDwToDw
	mov	lastAngle, ax
	sub	ax, PIE_STEP
	mov	lastStep, ax
	mov	ax, angle
	mov	dx, 360
	imul	dx
	mov	bx, PIE_TURN
	call	gxDivDwToDw
	push	ax
	call	Cosine
	mov	dx, radiusX
	imul	dx
	mov	bx, TRIG_SCALE
	xor	cx, cx
	call	gxIdivDdToDd
	add	ax, centerX
	mov	arcStartX, ax
	stosw
	pop	ax
	call	ScreenSine
	mov	dx, radiusY
	imul	dx
	mov	bx, TRIG_SCALE
	xor	cx, cx
	call	gxIdivDdToDd
	add	ax, centerY
	mov	arcStartY, ax
	stosw
	inc	pointCount
NextPiePoint:
	mov	ax, angle
	add	ax, PIE_STEP
	mov	angle, ax
	cmp	ax, lastStep
	jg	AddLastPoint
	mov	ax, pointCount
	cmp	ax, maxPoints
	jb	AddPiePoint
	mov	result, -2
	jmp	DrawPieSliceExit
AddPiePoint:
	mov	ax, angle
	mov	dx, 360
	imul	dx
	mov	bx, PIE_TURN
	call	gxDivDwToDw
	push	ax
	call	Cosine
	mov	dx, radiusX
	imul	dx
	mov	bx, TRIG_SCALE
	xor	cx, cx
	call	gxIdivDdToDd
	add	ax, centerX
	stosw
	pop	ax
	call	ScreenSine
	mov	dx, radiusY
	imul	dx
	mov	bx, TRIG_SCALE
	xor	cx, cx
	call	gxIdivDdToDd
	add	ax, centerY
	stosw
	inc	pointCount
	jmp	short NextPiePoint
AddLastPoint:
	mov	ax, lastAngle
	mov	dx, 360
	imul	dx
	mov	bx, PIE_TURN
	call	gxDivDwToDw
	push	ax
	call	Cosine
	mov	dx, radiusX
	imul	dx
	mov	bx, TRIG_SCALE
	xor	cx, cx
	call	gxIdivDdToDd
	add	ax, centerX
	mov	arcEndX, ax
	stosw
	pop	ax
	call	ScreenSine
	mov	dx, radiusY
	imul	dx
	mov	bx, TRIG_SCALE
	xor	cx, cx
	call	gxIdivDdToDd
	add	ax, centerY
	mov	arcEndY, ax
	stosw
	inc	pointCount
	test	style, OPEN_SHAPE
	jne	DrawPie
	mov	ax, centerX
	stosw
	mov	ax, centerY
	stosw
	inc	pointCount
	mov	ax, arcStartX
	stosw
	mov	ax, arcStartY
	stosw
	inc	pointCount
DrawPie:
	mov	bx, pointCount
	shl	bx, 1
	shl	bx, 1
	sub	gxBufMax, bx
	add	word ptr gxBufPtr, bx
	push	pointsSegment
	push	pointsOffset
	push	pointCount
	mov	ax, style
	and	ax, 7FFFh
	push	ax
	call	grDrawPoly
	mov	bx, pointsOffset
	mov	word ptr gxBufPtr, bx
	mov	bx, savedBufMax
	mov	gxBufMax, bx
	mov	si, offset grStatus
	mov	bx, savedScreenX
	mov	[si+grsScreenX], bx
	mov	bx, savedScreenY
	mov	[si+grsScreenY], bx
	mov	bx, savedWorld
	mov	[si+grsWorld], bx
	mov	result, ax
DrawPieSliceExit:
	mov	ax, result
	ret
grDrawPieSlice endp

; Return in AX the cosine of the angle in AX, times 10000. The angle may go a little past
; 360. The name is ours.
Cosine proc near
	cmp	ax, 360
	jl	CosineQuarter
	sub	ax, 360
CosineQuarter:
	cmp	ax, 270
	jle	CosineLeft
	xor	dx, dx
	sub	ax, 360
	neg	ax
	jmp	short ReadCosine
CosineLeft:
	cmp	ax, 90
	jle	CosineFirst
	mov	dx, 1
	cmp	ax, 180
	jle	CosineUpperLeft
	sub	ax, 180
	jmp	short ReadCosine
CosineUpperLeft:
	sub	ax, 180
	neg	ax
	jmp	short ReadCosine
CosineFirst:
	xor	dx, dx
ReadCosine:
	mov	bx, ax
	shl	bx, 1
	mov	ax, cosines[bx]
	or	dx, dx
	je	CosineExit
	neg	ax
CosineExit:
	ret
Cosine endp

; Return in AX the sine of the angle in AX, times -10000. The sign is reversed because
; screen rows are numbered downward. The name is ours.
ScreenSine proc near
	cmp	ax, 360
	jl	SineHalf
	sub	ax, 360
SineHalf:
	cmp	ax, 180
	jle	SineUpper
	xor	dx, dx
	cmp	ax, 270
	jle	SineLowerLeft
	sub	ax, 360
	neg	ax
	jmp	short ReadSine
SineLowerLeft:
	sub	ax, 180
	jmp	short ReadSine
SineUpper:
	mov	dx, 1
	cmp	ax, 90
	jle	ReadSine
	sub	ax, 180
	neg	ax
ReadSine:
	mov	bx, 90
	sub	bx, ax
	shl	bx, 1
	mov	ax, cosines[bx]
	or	dx, dx
	je	SineExit
	neg	ax
SineExit:
	ret
ScreenSine endp
	end
