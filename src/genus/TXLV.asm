; Read a font from a library into memory that is ready for it.

	.model large, pascal
	include genus.inc
	extrn gxCloseBuffer:far
	extrn gxCloseFile:far
	extrn gxOpenBuffer:far
	extrn gxOpenFile:far
	extrn txBufferCoTWid:far
	extrn txBufferVirtual:far
	.data
	extrn gxHBuff:word

	.code
	public txLibVirtual

; Read the named font. The caller has already made the font's image and its two tables.
; The file is read twice. The first pass unpacks the characters, which can use up the
; shared buffer, so the second starts again to build the tables.
txLibVirtual proc far uses ds es si di, librarySeg:word, libraryOff:word, nameSeg:word, nameOff:word, fontSeg:word, fontOff:word
	local	result:word
	local	sourceSeg:word
	local	sourceOff:word
	local	available:word
	local	handle:word
	LoadData
	push	librarySeg
	push	libraryOff
	push	nameSeg
	push	nameOff
	push	ds
	mov	si, offset gxHBuff
	push	si
	call	gxOpenFile
	mov	handle, ax
	or	ax, ax
	jge	ReadCharacters
	mov	result, ax
	jmp	LibVirtualExit
ReadCharacters:
	push	handle
	push	word ptr [si+entryOffset+2]
	push	word ptr [si+entryOffset]
	mov	ax, 0
	push	ax
	push	ss
	lea	ax, sourceOff
	push	ax
	push	ss
	lea	ax, available
	push	ax
	call	gxOpenBuffer
	or	ax, ax
	je	UnpackCharacters
	mov	result, ax
	jmp	short CloseEntry
UnpackCharacters:
	push	sourceSeg
	push	sourceOff
	mov	ax, available
	sub	ax, 0Ah
	push	ax
	push	fontSeg
	push	fontOff
	call	txBufferVirtual
	or	ax, ax
	je	ReadAgain
	mov	result, ax
	jmp	short CloseBuffer
ReadAgain:
	call	gxCloseBuffer
	push	handle
	push	word ptr [si+entryOffset+2]
	push	word ptr [si+entryOffset]
	mov	ax, 0
	push	ax
	push	ss
	lea	ax, sourceOff
	push	ax
	push	ss
	lea	ax, available
	push	ax
	call	gxOpenBuffer
	or	ax, ax
	je	BuildTables
	mov	result, ax
	jmp	short CloseEntry
BuildTables:
	push	sourceSeg
	push	sourceOff
	mov	ax, available
	sub	ax, 0Ah
	push	ax
	push	fontSeg
	push	fontOff
	call	txBufferCoTWid
	mov	result, ax
CloseBuffer:
	call	gxCloseBuffer
CloseEntry:
	push	librarySeg
	push	libraryOff
	call	gxCloseFile
LibVirtualExit:
	mov	ax, result
	ret
txLibVirtual endp
	end
