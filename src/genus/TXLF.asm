; Load a font from a library and free it.

	.model large, pascal
	include genus.inc
	extrn gxClearVirtual:far
	extrn gxCreateVirtual:far
	extrn gxDestroyVirtual:far
	extrn gxFarFree:far
	extrn gxFarMalloc:far
	extrn txGetLibDim:far
	extrn txLibVirtual:far
	extrn txVerifyLib:far

	.code
	public txFreeFont
	public txLibFont

; Make a two-color image wide enough for all the characters, allocate the tables of
; positions and widths, and read the font into them. Each table has room for 256
; characters, and the positions need one more entry to mark the end of the last one.
; Returns 0 or an error. If reading fails, everything is freed again. If clearing the
; image fails, it is not freed.
txLibFont proc far uses ds es si di, memoryType:word, library:dword, fileName:dword, font:dword
	local	result:word
	local	sheetWidth[6]:byte
	local	sheetHeight:word
	LoadData
	push	word ptr library+2
	push	word ptr library
	push	word ptr fileName+2
	push	word ptr fileName
	call	txVerifyLib
	or	ax, ax
	je	FindSize
	mov	result, ax
	jmp	LibFontExit
FindSize:
	push	word ptr library+2
	push	word ptr library
	push	word ptr fileName+2
	push	word ptr fileName
	push	ss
	lea	ax, sheetWidth
	push	ax
	push	ss
	lea	ax, sheetHeight
	push	ax
	call	txGetLibDim
	or	ax, ax
	je	MakeImage
	mov	result, ax
	jmp	LibFontExit
	; Mode 6 has one bit for each pixel.
MakeImage:
	lds	si, font
	add	si, fontImage
	push	memoryType
	push	ds
	push	si
	mov	ax, 6
	push	ax
	push	word ptr sheetWidth
	push	sheetHeight
	call	gxCreateVirtual
	or	ax, ax
	je	ClearImage
	mov	result, ax
	jmp	LibFontExit
ClearImage:
	push	ds
	push	si
	xor	ax, ax
	push	ax
	call	gxClearVirtual
	or	ax, ax
	je	AllocateOffsets
	mov	result, ax
	jmp	LibFontExit
AllocateOffsets:
	lds	si, font
	xor	ax, ax
	push	ax
	mov	ax, 202h
	push	ax
	call	gxFarMalloc
	or	dx, dx
	jne	AllocateWidths
	mov	result, -26
	jmp	short FreeImage
AllocateWidths:
	mov	[si+fontOffsets+2], dx
	mov	[si+fontOffsets], ax
	xor	ax, ax
	push	ax
	mov	ax, 200h
	push	ax
	call	gxFarMalloc
	or	dx, dx
	jne	ReadFont
	mov	result, -26
	jmp	short FreeOffsets
ReadFont:
	mov	[si+fontWidths+2], dx
	mov	[si+fontWidths], ax
	mov	ax, word ptr sheetWidth
	mov	[si+fontSheetWidth], ax
	push	word ptr library+2
	push	word ptr library
	push	word ptr fileName+2
	push	word ptr fileName
	push	ds
	push	si
	call	txLibVirtual
	or	ax, ax
	je	FontLoaded
	mov	result, ax
	push	word ptr [si+fontWidths+2]
	push	word ptr [si+fontWidths]
	call	gxFarFree
FreeOffsets:
	push	word ptr [si+fontOffsets+2]
	push	word ptr [si+fontOffsets]
	call	gxFarFree
FreeImage:
	push	ds
	add	si, fontImage
	push	si
	call	gxDestroyVirtual
	jmp	short LibFontExit
FontLoaded:
	mov	result, ax
LibFontExit:
	mov	ax, result
	ret
txLibFont endp

; Free the two tables and the image. Returns the result of freeing the image and ignores
; errors from the tables.
txFreeFont proc far uses ds es si di, font:dword
	local	result:word
	LoadData
	lds	si, font
	push	word ptr [si+fontWidths+2]
	push	word ptr [si+fontWidths]
	call	gxFarFree
	push	word ptr [si+fontOffsets+2]
	push	word ptr [si+fontOffsets]
	call	gxFarFree
	push	ds
	add	si, fontImage
	push	si
	call	gxDestroyVirtual
	mov	result, ax
	mov	ax, result
	ret
txFreeFont endp
	end
