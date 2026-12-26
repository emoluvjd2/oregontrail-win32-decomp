; Draw outlined and filled polygons.
;
; A fill builds a list of edges in the work buffer and walks down the rows, drawing
; between pairs of edges. The buffer starts with one word per row: the offset of the
; first edge that begins on that row, or 0. The edge records follow. Positions are kept
; in thousandths of a pixel.

	.model large, pascal
	include genus.inc
	extrn grDrawLine:far
	extrn grWorldLocalX:far
	extrn grWorldLocalY:far

; One edge in the work buffer.
edgeLastRow	equ	0
edgeX		equ	2			; long, in thousandths
edgeStep	equ	6			; long, added for each row
edgeNext	equ	0Ah			; offset of the next edge, or 0
EDGE_SIZE	equ	0Ch
SCALE		equ	3E8h

	.data
	extrn grPattern:word
	extrn grStatus:word
	extrn gxBufMax:word
	extrn gxBufPtr:dword

	.code
	public grDrawPoly

; Build the edge lists for the points at *pointsAt and return the first and last row
; through the two pointers. If the points must be moved to the viewport or converted
; from world coordinates, the changed copy goes at the end of the work buffer and
; *pointsAt is changed to it. Returns 0, or -2 if the buffer is too small. The size of
; the row table itself is not checked before it is cleared. The name is ours.
BuildEdges proc far uses ds es si di, pointsAt:dword, count:word, firstRowAt:dword, lastRowAt:dword
	local	result:word
	local	worldMode:word
	local	index:word
	local	beforeX:word
	local	beforeY:word
	local	startX:word
	local	startY:word
	local	endX:word
	local	endY:word
	local	afterX:word
	local	afterY:word
	local	startRow:word
	local	originX:word
	local	originY:word
	local	edge:word
	local	nextFree:word
	local	roomEnd:word
	local	highest:word
	local	lowest:word
	local	unused:word
	LoadData
	cld
	mov	ax, gxBufMax
	sub	ax, EDGE_SIZE
	mov	roomEnd, ax
	mov	si, offset grStatus
	mov	bx, [si+grsWorld]
	mov	worldMode, bx
	mov	ax, [si+grsScreenX]
	mov	originX, ax
	or	bx, ax
	mov	ax, [si+grsScreenY]
	mov	originY, ax
	or	bx, ax
	or	bx, bx
	jne	CopyPoints
	lds	si, pointsAt
	lds	si, dword ptr [si]
	mov	cx, count
	inc	si
	inc	si
	lodsw
	mov	bx, ax
	mov	dx, ax
	dec	cx
ScanRow:
	inc	si
	inc	si
	lodsw
	cmp	ax, bx
	jge	CheckLowest
	mov	bx, ax
	loop	ScanRow
	jmp	short RowsScanned
CheckLowest:
	cmp	ax, dx
	jle	ScanNextRow
	mov	dx, ax
ScanNextRow:
	loop	ScanRow
RowsScanned:
	mov	highest, bx
	mov	lowest, dx
	sub	dx, bx
	inc	dx
	jmp	ClearRows
; Copy the points, moved and converted, to the end of the work buffer.
CopyPoints:
	mov	bx, count
	shl	bx, 1
	shl	bx, 1
	mov	dx, gxBufMax
	les	di, gxBufPtr
	lds	si, pointsAt
	lds	si, dword ptr [si]
	mov	ax, ds
	mov	cx, si
	lds	si, pointsAt
	add	di, dx
	sub	di, bx
	mov	[si], di
	mov	[si+2], es
	sub	roomEnd, bx
	jae	StartCopy
	mov	result, -2
	jmp	BuildEdgesExit
StartCopy:
	mov	ds, ax
	mov	si, cx
	mov	ax, 7FFFh
	mov	highest, ax
	mov	ax, 8000h
	mov	lowest, ax
	mov	cx, count
CopyPoint:
	lodsw
	mov	bx, ax
	lodsw
	cmp	worldMode, 1
	jne	AddScreenOrigin
	push	cx
	push	ax
	push	bx
	call	grWorldLocalX
	mov	edge, ax
	call	grWorldLocalY
	mov	bx, edge
	pop	cx
AddScreenOrigin:
	add	bx, originX
	add	ax, originY
	cmp	ax, highest
	jge	CheckCopyLowest
	mov	highest, ax
