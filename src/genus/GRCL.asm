; Clip points, lines and rectangles to the clipping region.
;
; The region is inclusive on all sides. The routines ending in P, L and R take values
; and answer in registers, for use inside the library. The others are their public
; versions, which take pointers and return 0, or -27 when nothing is left inside the
; region.

	.model large, pascal
	include genus.inc

grsClipping	equ	18h			; 1 while clipping is on

	.data
	extrn grStatus:word

	.code
	public grClipL
	public grClipLine
	public grClipP
	public grClipPoint
	public grClipR
	public grClipRect
	public grGetClipping
	public grGetClipRegion
	public grSetClipping
	public grSetClipRegion

; Turn clipping on with 1. Any other value turns it off.
grSetClipping proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	ax, enabled
	cmp	ax, 1
	je	StoreClipping
	mov	ax, 0
StoreClipping:
	mov	si, offset grStatus
	mov	[si+grsClipping], ax
	mov	result, 0
	mov	ax, result
	ret
grSetClipping endp

; Return 1 if clipping is on and 0 if it is off.
grGetClipping proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsClipping]
	mov	result, ax
	mov	ax, result
	ret
grGetClipping endp

; Set the clipping region. The values are stored without any checks.
grSetClipRegion proc far uses ds es si di, left:word, top:word, right:word, bottom:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, left
	mov	[si+grsClipLeft], ax
	mov	ax, top
	mov	[si+grsClipTop], ax
	mov	ax, right
	mov	[si+grsClipRight], ax
	mov	ax, bottom
	mov	[si+grsClipBottom], ax
	mov	result, 0
	mov	ax, result
	ret
grSetClipRegion endp

; Copy the clipping region to the four variables.
grGetClipRegion proc far uses ds es si di, left:dword, top:dword, right:dword, bottom:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	les	di, left
	mov	ax, [si+grsClipLeft]
	mov	es:[di], ax
	les	di, top
	mov	ax, [si+grsClipTop]
	mov	es:[di], ax
	les	di, right
	mov	ax, [si+grsClipRight]
	mov	es:[di], ax
	les	di, bottom
	mov	ax, [si+grsClipBottom]
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetClipRegion endp

; Test the point in AX (x) and BX (y). Carry is set if it lies outside the region. The
; clipping switch is not checked, and all registers are kept.
grClipP proc far
	push	ds
	push	si
	push	ax
	LoadData
	mov	si, offset grStatus
	pop	ax
	cmp	ax, [si+grsClipLeft]
	jl	PointOutside
	cmp	bx, [si+grsClipTop]
	jl	PointOutside
	cmp	ax, [si+grsClipRight]
	jg	PointOutside
	cmp	bx, [si+grsClipBottom]
	jg	PointOutside
	clc
	jmp	short PointTested
PointOutside:
	stc
PointTested:
	pop	si
	pop	ds
	retf
grClipP endp

; Cut a line to the region with the Cohen-Sutherland method. Each end gets a code with
; one bit per side it lies beyond, and the end outside is moved to one of those sides
; until both codes are zero. Returns the ends in AX, BX and CX, DX in their original
; order. Carry is set if the whole line is outside.
grClipL proc far uses ds es si di, firstX:word, firstY:word, secondX:word, secondY:word
	local	result:word
	local	codes:word
	local	swapped:word
	LoadData
	mov	swapped, 0
	mov	si, offset grStatus
LineNext:
	call	ClassifyEnds
	mov	codes, ax
	or	ah, al
	jne	LineCheckReject
	jmp	LineDone
LineCheckReject:
	mov	ax, codes
	and	ah, al
	je	LineTrim
	jmp	LineDone
; If the first point is inside, swap the points so that the first one is outside.
LineTrim:
	mov	ax, codes
	test	al, 0Fh
	jne	LineLeft
	mov	ax, firstX
	xchg	secondX, ax
	mov	firstX, ax
	mov	ax, firstY
	xchg	secondY, ax
	mov	firstY, ax
	mov	ax, codes
	xchg	ah, al
	mov	swapped, 1
