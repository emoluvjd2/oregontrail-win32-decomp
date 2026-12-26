; Draw circles and ellipses.
;
; The midpoint method walks one quarter of the ellipse from the top to the right-hand
; side and mirrors each point into the other three. The squares of the radii need 32
; bits, so most numbers take two words, with the high word at the higher address. An
; ellipse too large for 32 bits is passed to grDrawPieSlice instead.

	.model large, pascal
	include genus.inc
	extrn grClipP:far
	extrn grDrawLine:far
	extrn grDrawPieSlice:far
	extrn grGetAspect:far
	extrn grGetClipping:far
	extrn grWorldLocalX:far
	extrn grWorldLocalY:far
	extrn grWorldLocalYD:far
	.data
	extrn grPattern:word
	extrn grPPDJTbl:word
	extrn grPPVJTbl:word
	extrn grStatus:word
	extrn gxDisp:word

	.code
	public grDrawCircle
	public grDrawEllipse

; Draw a circle around (x, y). The radius is measured in rows, and the display's aspect
; ratio gives the matching number of columns.
grDrawCircle proc far uses ds es si di, x:word, y:word, radius:word, style:word
	local	result:word
	local	xRadius:word
	local	yRadius:word
	local	savedWorld:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsWorld]
	mov	savedWorld, ax
	cmp	ax, 1
	jne	CircleRadii
	mov	word ptr [si+grsWorld], 0
	push	x
	call	grWorldLocalX
	mov	x, ax
	push	y
	call	grWorldLocalY
	mov	y, ax
	push	radius
	call	grWorldLocalYD
	mov	radius, ax
CircleRadii:
	call	grGetAspect
	mov	bx, radius
	mul	bx
	mov	bx, 64h
	div	bx
	mov	xRadius, ax
	mov	ax, radius
	mov	yRadius, ax
	push	x
	push	y
	push	xRadius
	push	yRadius
	push	style
	call	grDrawEllipse
	mov	result, ax
	mov	ax, savedWorld
	mov	[si+grsWorld], ax
	mov	ax, result
	ret
grDrawCircle endp

; Draw an ellipse around (x, y). Style 1 draws the outline, 2 fills it and 3 does both,
; the fill first. Returns 0, or -6 for a display Genus does not know.
grDrawEllipse proc far uses ds es si di, x:word, y:word, xRadius:word, yRadius:word, style:word
	local	result:word
	local	decisionHigh:word
	local	decisionLow:word
	local	xTermHigh:word
	local	xTermLow:word
	local	yTermHigh:word
	local	yTermLow:word
	local	xSquareHigh:word
	local	xSquareLow:word
	local	ySquareHigh:word
	local	ySquareLow:word
	local	xDoubleHigh:word
	local	xDoubleLow:word
	local	yDoubleHigh:word
	local	yDoubleLow:word
	local	drawnX:word
	local	drawnY:word
	local	clipping:word
	local	savedColor:word
	local	savedWorld:word
	local	savedLinePattern:word
	local	savedLineWidth:word
	local	savedScreenX:word
	local	savedScreenY:word
	local	patternBase:word
	LoadData
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	PlaceCenter
	push	x
	call	grWorldLocalX
	mov	x, ax
	push	y
	call	grWorldLocalY
	mov	y, ax
	push	xRadius
	call	grWorldLocalX
	mov	xRadius, ax
	push	yRadius
	call	grWorldLocalYD
	mov	yRadius, ax