CheckCopyLowest:
	cmp	ax, lowest
	jle	StorePoint
	mov	lowest, ax
StorePoint:
	xchg	ax, bx
	stosw
	mov	ax, bx
	stosw
	loop	CopyPoint
	mov	dx, lowest
	sub	dx, highest
	inc	dx
ClearRows:
	mov	cx, dx
	shl	dx, 1
	mov	nextFree, dx
	LoadData
	les	di, gxBufPtr
	mov	si, di
	xor	ax, ax
	rep stosw
	mov	di, si
	lds	si, pointsAt
	lds	si, dword ptr [si]
	mov	bx, count
	sub	bx, 3
	shl	bx, 1
	shl	bx, 1
	mov	ax, [bx+si]
	mov	beforeX, ax
	mov	ax, [bx+si+2]
	mov	beforeY, ax
	add	bx, 4
	mov	ax, [bx+si]
	mov	startX, ax
	mov	ax, [bx+si+2]
	mov	startY, ax
	add	bx, 4
	mov	ax, [bx+si]
	mov	endX, ax
	mov	ax, [bx+si+2]
	mov	endY, ax
	xor	ax, ax
	mov	index, ax
NextEdge:
	mov	bx, index
	shl	bx, 1
	shl	bx, 1
	mov	ax, [bx+si]
	mov	afterX, ax
	mov	ax, [bx+si+2]
	mov	afterY, ax
	mov	ax, startY
	cmp	ax, endY
	jne	CheckEdgeRoom
	jmp	EdgeDone
CheckEdgeRoom:
	mov	ax, nextFree
	cmp	ax, roomEnd
	jbe	NewEdge
	mov	result, -2
	jmp	BuildEdgesExit
; The step is the change in x per row. Dividing first and scaling the remainder
; separately keeps the numbers in range.
NewEdge:
	mov	bx, nextFree
	mov	edge, bx
	mov	word ptr es:[bx+di+edgeNext], 0
	add	bx, EDGE_SIZE
	mov	nextFree, bx
	mov	ax, endX
	cmp	ax, startX
	jne	FindStep
	mov	bx, edge
	xor	ax, ax
	mov	es:[bx+di+edgeStep], ax
	mov	es:[bx+di+edgeStep+2], ax
	jmp	short FindRows
FindStep:
	sub	ax, startX
	cwd
	mov	cx, endY
	sub	cx, startY
	idiv	cx
	push	dx
	mov	dx, SCALE
	imul	dx
	mov	bx, edge
	mov	es:[bx+di+edgeStep], ax
	mov	es:[bx+di+edgeStep+2], dx
	pop	ax
	mov	dx, SCALE
	imul	dx
	idiv	cx
	cwd
	add	es:[bx+di+edgeStep], ax
	adc	es:[bx+di+edgeStep+2], dx
; An edge stops one row early where the outline continues in the same direction, so that
; the shared corner is not counted twice. At a peak or valley both edges keep it.
FindRows:
	mov	ax, endY
	cmp	ax, startY
	jle	EdgeGoesUp
	cmp	afterY, ax
	jl	StoreDownEdge
	dec	ax
StoreDownEdge:
	mov	bx, edge
	mov	es:[bx+di+edgeLastRow], ax
	mov	ax, startY
	mov	startRow, ax
	mov	ax, startX
	mov	dx, SCALE
	imul	dx
	mov	es:[bx+di+edgeX+2], dx
	mov	es:[bx+di+edgeX], ax
	jmp	short LinkEdge
EdgeGoesUp:
	mov	ax, startY
	cmp	beforeY, ax
	jl	StoreUpEdge
	dec	ax
StoreUpEdge:
	mov	bx, edge
	mov	es:[bx+di+edgeLastRow], ax
	mov	ax, endY
	mov	startRow, ax
	mov	ax, endX
	mov	dx, SCALE
	imul	dx
	mov	es:[bx+di+edgeX+2], dx
	mov	es:[bx+di+edgeX], ax
LinkEdge:
	mov	bx, startRow
	sub	bx, highest
	shl	bx, 1
	cmp	word ptr es:[bx+di], 0
	jne	FollowRow
	mov	ax, edge
	mov	es:[bx+di], ax
	jmp	short EdgeDone
FollowRow:
	mov	bx, es:[bx+di]
