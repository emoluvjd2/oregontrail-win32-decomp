; Read, write and convert the palettes of PCX pictures.

	.model large, pascal
	include genus.inc
	extrn gxCloseFile:far
	extrn gxGetBuffer:far
	extrn gxGetDispStruc:far
	extrn gxOpenFile:far
	.data
	extrn gxBuffer:word
	extrn gxDosLib:word
	extrn gxHBuff:word

; Values of dispPaletteType, except zero, which means there is no palette.
PALETTE_CGA4	equ	1
PALETTE_CGA2	equ	2
PALETTE_EGA	equ	3
PALETTE_VGA16	equ	4
PALETTE_VGA256	equ	5

; The 768 colors at the end of a 256-color file follow one of these marks. RAW colors are
; already in the 0 to 63 range of the VGA. SCALED ones run from 0 to 255.
MARK_RAW	equ	0Ah
MARK_SCALED	equ	0Ch

	.code
	public pcxDecodePalette
	public pcxEncodePalette
	public pcxGetBufferPalette
	public pcxGetFilePalette
	public pcxGetLibPalette
	public pcxSetBufferPalette
	public pcxSetFilePalette

; Convert colors from the PCX format, one byte each for red, green and blue, to the values that
; a display uses. The two addresses can be the same.
pcxDecodePalette proc far uses ds es si di, displayNumber:word, pcxColors:dword, palette:dword
	local	result:word
	local	egaBits:dword
	LoadData
	mov	ax, displayNumber
	push	ax
	call	gxGetDispStruc
	jae	DecodeFindType
	mov	result, -999
	jmp	DecodePaletteExit
DecodeFindType:
	mov	es, dx
	mov	di, ax
	mov	bx, es:[di+dispPaletteType]
	lds	si, pcxColors
	les	di, palette
	cmp	bx, 0
	jne	DecodeCga4
	mov	result, 0
	jmp	DecodePaletteExit
	; CGA with 4 colors stores the background color in the top half of the first byte and the
	; number of the color set in the top three bits of the fourth.
DecodeCga4:
	cmp	bx, PALETTE_CGA4
	jne	DecodeCga2
	mov	al, [si]
	mov	cl, 4
	shr	al, cl
	mov	es:[di], al
	inc	di
	mov	al, [si+3]
	mov	cl, 5
	shr	al, cl
	mov	es:[di], al
	mov	result, 0
	jmp	DecodePaletteExit
DecodeCga2:
	cmp	bx, PALETTE_CGA2
	jne	DecodeEga
	mov	al, [si]
	mov	cl, 4
	shr	al, cl
	mov	es:[di], al
	mov	result, 0
	jmp	DecodePaletteExit
	; The EGA has two bits for each part of a color: bit 2 is bright red and bit 5 dim red,
	; with green and blue one and two places lower. egaBits turns a level from 0 to 3 into
	; the red bits. A 17th byte of zero is the border color.
DecodeEga:
	cmp	bx, PALETTE_EGA
	jne	DecodeVga16
	mov	byte ptr egaBits, 0
	mov	byte ptr egaBits+1, 20h
	mov	byte ptr egaBits+2, 4
	mov	byte ptr egaBits+3, 24h
	mov	dx, 10h
DecodeEgaColor:
	push	di
	xor	ax, ax
	xor	bx, bx
	mov	cl, 6
	mov	bl, [si]
	and	bl, 0C0h
	shr	bl, cl
	mov	di, bx
	mov	bl, byte ptr egaBits[di]
	or	al, bl
	inc	si
	mov	bl, [si]
	and	bl, 0C0h
	shr	bl, cl
	mov	di, bx
	mov	bl, byte ptr egaBits[di]
	shr	bl, 1
	or	al, bl
	inc	si
	mov	bl, [si]
	and	bl, 0C0h
	shr	bl, cl
	mov	di, bx
	mov	bl, byte ptr egaBits[di]
	shr	bl, 1
	shr	bl, 1
	or	al, bl
	inc	si
	pop	di
	stosb
	dec	dx
	jne	DecodeEgaColor
	mov	byte ptr es:[di], 0
	mov	result, 0
	jmp	short DecodePaletteExit
	; The VGA takes levels from 0 to 63.
DecodeVga16:
	cmp	bx, PALETTE_VGA16
	jne	DecodeVga256
	mov	cx, 30h