PlaceCenter:
	mov	ax, [si+grsColor]
	mov	savedColor, ax
	mov	ax, [si+grsScreenX]
	mov	bx, [si+grsScreenY]
	add	x, ax
	add	y, bx
	mov	dx, style
	and	dx, 2
	je	ChooseRoutine
	mov	dx, [si+grsWorld]
	mov	savedWorld, dx
	mov	word ptr [si+grsWorld], 0
	mov	savedScreenX, ax
	mov	savedScreenY, bx
	mov	word ptr [si+grsScreenX], 0
	mov	word ptr [si+grsScreenY], 0
	mov	ax, [si+grsFillColor]
	mov	[si+grsColor], ax
	mov	bx, [si+grsLinePattern]
	mov	savedLinePattern, bx
	mov	bx, [si+grsLineWidth]
	mov	savedLineWidth, bx
	mov	word ptr [si+grsLineWidth], 1
	mov	ax, [si+grsFillPattern]
	mov	bx, 8
	mul	bx
	mov	di, offset grPattern
	add	di, ax
	mov	patternBase, di
ChooseRoutine:
	cmp	word ptr [si+grsTarget], 1
	jne	ScreenRoutine
	mov	ax, [si+grsKind]
	mov	si, offset grPPVJTbl
	jmp	short RoutineChosen
ScreenRoutine:
	mov	si, offset grPPDJTbl
	mov	ax, gxDisp
	cmp	ax, 28h
	jbe	RoutineChosen
	mov	result, -6
	jmp	DrawEllipseExit
RoutineChosen:
	shl	ax, 1
	shl	ax, 1
	add	si, ax
	call	grGetClipping
	mov	clipping, ax
; Set up the squares, their doubles and the first decision value, which is yRadius^2 -
; xRadius^2 * yRadius + xRadius^2 / 4. xTerm and yTerm hold 2 * yRadius^2 * x and 2 *
; xRadius^2 * y.
WalkEllipse:
	mov	ax, xRadius
	mul	ax
	mov	xSquareLow, ax
	mov	xSquareHigh, dx
	shl	ax, 1
	rcl	dx, 1
	mov	xDoubleLow, ax
	mov	xDoubleHigh, dx
	mov	ax, yRadius
	mul	ax
	mov	ySquareLow, ax
	mov	ySquareHigh, dx
	shl	ax, 1
	rcl	dx, 1
	mov	yDoubleLow, ax
	mov	yDoubleHigh, dx
	xor	ax, ax
	mov	xTermLow, ax
	mov	xTermHigh, ax
	mov	ax, xDoubleLow
	mov	dx, xDoubleHigh
	mov	cx, yRadius
	call	MultiplyLong
	jae	HaveYTerm
	jmp	UsePieSlice
HaveYTerm:
	mov	yTermLow, ax
	mov	yTermHigh, dx
	mov	ax, xSquareLow
	mov	dx, xSquareHigh
	sar	dx, 1
	rcr	ax, 1
	sar	dx, 1
	rcr	ax, 1
	add	ax, ySquareLow
	adc	dx, ySquareHigh
	mov	decisionLow, ax
	mov	decisionHigh, dx
	mov	ax, xSquareLow
	mov	dx, xSquareHigh
	mov	cx, yRadius
	call	MultiplyLong
	sub	decisionLow, ax
	sbb	decisionHigh, dx
	xor	bx, bx
	mov	cx, yRadius
	mov	drawnX, bx
	mov	drawnY, cx
; While the curve is flatter than 45 degrees, move one column at a time.
NextFlatStep:
	mov	ax, xTermLow
	mov	dx, xTermHigh
	sub	ax, yTermLow
	sbb	dx, yTermHigh
	jae	StartSteepPart
	call	DrawMirrored
	cmp	decisionHigh, 0
	js	FlatStepX
	dec	cx
	mov	ax, yTermLow
	mov	dx, yTermHigh
	sub	ax, xDoubleLow
	sbb	dx, xDoubleHigh
	mov	yTermLow, ax
	mov	yTermHigh, dx
	sub	decisionLow, ax
	sbb	decisionHigh, dx
FlatStepX:
	inc	bx
	mov	ax, xTermLow
	mov	dx, xTermHigh
	add	ax, yDoubleLow
	adc	dx, yDoubleHigh
	mov	xTermLow, ax
	mov	xTermHigh, dx
	add	ax, ySquareLow
	adc	dx, ySquareHigh
	add	decisionLow, ax
	adc	decisionHigh, dx
	jmp	short NextFlatStep