FindRowEnd:
	cmp	word ptr es:[bx+di+edgeNext], 0
	je	AppendEdge
	mov	bx, es:[bx+di+edgeNext]
	jmp	short FindRowEnd
AppendEdge:
	mov	ax, edge
	mov	es:[bx+di+edgeNext], ax
EdgeDone:
	inc	index
	mov	ax, index
	cmp	ax, count
	jge	ReturnRows
	mov	ax, startX
	mov	beforeX, ax
	mov	ax, startY
	mov	beforeY, ax
	mov	ax, endX
	mov	startX, ax
	mov	ax, endY
	mov	startY, ax
	mov	ax, afterX
	mov	endX, ax
	mov	ax, afterY
	mov	endY, ax
	jmp	NextEdge
ReturnRows:
	les	di, firstRowAt
	mov	ax, highest
	mov	es:[di], ax
	les	di, lastRowAt
	mov	ax, lowest
	mov	es:[di], ax
	mov	result, 0
BuildEdgesExit:
	mov	ax, result
	ret
BuildEdges endp

; Sort the linked list of active edges from left to right by exchanging links. Returns
; the new first edge. The high words are compared as unsigned numbers, so an edge left
; of column 0 sorts after all the others. The name is ours.
SortEdges proc far uses ds es si di, first:word
	local	result:word
	local	current:word
	local	previous:word
	local	scan:word
	local	leftmost:word
	local	beforeLeftmost:word
	local	afterLeftmost:word
	LoadData
	les	di, gxBufPtr
	mov	previous, 0
	mov	ax, first
	mov	current, ax
PlaceNext:
	cmp	current, 0
	jne	FindLeftmost
	jmp	EdgesSorted
FindLeftmost:
	mov	bx, current
	mov	leftmost, bx
	mov	scan, bx
CompareNext:
	cmp	word ptr es:[bx+di+edgeNext], 0
	je	MoveLeftmost
	mov	bx, es:[bx+di+edgeNext]
	mov	dx, es:[bx+di+edgeX+2]
	mov	ax, es:[bx+di+edgeX]
	mov	cx, bx
	mov	bx, leftmost
	cmp	dx, es:[bx+di+edgeX+2]
	ja	SkipEdge
	jb	NewLeftmost
	cmp	ax, es:[bx+di+edgeX]
	jae	SkipEdge
NewLeftmost:
	mov	ax, scan
	mov	beforeLeftmost, ax
	mov	leftmost, cx
SkipEdge:
	mov	bx, scan
	mov	bx, es:[bx+di+edgeNext]
	mov	scan, bx
	jmp	short CompareNext
; Exchange the leftmost edge with the current one. If they are neighbors, the current
; edge briefly points to itself until its link is replaced below.
MoveLeftmost:
	mov	bx, leftmost
	cmp	bx, current
	je	EdgePlaced
	mov	ax, es:[bx+di+edgeNext]
	mov	afterLeftmost, ax
	mov	bx, current
	mov	ax, es:[bx+di+edgeNext]
	cmp	ax, leftmost
	jne	LinkLeftmost
	mov	ax, bx
LinkLeftmost:
	mov	bx, leftmost
	mov	es:[bx+di+edgeNext], ax
	cmp	previous, 0
	jne	LinkPrevious
	mov	first, bx
	jmp	short LinkCurrent
LinkPrevious:
	mov	ax, bx
	mov	bx, previous
	mov	es:[bx+di+edgeNext], ax
LinkCurrent:
	mov	ax, current
	mov	bx, beforeLeftmost
	mov	es:[bx+di+edgeNext], ax
	mov	bx, ax
	mov	ax, afterLeftmost
	mov	es:[bx+di+edgeNext], ax
	mov	bx, leftmost
EdgePlaced:
	mov	previous, bx
	mov	bx, es:[bx+di+edgeNext]
	mov	current, bx
	jmp	PlaceNext
EdgesSorted:
	mov	ax, first
	mov	result, ax
	mov	ax, result
	ret
SortEdges endp

; Draw one row of a patterned fill. The return value is never set. The name is ours.
DrawPatternSpan proc far uses ds es si di, left:word, row:word, right:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, left
	cmp	ax, right
	jle	SpanOrdered
	xchg	right, ax
	mov	left, ax
