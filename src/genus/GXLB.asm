; Read part of a file stored in a library.

	.model large, pascal
	include genus.inc
	extrn gxCloseFile:far
	extrn gxOpenFile:far
	.data
	extrn gxHBuff:word

	.code
	public gxLibBuffer

; Copy "byteCount" bytes, beginning "start" bytes into the file, to "buffer". Returns
; the number of bytes read, -35 if the range runs past the end of the file or -3 after a
; DOS error. DX is filled in from the sign of AX, so a read of 32768 bytes or more comes
; back as a negative number.
gxLibBuffer proc far uses ds es si di, library:dword, fileName:dword, start:dword, byteCount:word, buffer:dword
	local	result:word
	local	handle:word
	LoadData
	push	word ptr library+2
	push	word ptr library
	push	word ptr fileName+2
	push	word ptr fileName
	push	ds
	mov	si, offset gxHBuff
	push	si
	call	gxOpenFile
	or	ax, ax
	jge	CheckRange
	jmp	short StoreResult
CheckRange:
	mov	handle, ax
	mov	dx, word ptr start+2
	mov	ax, word ptr start
	add	ax, byteCount
	adc	dx, 0
	jae	CompareHigh
	mov	ax, -35
	jmp	short CloseEntry
CompareHigh:
	cmp	dx, [si+entrySize+2]
	jb	SeekToStart
	je	CompareLow
	mov	ax, -35
	jmp	short CloseEntry
CompareLow:
	cmp	ax, [si+entrySize]
	jbe	SeekToStart
	mov	ax, -35
	jmp	short CloseEntry
SeekToStart:
	mov	dx, [si+entryOffset+2]
	mov	ax, [si+entryOffset]
	add	ax, word ptr start
	adc	dx, word ptr start+2
	mov	bx, handle
	mov	cx, dx
	mov	dx, ax
	mov	al, 0
	mov	ah, 42h
	int	21h
	jae	ReadBytes
	mov	ax, -3
	jmp	short CloseEntry
ReadBytes:
	mov	bx, handle
	mov	cx, byteCount
	mov	dx, word ptr buffer
	push	ds
	mov	ax, word ptr buffer+2
	mov	ds, ax
	mov	ah, 3Fh
	int	21h
	pop	ds
	jae	CloseEntry
	mov	ax, -3
CloseEntry:
	push	ax
	push	word ptr library+2
	push	word ptr library
	call	gxCloseFile
	pop	ax
StoreResult:
	cwd
	mov	result, ax
	mov	ax, result
	ret
gxLibBuffer endp
	end