; Correct the decision value for the steep part, where the curve moves one row at a
; time.
StartSteepPart:
	push	bx
	push	cx
	mov	ax, xSquareLow
	mov	dx, xSquareHigh
	sub	ax, ySquareLow
	sbb	dx, ySquareHigh
	mov	bx, ax
	mov	cx, dx
	sar	dx, 1
	rcr	ax, 1
	add	ax, bx
	adc	dx, cx
	sub	ax, xTermLow
	sbb	dx, xTermHigh
	sub	ax, yTermLow
	sbb	dx, yTermHigh
	sar	dx, 1
	rcr	ax, 1
	add	decisionLow, ax
	adc	decisionHigh, dx
	pop	cx
	pop	bx
NextSteepStep:
	call	DrawMirrored
	cmp	decisionHigh, 0
	jns	SteepStepY
	inc	bx
	mov	ax, xTermLow
	mov	dx, xTermHigh
	add	ax, yDoubleLow
	adc	dx, yDoubleHigh
	mov	xTermLow, ax
	mov	xTermHigh, dx
	add	decisionLow, ax
	adc	decisionHigh, dx
SteepStepY:
	mov	ax, yTermLow
	mov	dx, yTermHigh
	sub	ax, xDoubleLow
	sbb	dx, xDoubleHigh
	mov	yTermLow, ax
	mov	yTermHigh, dx
	mov	ax, xSquareLow
	mov	dx, xSquareHigh
	sub	ax, yTermLow
	sbb	dx, yTermHigh
	add	decisionLow, ax
	adc	decisionHigh, dx
	dec	cx
	jns	NextSteepStep
	cmp	style, 2
	jge	FillFinished
	jmp	EllipseDone
; The walk ends on row 0. Asking for one more row makes DrawMirrored draw it.
FillFinished:
	mov	cx, drawnY
	inc	cx
	call	DrawMirrored
	mov	bx, offset grStatus
	mov	ax, savedColor
	mov	[bx+grsColor], ax
	mov	ax, savedLinePattern
	mov	[bx+grsLinePattern], ax
	mov	ax, savedLineWidth
	mov	[bx+grsLineWidth], ax
	mov	ax, savedWorld
	mov	[bx+grsWorld], ax
	mov	ax, savedScreenX
	mov	[bx+grsScreenX], ax
	mov	ax, savedScreenY
	mov	[bx+grsScreenY], ax
	and	style, 1
	jne	OutlinePass
	jmp	EllipseDone
OutlinePass:
	jmp	WalkEllipse
UsePieSlice:
	mov	si, offset grStatus
	test	style, 2
	je	SaveForPieSlice
	mov	ax, savedColor
	mov	[si+grsColor], ax
	jmp	short PieSliceBounds
SaveForPieSlice:
	mov	dx, [si+grsWorld]
	mov	savedWorld, dx
	mov	word ptr [si+grsWorld], 0
	mov	ax, [si+grsScreenX]
	mov	bx, [si+grsScreenY]
	mov	savedScreenX, ax
	mov	savedScreenY, bx
	mov	word ptr [si+grsScreenX], 0
	mov	word ptr [si+grsScreenY], 0
; The radii are exchanged here. The columns are taken from yRadius and the rows from
; xRadius, so a large ellipse comes out turned by 90 degrees.
PieSliceBounds:
	mov	ax, x
	mov	bx, y
	mov	cx, xRadius
	mov	dx, yRadius
	mov	si, ax
	sub	si, dx
	push	si
	mov	si, bx
	sub	si, cx
	push	si
	mov	si, ax
	add	si, dx
	push	si
	mov	si, bx
	add	si, cx
	push	si
	xor	ax, ax
	push	ax
	mov	ax, 168h
	push	ax
	mov	ax, style
	or	ax, 8000h			; whole ellipse, so no radius lines
	push	ax
	call	grDrawPieSlice
	mov	bx, offset grStatus
	test	style, 2
	je	RestoreCoordinates
	mov	dx, savedColor
	mov	[bx+grsColor], dx
	mov	dx, savedLinePattern
	mov	[bx+grsLinePattern], dx
	mov	dx, savedLineWidth
	mov	[bx+grsLineWidth], dx
