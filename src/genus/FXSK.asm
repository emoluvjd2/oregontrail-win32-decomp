; Set and read the transparent color.

	.model large, pascal
	include genus.inc
	.data
	extrn fxKColor:word

	.code
	public fxGetKeyColor
	public fxSetKeyColor

; Choose the transparent color. Images made later with fxCreateImage use it. Returns 0.
fxSetKeyColor proc far uses ds es si di, color:word
	local	result:word
	LoadData
	mov	ax, color
	mov	fxKColor, ax
	mov	result, 0
	mov	ax, result
	ret
fxSetKeyColor endp

; Return the transparent color.
fxGetKeyColor proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, fxKColor
	mov	result, ax
	mov	ax, result
	ret
fxGetKeyColor endp
	end