DecodeVgaByte:
	mov	al, [si]
	shr	al, 1
	shr	al, 1
	mov	es:[di], al
	inc	si
	inc	di
	dec	cx
	jne	DecodeVgaByte
	mov	result, 0
	jmp	short DecodePaletteExit
DecodeVga256:
	cmp	bx, PALETTE_VGA256
	jne	DecodeUnknown
	mov	cx, 300h
	jmp	short DecodeVgaByte
	jmp	short DecodePaletteExit
DecodeUnknown:
	mov	result, -9
DecodePaletteExit:
	mov	ax, result
	ret
pcxDecodePalette endp

; Convert the colors of a display to the PCX format. The reverse of pcxDecodePalette.
pcxEncodePalette proc far uses ds es si di, displayNumber:word, pcxColors:dword, palette:dword
	local	result:word
	LoadData
	mov	ax, displayNumber
	push	ax
	call	gxGetDispStruc
	jae	EncodeFindType
	mov	result, -999
	jmp	EncodePaletteExit
EncodeFindType:
	mov	es, dx
	mov	di, ax
	mov	bx, es:[di+dispPaletteType]
	les	di, pcxColors
	lds	si, palette
	cmp	bx, 0
	je	EncodeNone
	cmp	bx, PALETTE_CGA4
	je	EncodeCga4
	cmp	bx, PALETTE_CGA2
	je	EncodeCga2
	cmp	bx, PALETTE_EGA
	je	EncodeEga
	cmp	bx, PALETTE_VGA16
	jne	EncodeCheck256
	jmp	EncodeVga16
EncodeCheck256:
	cmp	bx, PALETTE_VGA256
	jne	EncodeUnknown
	jmp	EncodeVga256
EncodeUnknown:
	mov	result, -9
	jmp	EncodePaletteExit
EncodeNone:
	mov	result, 0
	jmp	EncodePaletteExit
EncodeCga4:
	mov	al, [si]
	mov	cl, 4
	shl	al, cl
	mov	es:[di], al
	mov	byte ptr es:[di+1], 0
	mov	byte ptr es:[di+2], 0
	mov	al, [si+1]
	mov	cl, 5
	shl	al, cl
	mov	es:[di+3], al
	mov	byte ptr es:[di+4], 0
	mov	byte ptr es:[di+5], 0
	mov	result, 0
	jmp	short EncodePaletteExit
EncodeCga2:
	mov	al, [si]
	mov	cl, 4
	shl	al, cl
	mov	es:[di], al
	mov	byte ptr es:[di+1], 0
	mov	byte ptr es:[di+2], 0
	mov	result, 0
	jmp	short EncodePaletteExit
	; Each shift moves the dim and bright bits of the next part to bits 6 and 3. The levels
	; become 0, 55h, 0AAh and 0FFh.
EncodeEga:
	mov	cx, 10h
EncodeEgaColor:
	mov	ah, [si]
	push	cx
	mov	cx, 3
EncodeEgaPart:
	shl	ah, 1
	mov	al, ah
	and	al, 48h
	cmp	al, 0
	jne	EncodeEgaDim
	mov	byte ptr es:[di], 0
	jmp	short EncodeEgaNext
EncodeEgaDim:
	cmp	al, 40h
	jne	EncodeEgaBright
	mov	byte ptr es:[di], 55h
	jmp	short EncodeEgaNext
EncodeEgaBright:
	cmp	al, 8
	jne	EncodeEgaFull
	mov	byte ptr es:[di], 0AAh
	jmp	short EncodeEgaNext
EncodeEgaFull:
	mov	byte ptr es:[di], 0FFh
EncodeEgaNext:
	inc	di
	loop	EncodeEgaPart
	pop	cx
	inc	si
	loop	EncodeEgaColor
	mov	result, 0
	jmp	short EncodePaletteExit
EncodeVga16:
	mov	cx, 30h
EncodeVgaByte:
	mov	al, [si]
	shl	al, 1
	shl	al, 1
	mov	es:[di], al
	inc	si
	inc	di
	dec	cx
	jne	EncodeVgaByte
	mov	result, 0
	jmp	short EncodePaletteExit
EncodeVga256:
	mov	cx, 300h
	jmp	short EncodeVgaByte
EncodePaletteExit:
	mov	ax, result
	ret
pcxEncodePalette endp