SpanOrdered:
	cmp	word ptr [si+grsFillTransparent], 1
	je	DrawSpanPattern
	mov	word ptr [si+grsLinePattern], -1
	mov	ax, [si+grsBackColor]
	mov	[si+grsColor], ax
	push	left
	push	row
	push	right
	push	row
	call	grDrawLine
	mov	ax, [si+grsFillColor]
	mov	[si+grsColor], ax
; Rotate the pattern row so that it lines up with the screen.
DrawSpanPattern:
	mov	ax, [si+grsFillPattern]
	mov	bx, 8
	mul	bx
	mov	di, offset grPattern
	add	di, ax
	mov	cx, left
	and	cx, 7
	mov	bx, row
	and	bx, 7
	mov	al, [bx+di]
	mov	ah, al
	rol	ax, cl
	mov	[si+grsLinePattern], ax
	push	left
	push	row
	push	right
	push	row
	call	grDrawLine
	mov	ax, result
	ret
DrawPatternSpan endp

; Fill a polygon by the even-odd rule. The list of active edges holds those that cross
; the current row. Returns 0 or the error from BuildEdges. The name is ours.
FillPolygon proc far uses ds es si di, points:dword, count:word
	local	result:word
	local	savedColor:word
	local	savedLinePattern:word
	local	savedLineWidth:word
	local	savedWorld:word
	local	savedScreenX:word
	local	savedScreenY:word
	local	left:word
	local	right:word
	local	firstRow:word
	local	lastRow:word
	local	unused[4]:byte
	local	active:word
	local	row:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsColor]
	mov	savedColor, ax
	mov	ax, [si+grsFillColor]
	mov	[si+grsColor], ax
	mov	ax, [si+grsLinePattern]
	mov	savedLinePattern, ax
	mov	word ptr [si+grsLinePattern], -1
	mov	ax, [si+grsLineWidth]
	mov	savedLineWidth, ax
	mov	word ptr [si+grsLineWidth], 1
	mov	ax, [si+grsWorld]
	mov	savedWorld, ax
	mov	ax, [si+grsScreenX]
	mov	savedScreenX, ax
	mov	ax, [si+grsScreenY]
	mov	savedScreenY, ax
	les	di, gxBufPtr
	lea	ax, points
	push	ss
	push	ax
	push	count
	lea	ax, firstRow
	push	ss
	push	ax
	lea	ax, lastRow
	push	ss
	push	ax
	call	BuildEdges
	cmp	ax, 0
	je	EdgesBuilt
	mov	result, ax
	jmp	RestoreStatus
EdgesBuilt:
	mov	word ptr [si+grsWorld], 0
	xor	ax, ax
	mov	[si+grsScreenX], ax
	mov	[si+grsScreenY], ax
	mov	active, 0
	mov	bx, firstRow
	mov	row, bx
NextRow:
	mov	bx, row
	sub	bx, firstRow
	shl	bx, 1
	mov	dx, es:[bx+di]
	cmp	dx, 0
	je	SortActive
	cmp	active, 0
	jne	FindActiveEnd
	mov	active, dx
	jmp	short SortActive
FindActiveEnd:
	mov	bx, active
FollowActive:
	cmp	word ptr es:[bx+di+edgeNext], 0
	je	AddStarting
	mov	bx, es:[bx+di+edgeNext]
	jmp	short FollowActive
AddStarting:
	mov	es:[bx+di+edgeNext], dx
SortActive:
	push	active
	call	SortEdges
	mov	active, ax
	mov	bx, ax
NextSpan:
	cmp	bx, 0
	je	DropFirst
	mov	dx, es:[bx+di+edgeX+2]
	mov	ax, es:[bx+di+edgeX]
	mov	cx, SCALE
	idiv	cx
	mov	left, ax
	mov	bx, es:[bx+di+edgeNext]
	mov	dx, es:[bx+di+edgeX+2]
	mov	ax, es:[bx+di+edgeX]
	mov	cx, SCALE
	idiv	cx
	mov	right, ax
	mov	bx, es:[bx+di+edgeNext]
	push	bx
	cmp	word ptr [si+grsFillPattern], 0
	je	SolidSpan
	push	left
	push	row
	push	right
	call	DrawPatternSpan
	jmp	short SpanDone
SolidSpan:
	push	left
	push	row
	push	right
	push	row
	call	grDrawLine
SpanDone:
	pop	bx
	jmp	short NextSpan
