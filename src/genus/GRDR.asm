; Draw rectangles and squares.
;
; Style 1 draws the outline, 2 fills the inside and 3 does both. Everything is built
; from horizontal and vertical lines, except that a plain solid block uses the faster
; grClearArea. A new color or pattern is passed by changing grStatus and restoring it.

	.model large, pascal
	include genus.inc

	extrn grClearArea:far
	extrn grDrawLine:far
	extrn grGetAspect:far
	extrn grWorldLocalX:far
	extrn grWorldLocalY:far
	extrn grWorldLocalYD:far
	.data
	extrn grPattern:word
	extrn grStatus:word

	.code
	public grDrawRect
	public grDrawSquare

; Draw a square with the given corner. The side is measured in rows, and the width is
; stretched by the display's aspect ratio so the result looks square on the screen.
grDrawSquare proc far uses ds es si di, left:word, top:word, side:word, style:word
	local	result:word
	local	right:word
	local	bottom:word
	local	savedWorld:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsWorld]
	mov	savedWorld, ax
	cmp	ax, 1
	jne	SquareSize
	mov	word ptr [si+grsWorld], 0
	push	left
	call	grWorldLocalX
	mov	left, ax
	push	top
	call	grWorldLocalY
	mov	top, ax
	push	side
	call	grWorldLocalYD
	mov	side, ax
SquareSize:
	call	grGetAspect
	mov	bx, side
	mul	bx
	mov	bx, 64h
	div	bx
	add	ax, left
	mov	right, ax
	mov	ax, top
	add	ax, side
	mov	bottom, ax
	push	left
	push	top
	push	right
	push	bottom
	push	style
	call	grDrawRect
	mov	result, ax
	mov	ax, savedWorld
	mov	[si+grsWorld], ax
	mov	ax, result
	ret
grDrawSquare endp

; Draw a rectangle that includes both corners, given in any order. Returns 0. The
; outline is centered on the edges, so a thick line spreads outward as well as inward.
; World coordinates are switched off while the lines are drawn.
grDrawRect proc far uses ds es si di, left:word, top:word, right:word, bottom:word, style:word
	local	result:word
	local	savedWorld:word
	local	savedColor:word
	local	savedBackColor:word
	local	savedLinePattern:word
	local	savedLineWidth:word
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
	jge	CornersOrdered
	xchg	left, ax
	mov	right, ax
CornersOrdered:
	mov	ax, [si+grsWorld]
	mov	savedWorld, ax
	mov	word ptr [si+grsWorld], 0
	cmp	style, 2
	jne	CheckInside
	jmp	FillInside
CheckInside:
	mov	bx, [si+grsLineWidth]
	dec	bx
	mov	ax, bottom
	sub	ax, top
	dec	ax
	sub	ax, bx
	cmp	ax, 1
	jl	BorderOnly
	mov	ax, right
	sub	ax, left
	dec	ax
	sub	ax, bx
	cmp	ax, 1
	jge	DrawSides
; The outline leaves no room inside, so draw one block in the outline color.
BorderOnly:
	mov	bx, [si+grsLineWidth]
	shr	bx, 1
	sub	left, bx
	sub	top, bx
	add	right, bx
	add	bottom, bx
	mov	ax, [si+grsLinePattern]
	mov	savedLinePattern, ax
	mov	bx, [si+grsColor]
	cmp	word ptr [si+grsLinePattern], -1
	je	CheckBorderOperation
	jmp	PrepareRows
CheckBorderOperation:
	cmp	word ptr [si+grsOperation], 0
	jne	BorderRows
	jmp	ClearBlock
BorderRows:
	jmp	PrepareRows