; Get the palette of a picture in memory, ready for the display. Displays with 256 colors take
; it from the end of the file, so bufferSize must be the exact file size. Others use the header.
; Returns -10 if a 256-color picture is not version 5 and -9 if the mark is missing.
pcxGetBufferPalette proc far uses ds es si di, displayNumber:word, buffer:dword, bufferSize:word, palette:dword
	local	result:word
	LoadData
	mov	ax, displayNumber
	push	ax
	call	gxGetDispStruc
	jae	GetBufferFindType
	mov	result, -999
	jmp	short GetBufferPaletteExit
GetBufferFindType:
	mov	es, dx
	mov	di, ax
	mov	bx, es:[di+dispPaletteType]
	lds	si, buffer
	les	di, palette
	cmp	bx, PALETTE_VGA256
	je	GetBufferCheckVersion
	add	si, pcxPalette
	jmp	short GetBufferDecode
GetBufferCheckVersion:
	cmp	byte ptr [si+pcxVersion], 5
	je	GetBufferFindMark
	mov	result, -10
	jmp	short GetBufferPaletteExit
GetBufferFindMark:
	mov	bx, bufferSize
	sub	bx, 300h
	add	si, bx
	mov	al, [si-1]
	cmp	al, MARK_RAW
	je	GetBufferCopy
	cmp	al, MARK_SCALED
	je	GetBufferDecode
	mov	result, -9
	jmp	short GetBufferPaletteExit
GetBufferCopy:
	cld
	mov	cx, 300h
	rep movsb
	mov	result, 0
	jmp	short GetBufferPaletteExit
GetBufferDecode:
	mov	ax, displayNumber
	push	ax
	push	ds
	push	si
	push	es
	push	di
	call	pcxDecodePalette
	mov	result, ax
GetBufferPaletteExit:
	mov	ax, result
	ret
pcxGetBufferPalette endp

; Replace the palette of a picture in memory. This goes wrong for 256 colors: all 768 bytes are
; written at the header palette, over the rest of the header and the start of the picture. The
; palette at the end of the file only has its mark changed. We keep the bug.
pcxSetBufferPalette proc far uses ds es si di, displayNumber:word, buffer:dword, bufferSize:word, palette:dword
	local	result:word
	LoadData
	mov	ax, displayNumber
	push	ax
	call	gxGetDispStruc
	jae	SetBufferFindType
	mov	result, -999
	jmp	short SetBufferPaletteExit
SetBufferFindType:
	mov	es, dx
	mov	di, ax
	mov	bx, es:[di+dispPaletteType]
	cmp	bx, PALETTE_VGA256
	jne	SetBufferEncode
	les	di, buffer
	cmp	byte ptr es:[di+pcxVersion], 5
	je	SetBufferFindMark
	mov	result, -10
	jmp	short SetBufferPaletteExit
SetBufferFindMark:
	mov	bx, bufferSize
	sub	bx, 300h
	mov	al, es:[bx+di-1]
	cmp	al, MARK_RAW
	je	SetBufferMark
	cmp	al, MARK_SCALED
	je	SetBufferEncode
	mov	result, -9
	jmp	short SetBufferPaletteExit
SetBufferMark:
	mov	byte ptr es:[bx+di-1], MARK_SCALED
SetBufferEncode:
	mov	ax, displayNumber
	push	ax
	mov	ax, word ptr buffer+2
	push	ax
	mov	ax, word ptr buffer
	add	ax, pcxPalette
	push	ax
	mov	ax, word ptr palette+2
	push	ax
	mov	ax, word ptr palette
	push	ax
	call	pcxEncodePalette
	mov	result, ax
SetBufferPaletteExit:
	mov	ax, result
	ret
pcxSetBufferPalette endp

; Get the palette of a picture in a library or file, ready for the display. The picture must be
; version 5 even when the palette comes from the header.
pcxGetLibPalette proc far uses ds es si di, displayNumber:word, library:dword, file:dword, palette:dword
	local	result:word
	local	handle:word
	local	marker:word
	local	sizeHigh:word
	local	sizeLow:word
	local	bufferPtr:dword
	local	bufferSize:word
	LoadData
	mov	ax, word ptr library+2
	push	ax
	mov	ax, word ptr library
	push	ax
	mov	ax, word ptr file+2
	push	ax
	mov	ax, word ptr file
	push	ax
	push	ds
	mov	si, offset gxHBuff
	push	si
	call	gxOpenFile
	or	ax, ax
	jge	GetLibBuffer
	mov	result, ax
	jmp	GetLibPaletteExit
