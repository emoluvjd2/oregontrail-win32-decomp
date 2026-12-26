; Font sizes, and font headers for memory the caller supplies.
;
; Each character is kept in whole bytes, so its width in the image is rounded up to a
; multiple of 8.

	.model large, pascal
	include genus.inc

	extrn gxCloseBuffer:far
	extrn gxCloseFile:far
	extrn gxOpenBuffer:far
	extrn gxOpenFile:far
	extrn gxSetVirtualHeader:far
	extrn gxVirtualSize:far
	.data
	extrn gxDosLib:word
	extrn gxHBuff:word

	.code
	public txFileVirtualSize
	public txGetFileDim
	public txGetLibDim
	public txLibVirtualSize
	public txSetVirtualHeader

; Return the size in pixels of the image needed for a font in a library. All the characters
; are side by side. Returns -1000 if the table of positions would run past the end of the
; segment. That exit leaves the shared buffer attached to the closed file, and an error
; from gxOpenBuffer leaves the file open.
txGetLibDim proc far uses ds es si di, librarySeg:word, libraryOff:word, nameSeg:word, nameOff:word, widthPtr:dword, heightPtr:dword
	local	result:word
	local	handle:word
	local	firstChar:word
	local	lastChar:word
	local	sourcePtr[6]:byte
	local	available:word
	local	unused[128]:byte
	LoadData
	push	librarySeg
	push	libraryOff
	push	nameSeg
	push	nameOff
	push	ds
	mov	si, offset gxHBuff
	push	si
	call	gxOpenFile
	or	ax, ax
	jge	ReadHeader
	mov	result, ax
	jmp	GetLibDimExit
ReadHeader:
	mov	handle, ax
	push	ax
	push	word ptr [si+entryOffset+2]
	push	word ptr [si+entryOffset]
	mov	ax, 0
	push	ax
	push	ss
	lea	ax, sourcePtr
	push	ax
	push	ss
	lea	ax, available
	push	ax
	call	gxOpenBuffer
	or	ax, ax
	je	FindTable
	mov	result, ax
	jmp	short GetLibDimExit
FindTable:
	lds	si, dword ptr sourcePtr
	mov	ax, [si+fileFirstChar]
	mov	firstChar, ax
	mov	ax, [si+fileLastChar]
	mov	lastChar, ax
	mov	ax, [si+fileHeight]
	les	di, heightPtr
	mov	es:[di], ax
	add	si, [si+fileOffsets]
	jae	AddWidths
	mov	result, -1000
	jmp	short CloseEntry
AddWidths:
	mov	cx, lastChar
	sub	cx, firstChar
	inc	cx
	xor	dx, dx
NextWidth:
	mov	ax, [si+2]
	sub	ax, [si]
	mov	bx, ax
	shr	ax, 1
	shr	ax, 1
	shr	ax, 1
	and	bx, 7
	je	RoundWidth
	inc	ax
RoundWidth:
	shl	ax, 1
	shl	ax, 1
	shl	ax, 1
	add	dx, ax
	inc	si
	inc	si
	loop	NextWidth
	les	di, widthPtr
	mov	es:[di], dx
	mov	result, 0
	call	gxCloseBuffer
CloseEntry:
	push	librarySeg
	push	libraryOff
	call	gxCloseFile
GetLibDimExit:
	mov	ax, result
	ret
txGetLibDim endp

; The same for a font in its own file.
txGetFileDim proc far uses ds es si di, nameSeg:word, nameOff:word, widthSeg:word, widthOff:word, heightSeg:word, heightOff:word
	local	result:word
	LoadData
	mov	ax, offset gxDosLib
	push	ds
	push	ax
	push	nameSeg
	push	nameOff
	push	widthSeg
	push	widthOff
	push	heightSeg
	push	heightOff
	call	txGetLibDim
	mov	result, ax
	mov	ax, result
	ret
txGetFileDim endp

; Return the bytes needed for a font's image and its two tables in DX:AX. An error is
; returned in AX alone, and DX is not set.
txLibVirtualSize proc far uses ds es si di, librarySeg:word, libraryOff:word, nameSeg:word, nameOff:word
	local	result:word
	local	sheetWidth:word
	local	charHeight:word
	LoadData
	push	librarySeg
	push	libraryOff
	push	nameSeg
	push	nameOff
	push	ss
	lea	ax, sheetWidth
	push	ax
	push	ss
	lea	ax, charHeight
	push	ax
	call	txGetLibDim
	or	ax, ax
	je	FindImageSize
	jmp	short LibVirtualSizeExit
FindImageSize:
	mov	ax, 6
	push	ax
	push	sheetWidth
	push	charHeight
	call	gxVirtualSize
	test	dx, 8000h
	jne	LibVirtualSizeExit
	; 257 positions and 256 widths, two bytes each.
	mov	bx, 202h
	add	bx, 200h
	add	ax, bx
	adc	dx, 0
LibVirtualSizeExit:
	mov	result, ax
	mov	ax, result
	ret
txLibVirtualSize endp

; The same for a font in its own file.
txFileVirtualSize proc far uses ds es si di, nameSeg:word, nameOff:word
	local	result:word
	LoadData
	mov	ax, offset gxDosLib
	push	ds
	push	ax
	push	nameSeg
	push	nameOff
	call	txLibVirtualSize
	mov	result, ax
	mov	ax, result
	ret
txFileVirtualSize endp

; Set up a font header for an image and two tables that the caller has allocated. The
; character range, height and widths stay zero until txLibVirtual reads the font.
txSetVirtualHeader proc far uses ds es si di, memoryType:word, font:dword, addressHigh:word, addressLow:word, sheetWidth:word, charHeight:word, offsetsSeg:word, offsetsOff:word, widthsSeg:word, widthsOff:word
	local	result:word
	LoadData
	lds	si, font
	mov	word ptr [si+fontSignature], FONT_SIGNATURE
	mov	word ptr [si+fontType], 0
	mov	word ptr [si+fontFirstChar], 0
	mov	word ptr [si+fontLastChar], 0
	mov	word ptr [si+fontHeight], 0
	mov	word ptr [si+fontSheetWidth], 0
	mov	word ptr [si+fontAscent], 0
	mov	word ptr [si+fontDescent], 0
	mov	ax, 9
	mov	[si+fontAlignment], ax
	mov	word ptr [si+fontInk], 1
	mov	word ptr [si+fontPaper], 0
	mov	word ptr [si+fontDirection], 0
	mov	word ptr [si+fontFace], 0
	mov	word ptr [si+fontOperation], 0
	mov	word ptr [si+fontUnderline], 0
	mov	word ptr [si+fontFixedSpacing], 0
	mov	word ptr [si+fontLetterSpacing], 0
	mov	word ptr [si+fontMaxWidth], 0
	mov	ax, offsetsSeg
	mov	[si+fontOffsets+2], ax
	mov	ax, offsetsOff
	mov	[si+fontOffsets], ax
	mov	ax, widthsSeg
	mov	[si+fontWidths+2], ax
	mov	ax, widthsOff
	mov	[si+fontWidths], ax
	add	si, fontImage
	push	memoryType
	push	ds
	push	si
	push	addressHigh
	push	addressLow
	mov	ax, 6
	push	ax
	push	sheetWidth
	push	charHeight
	call	gxSetVirtualHeader
	mov	result, ax
	mov	ax, result
	ret
txSetVirtualHeader endp
	end