; Drop the edges that end on this row, first at the head of the list.
DropFirst:
	mov	bx, active
	cmp	bx, 0
	je	DropOthers
	mov	ax, row
	cmp	es:[bx+di+edgeLastRow], ax
	jne	DropOthers
	mov	bx, es:[bx+di+edgeNext]
	mov	active, bx
	jmp	short DropFirst
DropOthers:
	cmp	bx, 0
	je	MoveEdges
	mov	bx, active
CheckFollowing:
	cmp	word ptr es:[bx+di+edgeNext], 0
	je	MoveEdges
	mov	ax, row
	push	bx
	mov	bx, es:[bx+di+edgeNext]
	mov	dx, es:[bx+di+edgeNext]
	cmp	es:[bx+di+edgeLastRow], ax
	pop	bx
	jne	KeepEdge
	mov	es:[bx+di+edgeNext], dx
	jmp	short FollowingDone
KeepEdge:
	mov	bx, es:[bx+di+edgeNext]
FollowingDone:
	jmp	short CheckFollowing
MoveEdges:
	mov	bx, active
MoveEdge:
	cmp	bx, 0
	je	RowDone
	mov	dx, es:[bx+di+edgeStep+2]
	mov	ax, es:[bx+di+edgeStep]
	add	es:[bx+di+edgeX], ax
	adc	es:[bx+di+edgeX+2], dx
	mov	bx, es:[bx+di+edgeNext]
	jmp	short MoveEdge
RowDone:
	inc	row
	mov	ax, row
	cmp	ax, lastRow
	jg	FillSuccess
	cmp	ax, 7FFFh
	jg	FillSuccess
	jmp	NextRow
FillSuccess:
	mov	result, 0
RestoreStatus:
	mov	ax, savedColor
	mov	[si+grsColor], ax
	mov	ax, savedLinePattern
	mov	[si+grsLinePattern], ax
	mov	ax, savedLineWidth
	mov	[si+grsLineWidth], ax
	mov	ax, savedWorld
	mov	[si+grsWorld], ax
	mov	ax, savedScreenX
	mov	[si+grsScreenX], ax
	mov	ax, savedScreenY
	mov	[si+grsScreenY], ax
	mov	ax, result
	ret
FillPolygon endp

; Draw a polygon from an array of x and y pairs. Style 1 draws the outline, 2 fills it
; and 3 does both. The outline is closed automatically only for style 3. Returns 0,
; -4010 for fewer than two points, or -2 if the work buffer is too small for the edges.
grDrawPoly proc far uses ds es si di, points:dword, count:word, style:word
	local	result:word
	local	firstX:word
	local	firstY:word
	LoadData
	cmp	count, 1
	ja	CheckStyle
	mov	result, -4010
	jmp	DrawPolyExit
CheckStyle:
	mov	si, offset grStatus
	cmp	style, 2
	jae	FillInside
	jmp	short DrawOutline
FillInside:
	push	word ptr points+2
	push	word ptr points
	push	count
	call	FillPolygon
	cmp	ax, 0
	je	CheckOutline
	mov	result, ax
	jmp	short PolyFinish
CheckOutline:
	mov	ax, style
	and	ax, 1
	je	PolySuccess
; Each side leaves out its first point, which the side before it has already drawn.
DrawOutline:
	mov	word ptr [si+grsFirstPixel], 0
	les	di, points
	mov	si, count
	mov	ax, es:[di]
	mov	firstX, ax
	mov	ax, es:[di+2]
	mov	firstY, ax
	dec	si
NextSide:
	push	word ptr es:[di]
	push	word ptr es:[di+2]
	add	di, 4
	push	word ptr es:[di]
	push	word ptr es:[di+2]
	call	grDrawLine
	dec	si
	jne	NextSide
	cmp	style, 2
	jl	PolySuccess
	mov	cx, firstX
	mov	dx, firstY
	cmp	cx, es:[di]
	jne	CloseOutline
	cmp	dx, es:[di+2]
	je	PolySuccess
CloseOutline:
	push	word ptr es:[di]
	push	word ptr es:[di+2]
	push	cx
	push	dx
	call	grDrawLine
PolySuccess:
	mov	result, 0
PolyFinish:
	mov	si, offset grStatus
	mov	word ptr [si+grsFirstPixel], 1
DrawPolyExit:
	mov	ax, result
	ret
grDrawPoly endp
	end