GetLibBuffer:
	mov	handle, ax
	push	ss
	lea	ax, bufferPtr
	push	ax
	push	ss
	lea	ax, bufferSize
	push	ax
	call	gxGetBuffer
	cmp	ax, 0
	je	GetLibReadHeader
	mov	result, ax
	jmp	GetLibClose
GetLibReadHeader:
	mov	ax, [si+entrySize+2]
	mov	sizeHigh, ax
	mov	ax, [si+entrySize]
	mov	sizeLow, ax
	lds	si, bufferPtr
	mov	bx, handle
	mov	cx, PCX_HEADER_SIZE
	mov	dx, si
	mov	ah, 3Fh
	int	21h
	jae	GetLibCheckVersion
	mov	result, -3
	jmp	GetLibClose
GetLibCheckVersion:
	cmp	byte ptr [si+pcxVersion], 5
	je	GetLibFindDisplay
	mov	result, -10
	jmp	GetLibClose
GetLibFindDisplay:
	mov	ax, displayNumber
	push	ax
	call	gxGetDispStruc
	jae	GetLibFindType
	mov	result, -999
	jmp	GetLibClose
GetLibFindType:
	mov	es, dx
	mov	di, ax
	mov	bx, es:[di+dispPaletteType]
	lds	si, bufferPtr
	les	di, palette
	cmp	bx, PALETTE_VGA256
	je	GetLibSeekMark
	jmp	short GetLibUseHeader
	; The mark and the colors are the last 301h bytes. The seek starts from the current
	; position, which is just after the header.
GetLibSeekMark:
	mov	dx, sizeHigh
	mov	ax, sizeLow
	sub	ax, PCX_HEADER_SIZE
	sbb	dx, 0
	sub	ax, 301h
	sbb	dx, 0
	mov	bx, handle
	mov	cx, dx
	mov	dx, ax
	mov	al, 1
	mov	ah, 42h
	int	21h
	mov	bx, handle
	mov	cx, 1
	mov	dx, si
	mov	ah, 3Fh
	int	21h
	mov	bl, [si]
	mov	marker, bx
	cmp	bl, MARK_RAW
	je	GetLibReadColors
	cmp	bl, MARK_SCALED
	je	GetLibReadColors
	mov	result, -9
	jmp	short GetLibClose
GetLibReadColors:
	mov	bx, handle
	mov	cx, 300h
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 3Fh
	int	21h
	pop	ds
	cmp	ax, 300h
	je	GetLibCheckMark
	mov	result, -3
	jmp	short GetLibClose
GetLibCheckMark:
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, di
	mov	bx, marker
	cmp	bl, MARK_SCALED
	je	GetLibDecode
	mov	result, 0
	jmp	short GetLibClose
GetLibUseHeader:
	add	si, pcxPalette
GetLibDecode:
	mov	ax, displayNumber
	push	ax
	push	ds
	push	si
	push	es
	push	di
	call	pcxDecodePalette
	mov	result, ax
GetLibClose:
	mov	ax, word ptr library+2
	push	ax
	mov	ax, word ptr library
	push	ax
	call	gxCloseFile
GetLibPaletteExit:
	mov	ax, result
	ret
pcxGetLibPalette endp

; The same for a loose file. gxDosLib stands for a library that is not one.
pcxGetFilePalette proc far uses ds es si di, displayNumber:word, file:dword, palette:dword
	local	result:word
	LoadData
	mov	ax, displayNumber
	push	ax
	push	ds
	mov	ax, offset gxDosLib
	push	ax
	mov	ax, word ptr file+2
	push	ax
	mov	ax, word ptr file
	push	ax
	mov	ax, word ptr palette+2
	push	ax
	mov	ax, word ptr palette
	push	ax
	call	pcxGetLibPalette
	mov	result, ax
	mov	ax, result
	ret
pcxGetFilePalette endp

; Replace the palette of a PCX file. A 256-color palette is added at the end if the file is not
; version 5 yet, and the version is changed. Errors from the writes are not reported.
pcxSetFilePalette proc far uses ds es si di, displayNumber:word, fileSeg:word, fileOff:word, palette:dword
	local	result:word
	local	handle:word
	local	paletteBytes:word
	local	nameCopy[128]:byte
	LoadData
	push	ds
	cld
	push	dx
	mov	dx, fileSeg
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, fileOff
	mov	di, bp
	sub	di, 86h
	mov	fileSeg, es
	mov	fileOff, di
CopyNameByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyNameByte
	pop	ds
	push	ds
	; DOS 3 and later can share the file with other programs.
	mov	ah, 30h
	int	21h
	xor	ah, ah
	cmp	al, 2
	jbe	OpenForWriting
	mov	ah, 40h