RestoreCoordinates:
	mov	dx, savedWorld
	mov	[bx+grsWorld], dx
	mov	dx, savedScreenX
	mov	[bx+grsScreenX], dx
	mov	dx, savedScreenY
	mov	[bx+grsScreenY], dx
	mov	result, ax
	jmp	short DrawEllipseExit
EllipseDone:
	mov	result, 0
DrawEllipseExit:
	mov	ax, result
	ret
grDrawEllipse endp

; Draw what belongs to the offset BX, CX from the center, and keep both registers. An
; outline plots up to four mirrored points through the pixel routine at SI. A fill waits
; until CX moves to a new row, then draws the finished row above and below the center.
; BP still belongs to grDrawEllipse. The name is ours.
centerX	equ	<[bp+0Eh]>
centerY	equ	<[bp+0Ch]>
pass	equ	<[bp+6]>
lastX	equ	<[bp-20h]>
lastY	equ	<[bp-22h]>
clipPoints	equ	<[bp-24h]>
outlineColor	equ	<[bp-26h]>
patternRows	equ	<[bp-32h]>

DrawMirrored proc far
	push	bx
	push	cx
	cmp	word ptr pass, 2
	jge	FillRows
	jmp	PlotPoints
FillRows:
	cmp	cx, lastY
	jne	FillNewRow
	jmp	Remember
; grsFillTransparent is 1 for a transparent fill. Otherwise a patterned fill needs the row in
; the background color first.
FillNewRow:
	mov	bx, offset grStatus
	cmp	word ptr [bx+grsFillTransparent], 1
	je	DrawFillRow
	cmp	word ptr [bx+grsFillPattern], 0
	je	DrawFillRow
	mov	word ptr [bx+grsLinePattern], -1
	mov	ax, [bx+grsBackColor]
	mov	[bx+grsColor], ax
	push	bx
	mov	cx, centerX
	sub	cx, lastX
	push	cx
	mov	bx, centerY
	add	bx, lastY
	push	bx
	mov	ax, centerX
	add	ax, lastX
	push	ax
	push	bx
	call	grDrawLine
	mov	ax, centerY
	add	ax, lastY
	mov	bx, centerY
	sub	bx, lastY
	cmp	ax, bx
	je	BackgroundDone
	mov	cx, centerX
	sub	cx, lastX
	push	cx
	mov	bx, centerY
	sub	bx, lastY
	push	bx
	mov	ax, centerX
	add	ax, lastX
	push	ax
	push	bx
	call	grDrawLine
BackgroundDone:
	pop	bx
	mov	ax, [bx+grsFillColor]
	mov	[bx+grsColor], ax
; Rotate the pattern row so that it lines up with the screen.
DrawFillRow:
	mov	di, patternRows
	mov	cx, centerX
	sub	cx, lastX
	push	cx
	mov	bx, centerY
	add	bx, lastY
	push	bx
	mov	ax, centerX
	add	ax, lastX
	push	ax
	push	bx
	and	cx, 7
	and	bx, 7
	mov	al, [bx+di]
	mov	ah, al
	rol	ax, cl
	mov	bx, offset grStatus
	mov	[bx+grsLinePattern], ax
	call	grDrawLine
	mov	ax, centerY
	add	ax, lastY
	mov	bx, centerY
	sub	bx, lastY
	cmp	ax, bx
	jne	DrawUpperRow
	jmp	Remember
