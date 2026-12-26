; Read and change the drawing settings in grStatus.
;
; The setters return 0. Unless noted, they store what they are given without checking it.

	.model large, pascal
	include genus.inc
	extrn grGetDispStruc:far
	extrn grLocalWorldX:far
	extrn grLocalWorldY:far
	extrn gxGetDisplay:far
	extrn gxGetDispStruc:far
	.data
	extrn grPattern:word
	extrn grStatus:word
	extrn gxDisp:word
	extrn gxKDisp:word

; The aspect byte in a grDisps record. See grSV.
LAST_PATTERN	equ	11

	.code
	public grDefaultState
	public grGetActivePage
	public grGetAspect
	public grGetBkColor
	public grGetColor
	public grGetCp
	public grGetFillPattern
	public grGetFillStyle
	public grGetLineStyle
	public grGetOp
	public grGetState
	public grMaxColor
	public grMaxX
	public grMaxY
	public grSetActivePage
	public grSetAspect
	public grSetBkColor
	public grSetColor
	public grSetFillPattern
	public grSetFillStyle
	public grSetLineStyle
	public grSetOp
	public grSetState

; Return the display page that drawing goes to.
grGetActivePage proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsPage]
	mov	result, ax
	mov	ax, result
	ret
grGetActivePage endp

; Choose the display page to draw on. Returns -8 if the display has no such page, or an
; error if no display has been set.
grSetActivePage proc far uses ds es si di, pageNumber:word
	local	result:word
	LoadData
	call	gxGetDisplay
	or	ax, ax
	jge	CheckPage
	mov	result, ax
	jmp	short SetActivePageExit
CheckPage:
	push	ax
	call	gxGetDispStruc
	jae	PageRecord
	mov	result, -999
	jmp	short SetActivePageExit
PageRecord:
	mov	es, dx
	mov	di, ax
	mov	ax, pageNumber
	cmp	al, es:[di+dispPages]
	jb	StorePage
	mov	result, -8
	jmp	short SetActivePageExit
StorePage:
	mov	si, offset grStatus
	mov	[si+grsPage], ax
	mov	bx, es:[di+dispPageSize]
	mul	bx
	mov	[si+grsPageStart], ax
	mov	result, 0
SetActivePageExit:
	mov	ax, result
	ret
grSetActivePage endp

; Return the height of a pixel as a percentage of its width. If drawing goes to an
; offscreen image, this is the number for that kind of image.
grGetAspect proc far uses ds es si di
	local	result:word
	LoadData
	push	gxKDisp
	call	grGetDispStruc
	jae	ReadAspect
	mov	result, ax
	jmp	short GetAspectExit
ReadAspect:
	mov	es, dx
	mov	di, ax
	mov	al, es:[di+devAspect]
	xor	ah, ah
	mov	result, ax
GetAspectExit:
	mov	ax, result
	ret
grGetAspect endp

; Change the percentage returned by grGetAspect. Only the low byte is kept.
grSetAspect proc far uses ds es si di, aspect:word
	local	result:word
	LoadData
	push	gxKDisp
	call	grGetDispStruc
	jae	StoreAspect
	mov	result, ax
	jmp	short SetAspectExit
StoreAspect:
	mov	es, dx
	mov	di, ax
	mov	ax, aspect
	mov	es:[di+devAspect], al
	mov	result, 0
SetAspectExit:
	mov	ax, result
	ret
grSetAspect endp

; Return the fill pattern number, the fill color and the transparent flag.
grGetFillStyle proc far uses ds es si di, patternOut:dword, colorOut:dword, transparentOut:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	les	di, patternOut
	mov	ax, [si+grsFillPattern]
	mov	es:[di], ax
	les	di, colorOut
	mov	ax, [si+grsFillColor]
	mov	es:[di], ax
	les	di, transparentOut
	mov	ax, [si+grsFillTransparent]
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetFillStyle endp

; Set the fill pattern (0 to 11), the fill color and the transparent flag. A flag of 1 leaves
; the gaps in a pattern alone. Anything else is stored as 0, which paints them in the
; background color. Returns -4001 for a bad pattern number.
grSetFillStyle proc far uses ds es si di, pattern:word, fillColor:word, transparent:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, pattern
	cmp	ax, 0
	jl	BadFillPattern
	cmp	ax, LAST_PATTERN
	jg	BadFillPattern
	mov	[si+grsFillPattern], ax
	mov	ax, fillColor
	mov	[si+grsFillColor], ax
	mov	ax, transparent
	mov	bx, 1
	cmp	ax, 1
	je	StoreFillStyle
	mov	bx, 0
