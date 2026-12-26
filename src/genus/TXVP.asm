; The text viewport.
;
; Text coordinates count from the top left corner of the viewport, and txWrapString breaks
; its lines at the right edge. The viewport does not clip. txSetClipRegion does that.

	.model large, pascal
	include genus.inc

	.data
	extrn txStatus:word

	.code
	public txGetViewPort
	public txSetViewPort

; Return the four edges of the viewport.
txGetViewPort proc far uses ds es si di, left:dword, top:dword, right:dword, bottom:dword
	local	result:word
	LoadData
	mov	si, offset txStatus
	les	di, left
	mov	ax, [si+statOriginX]
	mov	es:[di], ax
	les	di, top
	mov	ax, [si+statOriginY]
	mov	es:[di], ax
	les	di, right
	mov	ax, [si+statViewRight]
	mov	es:[di], ax
	les	di, bottom
	mov	ax, [si+statViewBottom]
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
txGetViewPort endp

; Set the viewport. Returns -27 if the left or top is negative, or if the right or bottom
; comes before it.
txSetViewPort proc far uses ds es si di, left:word, top:word, right:word, bottom:word
	local	result:word
	LoadData
	mov	si, offset txStatus
	cmp	left, 0
	jge	CheckTop
	mov	result, -27
	jmp	short SetViewPortExit
CheckTop:
	cmp	top, 0
	jge	CheckRight
	mov	result, -27
	jmp	short SetViewPortExit
CheckRight:
	mov	ax, right
	cmp	ax, left
	jge	CheckBottom
	mov	result, -27
	jmp	short SetViewPortExit
CheckBottom:
	mov	ax, bottom
	cmp	ax, top
	jge	StoreViewport
	mov	result, -27
	jmp	short SetViewPortExit
StoreViewport:
	mov	ax, left
	mov	[si+statOriginX], ax
	mov	ax, top
	mov	[si+statOriginY], ax
	mov	ax, right
	mov	[si+statViewRight], ax
	mov	ax, bottom
	mov	[si+statViewBottom], ax
	xor	ax, ax
	; No Text routine reads these two words.
	mov	[si+1Ah], ax
	mov	[si+1Ch], ax
	mov	result, 0
SetViewPortExit:
	mov	ax, result
	ret
txSetViewPort endp
	end
