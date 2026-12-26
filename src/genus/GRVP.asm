; The viewport and world coordinates.
;
; Drawing coordinates count from the top left of the viewport. A program can instead use
; its own range of numbers, the world, which is stretched to fill the viewport. The scale
; is the number of pixels per world unit times 10000.
;
; World limits are stored with 8000h subtracted. This flips the sign bit, so an unsigned
; comparison puts negative numbers below positive ones.

	.model large, pascal
	include genus.inc
	extrn grClearArea:far
	extrn gxDivDwToDw:far
	extrn gxIdivDdToDd:far
	extrn gxImulDwToD:far
	extrn gxMulDwToD:far
	.data
	extrn grStatus:word

	.code
	public grClearViewport
	public grGetViewOrigin
	public grGetViewport
	public grGetViewWorld
	public grGetWorld
	public grGetWorldOrientation
	public grLocalWorldX
	public grLocalWorldY
	public grSetViewOrigin
	public grSetViewport
	public grSetViewWorld
	public grSetWorld
	public grSetWorldOrientation
	public grWorldLocalX
	public grWorldLocalY
	public grWorldLocalYD

; Return the viewport in screen coordinates.
grGetViewport proc far uses ds es si di, leftOut:dword, topOut:dword, rightOut:dword, bottomOut:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	les	di, leftOut
	mov	ax, [si+grsViewLeft]
	mov	es:[di], ax
	les	di, topOut
	mov	ax, [si+grsViewTop]
	mov	es:[di], ax
	les	di, rightOut
	mov	ax, [si+grsViewRight]
	mov	es:[di], ax
	les	di, bottomOut
	mov	ax, [si+grsViewBottom]
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetViewport endp

; Set the viewport in screen coordinates and move the origin back to its top left corner.
; The numbers are not checked, and the world scale is not recalculated.
grSetViewport proc far uses ds es si di, left:word, top:word, right:word, bottom:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, left
	mov	[si+grsViewLeft], ax
	mov	[si+grsScreenX], ax
	mov	ax, top
	mov	[si+grsViewTop], ax
	mov	[si+grsScreenY], ax
	mov	ax, right
	mov	[si+grsViewRight], ax
	mov	ax, bottom
	mov	[si+grsViewBottom], ax
	xor	ax, ax
	mov	[si+grsOriginX], ax
	mov	[si+grsOriginY], ax
	mov	result, 0
	mov	ax, result
	ret
grSetViewport endp

; Clear the viewport to the background color. World coordinates are turned off meanwhile.
grClearViewport proc far uses ds es si di
	local	result:word
	local	savedWorld:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsWorld]
	mov	savedWorld, ax
	mov	word ptr [si+grsWorld], 0
	xor	ax, ax
	push	ax
	push	ax
	mov	ax, [si+grsViewRight]
	sub	ax, [si+grsViewLeft]
	push	ax
	mov	ax, [si+grsViewBottom]
	sub	ax, [si+grsViewTop]
	push	ax
	call	grClearArea
	mov	result, ax
	mov	ax, savedWorld
	mov	[si+grsWorld], ax
	mov	ax, result
	ret
grClearViewport endp

; Turn world coordinates on (1) or off (any other value).
grSetWorld proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	ax, enabled
	cmp	ax, 1
	je	StoreWorld
	mov	ax, 0
StoreWorld:
	mov	si, offset grStatus
	mov	[si+grsWorld], ax
	mov	result, 0
	mov	ax, result
	ret
grSetWorld endp

; Return 1 if world coordinates are on, otherwise 0.
grGetWorld proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsWorld]
	mov	result, ax
	mov	ax, result
	ret
grGetWorld endp

; Return the limits of the world.
grGetViewWorld proc far uses ds es si di, leftOut:dword, topOut:dword, rightOut:dword, bottomOut:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	les	di, leftOut
	mov	ax, [si+grsWorldLeft]
	add	ax, 8000h
	mov	es:[di], ax
	les	di, topOut
	mov	ax, [si+grsWorldTop]
	add	ax, 8000h
	mov	es:[di], ax
	les	di, rightOut
	mov	ax, [si+grsWorldRight]
	add	ax, 8000h
	mov	es:[di], ax
	les	di, bottomOut
	mov	ax, [si+grsWorldBottom]
	add	ax, 8000h
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetViewWorld endp

; Set the range of world coordinates that fills the viewport and work out both scales.
; Set the viewport first. Returns -27 if right is not above left or bottom not above top.
grSetViewWorld proc far uses ds es si di, left:word, top:word, right:word, bottom:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, right
	cmp	ax, left
	jle	BadWorld
	mov	ax, bottom
	cmp	ax, top
	jg	StoreLimits
BadWorld:
	mov	result, -27
	jmp	short SetViewWorldExit
StoreLimits:
	mov	ax, left
	sub	ax, 8000h
	mov	[si+grsWorldLeft], ax
	mov	ax, top
	sub	ax, 8000h
	mov	[si+grsWorldTop], ax
	mov	ax, right
	sub	ax, 8000h
	mov	[si+grsWorldRight], ax
	mov	ax, bottom
	sub	ax, 8000h
	mov	[si+grsWorldBottom], ax
	mov	ax, [si+grsViewRight]
	sub	ax, [si+grsViewLeft]
	mov	bx, GR_WORLD_SCALE
	imul	bx
	mov	bx, right
	sub	bx, left
	call	gxDivDwToDw
	mov	[si+grsScaleX], ax
	mov	[si+grsScaleX+2], dx
	mov	ax, [si+grsViewBottom]
	sub	ax, [si+grsViewTop]
	mov	bx, GR_WORLD_SCALE
	imul	bx
	mov	bx, bottom
	sub	bx, top
	call	gxDivDwToDw
	mov	[si+grsScaleY], ax
	mov	[si+grsScaleY+2], dx
	mov	result, 0