LineLeft:
	test	al, 1
	je	LineTop
	mov	ax, secondY
	sub	ax, firstY
	mov	bx, [si+grsClipLeft]
	sub	bx, firstX
	imul	bx
	mov	bx, secondX
	sub	bx, firstX
	idiv	bx
	add	firstY, ax
	mov	ax, [si+grsClipLeft]
	mov	firstX, ax
	jmp	short LineAgain
LineTop:
	test	al, 2
	je	LineRight
	mov	ax, secondX
	sub	ax, firstX
	mov	bx, [si+grsClipTop]
	sub	bx, firstY
	imul	bx
	mov	bx, secondY
	sub	bx, firstY
	idiv	bx
	add	firstX, ax
	mov	ax, [si+grsClipTop]
	mov	firstY, ax
	jmp	short LineAgain
LineRight:
	test	al, 4
	je	LineBottom
	mov	ax, secondY
	sub	ax, firstY
	mov	bx, [si+grsClipRight]
	sub	bx, firstX
	imul	bx
	mov	bx, secondX
	sub	bx, firstX
	idiv	bx
	add	firstY, ax
	mov	ax, [si+grsClipRight]
	mov	firstX, ax
	jmp	short LineAgain
LineBottom:
	test	al, 8
	je	LineAgain
	mov	ax, secondX
	sub	ax, firstX
	mov	bx, [si+grsClipBottom]
	sub	bx, firstY
	imul	bx
	mov	bx, secondY
	sub	bx, firstY
	idiv	bx
	add	firstX, ax
	mov	ax, [si+grsClipBottom]
	mov	firstY, ax
LineAgain:
	jmp	LineNext
LineDone:
	mov	ax, firstX
	mov	bx, firstY
	mov	cx, secondX
	mov	dx, secondY
	cmp	swapped, 1
	jne	LineInOrder
	xchg	ax, cx
	xchg	bx, dx
LineInOrder:
	mov	result, ax
	clc
	cmp	codes, 0
	je	ClipLExit
	stc
ClipLExit:
	mov	ax, result
	ret
grClipL endp

; Cut a rectangle, given by two opposite corners, to the region. This works like
; grClipL, but a corner simply moves to the side it lies beyond. The answer has the same
; form.
grClipR proc far uses ds es si di, firstX:word, firstY:word, secondX:word, secondY:word
	local	result:word
	local	codes:word
	local	swapped:word
	LoadData
	mov	swapped, 0
	mov	si, offset grStatus
RectNext:
	call	ClassifyEnds
	mov	codes, ax
	or	ah, al
	jne	RectCheckReject
	jmp	short RectDone
RectCheckReject:
	mov	ax, codes
	and	ah, al
	je	RectTrim
	jmp	short RectDone
; If the first corner is inside, swap the corners so that the first one is outside.
RectTrim:
	mov	ax, codes
	test	al, 0Fh
	jne	RectLeft
	mov	ax, firstX
	xchg	secondX, ax
	mov	firstX, ax
	mov	ax, firstY
	xchg	secondY, ax
	mov	firstY, ax
	mov	ax, codes
	xchg	ah, al
	mov	swapped, 1
RectLeft:
	test	al, 1
	je	RectTop
	mov	ax, [si+grsClipLeft]
	mov	firstX, ax
	jmp	short RectAgain
RectTop:
	test	al, 2
	je	RectRight
	mov	ax, [si+grsClipTop]
	mov	firstY, ax
	jmp	short RectAgain
RectRight:
	test	al, 4
	je	RectBottom
	mov	ax, [si+grsClipRight]
	mov	firstX, ax
	jmp	short RectAgain
RectBottom:
	test	al, 8
	je	RectAgain
	mov	ax, [si+grsClipBottom]
	mov	firstY, ax
RectAgain:
	jmp	short RectNext