StoreFillStyle:
	mov	[si+grsFillTransparent], bx
	mov	result, 0
	jmp	short SetFillStyleExit
BadFillPattern:
	mov	result, -4001
SetFillStyleExit:
	mov	ax, result
	ret
grSetFillStyle endp

; Copy the eight rows of a fill pattern. Returns -4001 for a bad pattern number.
grGetFillPattern proc far uses ds es si di, pattern:word, rowsOut:dword
	local	result:word
	LoadData
	mov	si, offset grPattern
	mov	ax, pattern
	cmp	ax, 0
	jl	BadGetPattern
	cmp	ax, LAST_PATTERN
	jle	CopyPatternOut
BadGetPattern:
	mov	result, -4001
	jmp	short GetFillPatternExit
CopyPatternOut:
	mov	bx, 8
	mul	bx
	add	si, ax
	les	di, rowsOut
	mov	cx, 4
	cld
	rep movsw
	mov	result, 0
GetFillPatternExit:
	mov	ax, result
	ret
grGetFillPattern endp

; Replace the eight rows of a fill pattern. Returns -4001 for a bad pattern number. The
; new pattern stays until the program ends, even after grDefaultState.
grSetFillPattern proc far uses ds es si di, pattern:word, rows:dword
	local	result:word
	LoadData
	mov	ax, @data
	mov	es, ax
	mov	di, offset grPattern
	mov	ax, pattern
	cmp	ax, 0
	jl	BadSetPattern
	cmp	ax, LAST_PATTERN
	jle	CopyPatternIn
BadSetPattern:
	mov	result, -4001
	jmp	short SetFillPatternExit
CopyPatternIn:
	mov	bx, 8
	mul	bx
	add	di, ax
	lds	si, rows
	mov	cx, 4
	cld
	rep movsw
	mov	result, 0
SetFillPatternExit:
	mov	ax, result
	ret
grSetFillPattern endp

; Return the line pattern and the line width.
grGetLineStyle proc far uses ds es si di, patternOut:dword, widthOut:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	les	di, patternOut
	mov	ax, [si+grsLinePattern]
	mov	es:[di], ax
	les	di, widthOut
	mov	ax, [si+grsLineWidth]
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetLineStyle endp

; Set the line pattern, 16 bits long, and the width. Even widths are made one wider.
grSetLineStyle proc far uses ds es si di, pattern:word, lineWidth:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, pattern
	mov	[si+grsLinePattern], ax
	mov	ax, lineWidth
	or	ax, 1
	mov	[si+grsLineWidth], ax
	mov	result, 0
	mov	ax, result
	ret
grSetLineStyle endp

; Return the operation that combines new pixels with old ones.
grGetOp proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsOperation]
	mov	result, ax
	mov	ax, result
	ret
grGetOp endp

; Set the operation: 0 replaces, 1 is AND, 2 is OR and 3 is XOR.
grSetOp proc far uses ds es si di, operation:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, operation
	mov	[si+grsOperation], ax
	mov	result, 0
	mov	ax, result
	ret
grSetOp endp

; Return the background color.
grGetBkColor proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsBackColor]
	mov	result, ax
	mov	ax, result
	ret
grGetBkColor endp

; Set the background color.
grSetBkColor proc far uses ds es si di, color:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, color
	mov	[si+grsBackColor], ax
	mov	result, 0
	mov	ax, result
	ret
grSetBkColor endp

; Return the drawing color.
grGetColor proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsColor]
	mov	result, ax
	mov	ax, result
	ret
grGetColor endp

; Set the drawing color.
grSetColor proc far uses ds es si di, color:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, color
	mov	[si+grsColor], ax
	mov	result, 0
	mov	ax, result
	ret
grSetColor endp

; Copy all the settings to a buffer of 88 bytes.
grGetState proc far uses ds es si di, stateOut:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	les	di, stateOut
	mov	cx, GR_STATE_SIZE
	cld
	rep movsb
	mov	result, 0
	mov	ax, result
	ret
grGetState endp

; Restore settings saved by grGetState.
grSetState proc far uses ds es si di, state:dword
	local	result:word
	LoadData
	lds	si, state
	mov	ax, @data
	mov	es, ax
	mov	di, offset grStatus
	mov	cx, GR_STATE_SIZE
	cld
	rep movsb
	mov	result, 0
	mov	ax, result
	ret
grSetState endp

