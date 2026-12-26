; Limit text to a rectangle on the screen or image.

	.model large, pascal
	include genus.inc
	.data
	extrn txStatus:word

	.code
	public txClipPoint
	public txGetClipping
	public txGetClipRegion
	public txSetClipping
	public txSetClipRegion

; Turn clipping on with 1 or off with any other number. Returns 0.
txSetClipping proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	ax, enabled
	cmp	ax, 1
	je	StoreClipping
	mov	ax, 0
StoreClipping:
	mov	si, offset txStatus
	mov	[si+statClip], ax
	mov	result, 0
	mov	ax, result
	ret
txSetClipping endp

; Return 1 if clipping is on, otherwise 0.
txGetClipping proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset txStatus
	mov	ax, [si+statClip]
	mov	result, ax
	mov	ax, result
	ret
txGetClipping endp

; Set the clipping rectangle. The right and bottom edges are inside it. Returns 0, or
; -27 if the left or top is negative or lies beyond the opposite edge.
txSetClipRegion proc far uses ds es si di, left:word, top:word, right:word, bottom:word
	local	result:word
	LoadData
	mov	si, offset txStatus
	cmp	left, 0
	jge	CheckTop
	mov	result, -27
	jmp	short SetClipRegionExit
CheckTop:
	cmp	top, 0
	jge	CheckRight
	mov	result, -27
	jmp	short SetClipRegionExit
CheckRight:
	mov	ax, right
	cmp	ax, left
	jge	CheckBottom
	mov	result, -27
	jmp	short SetClipRegionExit
CheckBottom:
	mov	ax, bottom
	cmp	ax, top
	jge	StoreRegion
	mov	result, -27
	jmp	short SetClipRegionExit
StoreRegion:
	mov	ax, left
	mov	[si+statLeft], ax
	mov	ax, top
	mov	[si+statTop], ax
	mov	ax, right
	mov	[si+statRight], ax
	mov	ax, bottom
	mov	[si+statBottom], ax
	mov	result, 0
SetClipRegionExit:
	mov	ax, result
	ret
txSetClipRegion endp

; Copy the clipping rectangle to the four variables. Returns 0.
txGetClipRegion proc far uses ds es si di, leftPtr:dword, topPtr:dword, rightPtr:dword, bottomPtr:dword
	local	result:word
	LoadData
	mov	si, offset txStatus
	les	di, leftPtr
	mov	ax, [si+statLeft]
	mov	es:[di], ax
	les	di, topPtr
	mov	ax, [si+statTop]
	mov	es:[di], ax
	les	di, rightPtr
	mov	ax, [si+statRight]
	mov	es:[di], ax
	les	di, bottomPtr
	mov	ax, [si+statBottom]
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
txGetClipRegion endp

; Test the point AX,BX. Sets the carry flag if it is outside the clipping rectangle.
txClipPoint proc far
	push	ds
	push	si
	push	ax
	LoadData
	mov	si, offset txStatus
	pop	ax
	cmp	ax, [si+statLeft]
	jl	PointOutside
	cmp	bx, [si+statTop]
	jl	PointOutside
	cmp	ax, [si+statRight]
	jg	PointOutside
	cmp	bx, [si+statBottom]
	jg	PointOutside
	clc
	jmp	short ClipPointDone
PointOutside:
	stc
ClipPointDone:
	pop	si
	pop	ds
	retf
txClipPoint endp
	end