RectDone:
	mov	ax, firstX
	mov	bx, firstY
	mov	cx, secondX
	mov	dx, secondY
	cmp	swapped, 1
	jne	RectInOrder
	xchg	ax, cx
	xchg	bx, dx
RectInOrder:
	mov	result, ax
	clc
	cmp	codes, 0
	je	ClipRExit
	stc
ClipRExit:
	mov	ax, result
	ret
grClipR endp

; Return the code of the caller's first point in AL and its second point in AH. The bits
; are 1 for left of the region, 2 above, 4 right and 8 below. SI points to grStatus. BP
; still belongs to grClipL or grClipR. The name is ours.
endX1	equ	<[bp+0Ch]>
endY1	equ	<[bp+0Ah]>
endX2	equ	<[bp+8]>
endY2	equ	<[bp+6]>

ClassifyEnds proc far
	xor	ax, ax
	mov	cx, endX1
	mov	dx, endY1
	cmp	cx, [si+grsClipLeft]
	jge	FirstTop
	or	al, 1
FirstTop:
	cmp	dx, [si+grsClipTop]
	jge	FirstRight
	or	al, 2
FirstRight:
	cmp	cx, [si+grsClipRight]
	jle	FirstBottom
	or	al, 4
FirstBottom:
	cmp	dx, [si+grsClipBottom]
	jle	SecondLeft
	or	al, 8
SecondLeft:
	mov	cx, endX2
	mov	dx, endY2
	cmp	cx, [si+grsClipLeft]
	jge	SecondTop
	or	ah, 1
SecondTop:
	cmp	dx, [si+grsClipTop]
	jge	SecondRight
	or	ah, 2
SecondRight:
	cmp	cx, [si+grsClipRight]
	jle	SecondBottom
	or	ah, 4
SecondBottom:
	cmp	dx, [si+grsClipBottom]
	jle	Classified
	or	ah, 8
Classified:
	retf
ClassifyEnds endp

; Return 0 if the point is inside the clipping region and -27 if it is not.
grClipPoint proc far uses ds es si di, x:word, y:word
	local	result:word
	LoadData
	mov	ax, x
	mov	bx, y
	call	grClipP
	jae	PointInside
	mov	result, -27
	jmp	short ClipPointExit
PointInside:
	mov	result, 0
ClipPointExit:
	mov	ax, result
	ret
grClipPoint endp

; Clip a line in place. The variables are left alone if it lies outside.
grClipLine proc far uses ds es si di, x1:dword, y1:dword, x2:dword, y2:dword
	local	result:word
	LoadData
	les	di, x1
	push	word ptr es:[di]
	les	di, y1
	push	word ptr es:[di]
	les	di, x2
	push	word ptr es:[di]
	les	di, y2
	push	word ptr es:[di]
	call	grClipL
	jae	StoreLine
	mov	result, -27
	jmp	short ClipLineExit
StoreLine:
	les	di, x1
	mov	es:[di], ax
	les	di, y1
	mov	es:[di], bx
	les	di, x2
	mov	es:[di], cx
	les	di, y2
	mov	es:[di], dx
	mov	result, 0
ClipLineExit:
	mov	ax, result
	ret
grClipLine endp

; Clip a rectangle in place. The variables are left alone if it lies outside.
grClipRect proc far uses ds es si di, x1:dword, y1:dword, x2:dword, y2:dword
	local	result:word
	LoadData
	les	di, x1
	push	word ptr es:[di]
	les	di, y1
	push	word ptr es:[di]
	les	di, x2
	push	word ptr es:[di]
	les	di, y2
	push	word ptr es:[di]
	call	grClipR
	jae	StoreRect
	mov	result, -27
	jmp	short ClipRectExit
StoreRect:
	les	di, x1
	mov	es:[di], ax
	les	di, y1
	mov	es:[di], bx
	les	di, x2
	mov	es:[di], cx
	les	di, y2
	mov	es:[di], dx
	mov	result, 0
ClipRectExit:
	mov	ax, result
	ret
grClipRect endp
	end