OpenForWriting:
	mov	dx, fileOff
	push	dx
	mov	dx, fileSeg
	mov	ds, dx
	pop	dx
	mov	al, 2
	or	al, ah
	mov	ah, 3Dh
	int	21h
	pop	ds
	jae	SetFileFindDisplay
	mov	result, -1
	jmp	SetFilePaletteExit
SetFileFindDisplay:
	mov	handle, ax
	push	displayNumber
	call	gxGetDispStruc
	jae	SetFileFindType
	mov	result, -999
	jmp	SetFileClose
SetFileFindType:
	mov	es, dx
	mov	di, ax
	mov	bx, es:[di+dispPaletteType]
	cmp	bx, PALETTE_VGA256
	je	SetFile256
	mov	bx, handle
	mov	cx, 0
	mov	dx, pcxPalette
	mov	al, 0
	mov	ah, 42h
	int	21h
	mov	paletteBytes, 30h
	jmp	SetFileWriteColors
	; Read the start of the header to check the version.
SetFile256:
	mov	paletteBytes, 300h
	mov	ax, @data
	mov	es, ax
	mov	di, offset gxBuffer
	lds	si, palette
	mov	bx, handle
	mov	cx, 0Ah
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 3Fh
	int	21h
	pop	ds
	cmp	byte ptr es:[di+pcxVersion], 5
	je	SetFileFindMark
	mov	byte ptr es:[di+pcxVersion], 5
	mov	bx, handle
	mov	cx, 0
	mov	dx, 0
	mov	al, 0
	mov	ah, 42h
	int	21h
	mov	bx, handle
	mov	cx, 0Ah
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 40h
	int	21h
	pop	ds
	mov	bx, handle
	sub	cx, cx
	sub	dx, dx
	mov	al, 2
	mov	ah, 42h
	int	21h
	push	dx
	push	ax
	mov	al, 0
	mov	ah, 42h
	int	21h
	pop	ax
	pop	dx
	mov	bx, handle
	mov	cx, dx
	mov	dx, ax
	mov	al, 0
	mov	ah, 42h
	int	21h
	mov	byte ptr es:[di], MARK_SCALED
	mov	bx, handle
	mov	cx, 1
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 40h
	int	21h
	pop	ds
	jmp	short SetFileWriteColors
	; Go to 301h bytes before the end and read the mark.
SetFileFindMark:
	mov	bx, handle
	sub	cx, cx
	sub	dx, dx
	mov	al, 2
	mov	ah, 42h
	int	21h
	push	dx
	push	ax
	mov	al, 0
	mov	ah, 42h
	int	21h
	pop	ax
	pop	dx
	mov	bx, handle
	mov	cx, dx
	mov	dx, ax
	mov	al, 0
	mov	ah, 42h
	int	21h
	mov	bx, handle
	mov	cx, -1
	mov	dx, 0FCFFh
	mov	al, 1
	mov	ah, 42h
	int	21h
	mov	bx, handle
	mov	cx, 1
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 3Fh
	int	21h
	pop	ds
	mov	bl, es:[di]
	cmp	bl, MARK_RAW
	je	SetFileRewriteMark
	cmp	bl, MARK_SCALED
	je	SetFileWriteColors
	mov	result, -9
	jmp	short SetFileClose
	; The new colors will be scaled, so step back one byte and correct the mark.
SetFileRewriteMark:
	mov	byte ptr es:[di], MARK_SCALED
	mov	bx, handle
	mov	cx, -1
	mov	dx, -1
	mov	al, 1
	mov	ah, 42h
	int	21h
	mov	bx, handle
	mov	cx, 1
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 40h
	int	21h
	pop	ds
SetFileWriteColors:
	mov	ax, displayNumber
	push	ax
	mov	ax, @data
	mov	es, ax
	push	es
	mov	di, offset gxBuffer
	push	di
	mov	ax, word ptr palette+2
	push	ax
	mov	ax, word ptr palette
	push	ax
	call	pcxEncodePalette
	mov	result, ax
	or	ax, ax
	jne	SetFileClose
	mov	bx, handle
	mov	cx, paletteBytes
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 40h
	int	21h
	pop	ds
SetFileClose:
	mov	bx, handle
	mov	ah, 3Eh
	int	21h
SetFilePaletteExit:
	mov	ax, result
	ret
pcxSetFilePalette endp
	end