SetViewWorldExit:
	mov	ax, result
	ret
grSetViewWorld endp

; Turn a world X into a viewport X. grWorldLocalY subtracts the view origin, but this
; routine does not.
grWorldLocalX proc far uses ds es si di, worldX:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	dx, [si+grsScaleX+2]
	mov	ax, [si+grsScaleX]
	mov	bx, worldX
	sub	bx, 8000h
	mov	cx, [si+grsWorldLeft]
	; SI records whether the point lies left of the world. The scaling itself is unsigned.
	xor	si, si
	cmp	cx, bx
	jbe	ScaleX
	xchg	bx, cx
	dec	si
ScaleX:
	sub	bx, cx
	call	gxMulDwToD
	mov	bx, GR_WORLD_SCALE
	call	gxDivDwToDw
	or	si, si
	je	WorldLocalXDone
	neg	ax
WorldLocalXDone:
	mov	result, ax
	mov	ax, result
	ret
grWorldLocalX endp

; Turn a world Y into a viewport Y, relative to the view origin.
grWorldLocalY proc far uses ds es si di, worldY:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	dx, [si+grsScaleY+2]
	mov	ax, [si+grsScaleY]
	mov	bx, worldY
	sub	bx, 8000h
	mov	cx, [si+grsWorldTop]
	; DI records whether the point lies above the first world row.
	xor	di, di
	cmp	cx, bx
	jbe	ScaleY
	xchg	bx, cx
	dec	di
ScaleY:
	sub	bx, cx
	call	gxMulDwToD
	mov	bx, GR_WORLD_SCALE
	call	gxDivDwToDw
	or	di, di
	je	FlipLocalY
	neg	ax
FlipLocalY:
	cmp	byte ptr [si+grsWorldFlip], 0
	je	SubtractOrigin
	mov	cx, [si+grsViewBottom]
	sub	cx, [si+grsViewTop]
	sub	cx, ax
	mov	ax, cx
SubtractOrigin:
	sub	ax, [si+grsOriginY]
	mov	result, ax
	mov	ax, result
	ret
grWorldLocalY endp

; Turn a vertical distance in world units into pixels.
grWorldLocalYD proc far uses ds es si di, distance:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	dx, [si+grsScaleY+2]
	mov	ax, [si+grsScaleY]
	mov	bx, distance
	call	gxMulDwToD
	mov	bx, GR_WORLD_SCALE
	call	gxDivDwToDw
	mov	result, ax
	mov	ax, result
	ret
grWorldLocalYD endp

; Turn a viewport X into a world X. The view origin is not taken into account.
grLocalWorldX proc far uses ds es si di, localX:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, localX
	cwd
	mov	bx, GR_WORLD_SCALE
	call	gxImulDwToD
	mov	cx, [si+grsScaleX+2]
	mov	bx, [si+grsScaleX]
	call	gxIdivDdToDd
	add	ax, [si+grsWorldLeft]
	add	ax, 8000h
	mov	result, ax
	mov	ax, result
	ret
grLocalWorldX endp

; Turn a viewport Y into a world Y. When the world grows upward, the view origin is added
; after the flip instead of before it. The result then matches grWorldLocalY only if the
; origin is zero.
grLocalWorldY proc far uses ds es si di, localY:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, localY
	cmp	byte ptr [si+grsWorldFlip], 0
	je	AddOrigin
	mov	bx, [si+grsViewBottom]
	sub	bx, [si+grsViewTop]
	sub	bx, ax
	mov	ax, bx
AddOrigin:
	add	ax, [si+grsOriginY]
	cwd
	mov	bx, GR_WORLD_SCALE
	call	gxImulDwToD
	mov	cx, [si+grsScaleY+2]
	mov	bx, [si+grsScaleY]
	call	gxIdivDdToDd
	add	ax, [si+grsWorldTop]
	add	ax, 8000h
	mov	result, ax
	mov	ax, result
	ret
grLocalWorldY endp

; Set the point in the viewport that drawing coordinates count from.
grSetViewOrigin proc far uses ds es si di, x:word, y:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, x
	mov	bx, y
	mov	[si+grsOriginX], ax
	mov	[si+grsOriginY], bx
	add	ax, [si+grsViewLeft]
	add	bx, [si+grsViewTop]
	mov	[si+grsScreenX], ax
	mov	[si+grsScreenY], bx
	mov	result, 0
	mov	ax, result
	ret
grSetViewOrigin endp

; Return the origin within the viewport.
grGetViewOrigin proc far uses ds es si di, xOut:dword, yOut:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsOriginX]
	les	di, xOut
	mov	es:[di], ax
	mov	ax, [si+grsOriginY]
	les	di, yOut
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetViewOrigin endp

; Choose the direction of world Y. Zero makes it grow downward like the screen, and any
; other value makes it grow upward.
grSetWorldOrientation proc far uses ds es si di, upward:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, upward
	cmp	ax, 0
	je	StoreOrientation
	mov	ax, 1
StoreOrientation:
	mov	[si+grsWorldFlip], ax
	mov	result, 0
	mov	ax, result
	ret
grSetWorldOrientation endp

; Return 1 if world Y grows upward and 0 if it grows downward.
grGetWorldOrientation proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsWorldFlip]
	mov	result, ax
	mov	ax, result
	ret
grGetWorldOrientation endp
	end
