; Version number and shared data for GX Text.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn txPutPixelV16:far
	extrn txPutPixelV2:far
	extrn txPutPixelV256:far
	extrn txPutPixelV4:far
	.data
	public txPInit
	public txGPInit
	public txGridX
	public txGridY
	public txGridOn
	public txCGAPix
	public txIntFont
	public txStatus
	public txVirts

	db	' GX Text  2.03'

; Set once the string and grid routines are ready.
txPInit		db	0
txGPInit	db	0

; Character cells for text placed on a grid.
txGridX		dw	1
txGridY		dw	1
txGridOn	dw	0

; A CGA byte with all four pixels in color 0, 1, 2 or 3.
txCGAPix	db	0, 55h, 0AAh, 0FFh

; The built-in font. txRomFont supplies the rest.
txIntFont	dw	FONT_SIGNATURE, 2, 1, 1
		db	164 dup (0)

; Clipping and drawing state. The last two words are the right and bottom limits.
txStatus	dw	17 dup (0), 1023, 1023

; Drawing routine for each kind of offscreen image: 2, 4, 16 and 256 colors.
PixelRoutine macro kind, routine
	db	kind, 100
	dw	0
	dd	routine
	endm
txVirts label byte
	PixelRoutine 0, txPutPixelV2
	PixelRoutine 1, txPutPixelV4
	PixelRoutine 2, txPutPixelV16
	PixelRoutine 3, txPutPixelV256


	.code
	public txGetVersion

; Report version 2.03.
txGetVersion proc far uses ds es si di, major:dword, minor:dword
	local	result:word
	LoadData
	les	di, major
	mov	word ptr es:[di], 2
	les	di, minor
	mov	word ptr es:[di], 3
	mov	result, 0
	mov	ax, result
	ret
txGetVersion endp
	end