; Restore the starting settings. The world limits and scales, the active image and the
; fill patterns keep their values.
grDefaultState proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, @data
	mov	es, ax
	mov	di, offset grStatus
	mov	word ptr es:[di+grsTarget], 0
	mov	word ptr es:[di+grsPage], 0
	mov	word ptr es:[di+grsPageStart], 0
	mov	word ptr es:[di+grsColor], 1
	mov	word ptr es:[di+grsBackColor], 0
	mov	word ptr es:[di+grsFirstPixel], 1
	mov	word ptr es:[di+grsX], 0
	mov	word ptr es:[di+grsY], 0
	mov	word ptr es:[di+grsOperation], 0
	mov	word ptr es:[di+grsClipping], 0
	mov	word ptr es:[di+grsClipLeft], 0
	mov	word ptr es:[di+grsClipTop], 0
	mov	word ptr es:[di+grsClipRight], 3FFh
	mov	word ptr es:[di+grsClipBottom], 3FFh
	mov	word ptr es:[di+grsFillPattern], 0
	mov	word ptr es:[di+grsFillColor], 0
	mov	word ptr es:[di+grsFillTransparent], 1
	mov	word ptr es:[di+grsLinePattern], -1
	mov	word ptr es:[di+grsLineWidth], 1
	mov	word ptr es:[di+grsOriginX], 0
	mov	word ptr es:[di+grsOriginY], 0
	mov	word ptr es:[di+grsScreenX], 0
	mov	word ptr es:[di+grsScreenY], 0
	mov	word ptr es:[di+grsViewLeft], 0
	mov	word ptr es:[di+grsViewTop], 0
	mov	word ptr es:[di+grsViewRight], 3FFh
	mov	word ptr es:[di+grsViewBottom], 3FFh
	mov	word ptr es:[di+grsWorld], 0
	mov	word ptr es:[di+grsWorldFlip], 1
	mov	word ptr es:[di+grsWorldFlip+2], 3
	mov	word ptr es:[di+52h], 1
	mov	word ptr es:[di+54h], 1
	mov	word ptr es:[di+56h], 1
	mov	result, 0
	mov	ax, result
	ret
grDefaultState endp

cpX	equ	<[bp+0Ah]>
cpY	equ	<[bp+6]>

; Return the current position, in world coordinates if those are on. The two addresses are
; read straight from the stack. The return does not remove them, although the caller expects
; it to, so eight bytes stay on the stack.
grGetCp proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsX]
	mov	bx, [si+grsY]
	test	word ptr [si+grsWorld], 1
	je	StoreCp
	push	ax
	push	bx
	call	grLocalWorldY
	pop	bx
	push	ax
	push	bx
	call	grLocalWorldX
	pop	bx
StoreCp:
	les	di, dword ptr cpX
	mov	es:[di], ax
	les	di, dword ptr cpY
	mov	es:[di], bx
	mov	result, 0
	mov	ax, result
	ret
grGetCp endp

; Return the highest color number of the current display.
grMaxColor proc far uses ds es si di
	local	result:word
	LoadData
	push	gxDisp
	call	gxGetDispStruc
	jae	CountColors
	mov	result, ax
	jmp	short MaxColorExit
CountColors:
	mov	ds, dx
	mov	si, ax
	mov	al, [si+dispPlanes]
	mul	byte ptr [si+dispBits]
	; The highest color is 2 to the power of the bits per pixel, less one.
	mov	cl, al
	mov	ax, 1
	shl	ax, cl
	dec	ax
	mov	result, ax
MaxColorExit:
	mov	ax, result
	ret
grMaxColor endp

; Return the last column of the current display.
grMaxX proc far uses ds es si di
	local	result:word
	LoadData
	push	gxDisp
	call	gxGetDispStruc
	jae	LastColumn
	mov	result, ax
	jmp	short MaxXExit
LastColumn:
	mov	ds, dx
	mov	si, ax
	mov	ax, [si+dispWidth]
	dec	ax
	mov	result, ax
MaxXExit:
	mov	ax, result
	ret
grMaxX endp

; Return the last row of the current display.
grMaxY proc far uses ds es si di
	local	result:word
	LoadData
	push	gxDisp
	call	gxGetDispStruc
	jae	LastRow
	mov	result, ax
	jmp	short MaxYExit
LastRow:
	mov	ds, dx
	mov	si, ax
	mov	ax, [si+dispHeight]
	dec	ax
	mov	result, ax
MaxYExit:
	mov	ax, result
	ret
grMaxY endp
	end
