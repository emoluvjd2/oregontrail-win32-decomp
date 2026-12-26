; Draw a PCX picture from a library, or from a file, on the screen.
;
; The picture passes through the shared file buffer in gxSB. pcxBufferDisplay decodes it.

	.model large, pascal
	include genus.inc
	extrn gxCloseBuffer:far
	extrn gxCloseFile:far
	extrn gxOpenBuffer:far
	extrn gxOpenFile:far
	extrn pcxBufferDisplay:far
	.data
	extrn gxHBuff:word

	.code
	public pcxLibDisplay

; Returns zero or a negative error. x is rounded down to a whole byte. If the buffer cannot
; be filled, this returns without closing the file.
pcxLibDisplay proc far uses ds es si di, library:dword, file:dword, x:word, y:word, pageNumber:word
	local	result:word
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
	jge	AttachBuffer
	mov	result, ax
	jmp	short LibDisplayExit
AttachBuffer:
	push	ax
	mov	ax, [si+entryOffset+2]
	push	ax
	mov	ax, [si+entryOffset]
	push	ax
	mov	ax, 0
	push	ax
	push	ss
	lea	ax, bufferPtr
	push	ax
	push	ss
	lea	ax, bufferSize
	push	ax
	call	gxOpenBuffer
	cmp	ax, 0
	je	ReadPicture
	mov	result, ax
	jmp	short LibDisplayExit
ReadPicture:
	mov	ax, word ptr bufferPtr+2
	push	ax
	mov	ax, word ptr bufferPtr
	push	ax
	; Claim a slightly smaller buffer. The reader then refills it before a code can run
	; off the end.
	mov	ax, bufferSize
	sub	ax, 0Ah
	push	ax
	mov	ax, x
	push	ax
	mov	ax, y
	push	ax
	mov	ax, pageNumber
	push	ax
	call	pcxBufferDisplay
	mov	result, ax
	call	gxCloseBuffer
	mov	ax, word ptr library+2
	push	ax
	mov	ax, word ptr library
	push	ax
	call	gxCloseFile
LibDisplayExit:
	mov	ax, result
	ret
pcxLibDisplay endp
	end