DrawSides:
	mov	di, [si+grsLineWidth]
	shr	di, 1
	mov	ax, left
	sub	ax, di
	push	ax
	push	bottom
	mov	ax, right
	add	ax, di
	push	ax
	push	bottom
	call	grDrawLine
	mov	ax, right
	add	ax, di
	push	ax
	push	top
	mov	ax, left
	sub	ax, di
	push	ax
	push	top
	call	grDrawLine
	inc	di
	push	left
	mov	ax, top
	add	ax, di
	push	ax
	push	left
	mov	ax, bottom
	sub	ax, di
	push	ax
	call	grDrawLine
	push	right
	mov	ax, bottom
	sub	ax, di
	push	ax
	push	right
	mov	ax, top
	add	ax, di
	push	ax
	call	grDrawLine
	test	style, 2
	jne	ShrinkToInside
	jmp	Finish
ShrinkToInside:
	add	left, di
	add	top, di
	sub	right, di
	sub	bottom, di
FillInside:
	mov	bx, [si+grsFillColor]
	cmp	word ptr [si+grsFillPattern], 0
	jne	PatternRows
	cmp	word ptr [si+grsOperation], 0
	jne	SolidRows
; grClearArea paints with the background color, so lend it the color in BX.
ClearBlock:
	mov	ax, [si+grsBackColor]
	mov	savedBackColor, ax
	mov	[si+grsBackColor], bx
	push	left
	push	top
	push	right
	push	bottom
	call	grClearArea
	mov	ax, savedBackColor
	mov	[si+grsBackColor], ax
	jmp	Finish
SolidRows:
	mov	ax, [si+grsLinePattern]
	mov	savedLinePattern, ax
	mov	word ptr [si+grsLinePattern], -1
PrepareRows:
	mov	ax, [si+grsColor]
	mov	savedColor, ax
	mov	[si+grsColor], bx
	mov	ax, [si+grsLineWidth]
	mov	savedLineWidth, ax
	mov	word ptr [si+grsLineWidth], 1
	mov	di, top
NextSolidRow:
	push	left
	push	di
	push	right
	push	di
	call	grDrawLine
	inc	di
	cmp	di, bottom
	jle	NextSolidRow
	jmp	RestoreLineStyle
; A fill pattern has eight bytes, one per row. Rotating a row by the left edge keeps the
; pattern lined up with the screen instead of with the rectangle.
PatternRows:
	mov	ax, [si+grsColor]
	mov	savedColor, ax
	mov	[si+grsColor], bx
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
	mov	cx, left
	and	cx, 7
	mov	bx, top
	and	bx, 7
	mov	dx, top
; Unless the fill is transparent, draw the row in the background color first.
; grsFillTransparent is 1 for a transparent fill.
NextPatternRow:
	cmp	word ptr [si+grsFillTransparent], 1
	je	DrawPattern
	mov	word ptr [si+grsLinePattern], -1
	mov	ax, [si+grsBackColor]
	mov	[si+grsColor], ax
	push	bx
	push	cx
	push	dx
	push	left
	push	dx
	push	right
	push	dx
	call	grDrawLine
	pop	dx
	pop	cx
	pop	bx
	mov	ax, [si+grsFillColor]
	mov	[si+grsColor], ax
DrawPattern:
	mov	al, [bx+di]
	mov	ah, al
	rol	ax, cl
	mov	[si+grsLinePattern], ax
	push	bx
	push	cx
	push	dx
	push	left
	push	dx
	push	right
	push	dx
	call	grDrawLine
	pop	dx
	pop	cx
	pop	bx
	inc	bx
	and	bx, 7
	inc	dx
	cmp	dx, bottom
	jle	NextPatternRow
RestoreLineStyle:
	mov	ax, savedColor
	mov	[si+grsColor], ax
	mov	ax, savedLinePattern
	mov	[si+grsLinePattern], ax
	mov	ax, savedLineWidth
	mov	[si+grsLineWidth], ax
Finish:
	mov	si, offset grStatus
	mov	word ptr [si+grsFirstPixel], 1
	mov	ax, savedWorld
	mov	[si+grsWorld], ax
	mov	result, 0
	mov	ax, result
	ret
grDrawRect endp
	end