DrawUpperRow:
	mov	cx, centerX
	sub	cx, lastX
	push	cx
	mov	bx, centerY
	sub	bx, lastY
	push	bx
	mov	ax, centerX
	add	ax, lastX
	push	ax
	push	bx
	and	cx, 7
	and	bx, 7
	mov	al, [bx+di]
	mov	ah, al
	rol	ax, cl
	mov	bx, offset grStatus
	mov	[bx+grsLinePattern], ax
	call	grDrawLine
	jmp	Remember
PlotPoints:
	cmp	bx, 0
	jne	PlotBelowRight
	jmp	PlotBelowCenter
PlotBelowRight:
	mov	ax, centerX
	add	ax, bx
	mov	bx, centerY
	add	bx, cx
	cmp	word ptr clipPoints, 1
	jne	PlotBelowRightNow
	call	grClipP
	jb	PlotBelowLeft
PlotBelowRightNow:
	push	ax
	push	bx
	push	word ptr outlineColor
	call	dword ptr [si]
PlotBelowLeft:
	pop	cx
	pop	bx
	push	bx
	push	cx
	mov	ax, centerX
	sub	ax, bx
	mov	bx, centerY
	add	bx, cx
	cmp	word ptr clipPoints, 1
	jne	PlotBelowLeftNow
	call	grClipP
	jb	PlotAboveRight
PlotBelowLeftNow:
	push	ax
	push	bx
	push	word ptr outlineColor
	call	dword ptr [si]
PlotAboveRight:
	pop	cx
	pop	bx
	push	bx
	push	cx
	cmp	cx, 0
	jne	PlotAboveRightChecked
	jmp	Remember
PlotAboveRightChecked:
	mov	ax, centerX
	add	ax, bx
	mov	bx, centerY
	sub	bx, cx
	cmp	word ptr clipPoints, 1
	jne	PlotAboveRightNow
	call	grClipP
	jb	PlotAboveLeft
PlotAboveRightNow:
	push	ax
	push	bx
	push	word ptr outlineColor
	call	dword ptr [si]
PlotAboveLeft:
	pop	cx
	pop	bx
	push	bx
	push	cx
	mov	ax, centerX
	sub	ax, bx
	mov	bx, centerY
	sub	bx, cx
	cmp	word ptr clipPoints, 1
	jne	PlotAboveLeftNow
	call	grClipP
	jb	Remember
PlotAboveLeftNow:
	push	ax
	push	bx
	push	word ptr outlineColor
	call	dword ptr [si]
	jmp	short Remember
PlotBelowCenter:
	mov	ax, centerX
	mov	bx, centerY
	add	bx, cx
	cmp	word ptr clipPoints, 1
	jne	PlotBelowCenterNow
	call	grClipP
	jb	PlotAboveCenter
PlotBelowCenterNow:
	push	ax
	push	bx
	push	word ptr outlineColor
	call	dword ptr [si]
PlotAboveCenter:
	pop	cx
	pop	bx
	push	bx
	push	cx
	cmp	cx, 0
	je	Remember
	mov	ax, centerX
	mov	bx, centerY
	sub	bx, cx
	cmp	word ptr clipPoints, 1
	jne	PlotAboveCenterNow
	call	grClipP
	jb	Remember
PlotAboveCenterNow:
	push	ax
	push	bx
	push	word ptr outlineColor
	call	dword ptr [si]
Remember:
	pop	cx
	pop	bx
	mov	lastX, bx
	mov	lastY, cx
	retf
DrawMirrored endp

; Multiply the 32-bit number in DX:AX by CX. Carry is set if the result does not fit in
; 32 bits. The name is ours.
MultiplyLong proc far
	push	ax
	mov	ax, dx
	mul	cx
	or	dx, dx
	je	MultiplyLow
	pop	ax
	stc
	jmp	short MultiplyExit
MultiplyLow:
	xchg	ax, cx
	pop	dx
	mul	dx
	add	dx, cx
MultiplyExit:
	retf
MultiplyLong endp
	end
