; The shared file buffer.
;
; Genus reads and writes files through one buffer. It starts as the 4 KB
; block in gxSD, and gxSetBuffer can replace it with the caller's memory.
; A handle of -1 means no file is attached.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	.data
	extrn gxBuffer:word
	extrn gxBufLock:word
	extrn gxBufMax:word
	extrn gxBufPtr:dword
	extrn gxFile_H:word
	extrn gxFile_L:word
	extrn gxHandle:word

	.code
	public gxCloseBuffer
	public gxFillBuffer
	public gxGetBuffer
	public gxOpenBuffer
	public gxSetBuffer
	public gxWriteBuffer

; Use the caller's buffer, or go back to the built-in one when size is zero.
; A custom buffer needs at least 2 KB.
gxSetBuffer proc far uses ds es si di, bufferSeg:word, bufferOff:word, bufferSize:word
	local	result:word
	LoadData
	mov	ax, bufferSize
	or	ax, ax
	je	UseBuiltIn
	cmp	ax, 800h
	jae	UseCaller
	mov	result, -2
	jmp	short Finish
UseBuiltIn:
	mov	ax, ds
	mov	word ptr gxBufPtr+2, ax
	mov	word ptr gxBufPtr, offset gxBuffer
	mov	gxBufMax, 1000h
	jmp	short Unlock
UseCaller:
	mov	ax, bufferSeg
	mov	word ptr gxBufPtr+2, ax
	mov	ax, bufferOff
	mov	word ptr gxBufPtr, ax
	mov	ax, bufferSize
	mov	gxBufMax, ax
Unlock:
	mov	byte ptr gxBufLock, 0
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxSetBuffer endp

; Return the current buffer and its size.
gxGetBuffer proc far uses ds es si di, bufferPtr:dword, sizePtr:dword
	local	result:word
	LoadData
	les	di, bufferPtr
	mov	ax, word ptr gxBufPtr+2
	mov	es:[di+2], ax
	mov	ax, word ptr gxBufPtr
	mov	es:[di], ax
	les	di, sizePtr
	mov	ax, gxBufMax
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
gxGetBuffer endp

; Refill the buffer from the file. "consumed" is the offset of the first byte the
; caller has not used yet, so the file position moves back to it before the read.
; Returns the buffer offset, or sets carry if no file is attached.
gxFillBuffer proc far uses ds es si di, consumed:word
	local	result:word
	local	unused[6]:byte
	LoadData
	push	bx
	push	cx
	push	dx
	cmp	gxHandle, -1
	jne	Seek
	stc
	mov	result, -1
	jmp	short Restore
Seek:
	les	di, gxBufPtr
	mov	ax, consumed
	sub	ax, di
	add	gxFile_L, ax
	adc	gxFile_H, 0
	mov	bx, gxHandle
	mov	cx, gxFile_H
	mov	dx, gxFile_L
	mov	al, 0
	mov	ah, 42h
	int	21h
	mov	bx, gxHandle
	mov	cx, gxBufMax
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 3Fh
	int	21h
	pop	ds
	mov	result, di
Restore:
	pop	dx
	pop	cx
	pop	bx
	mov	ax, result
	ret
gxFillBuffer endp

; Write everything before "position" and return the start of the buffer.
; Carry is set if DOS wrote less than it was asked to.
gxWriteBuffer proc far uses ds es si di, position:word
	local	result:word
	LoadData
	push	bx
	push	cx
	push	dx
	cmp	gxHandle, -1
	jne	Write
	stc
	mov	result, -2
	jmp	short Restore
Write:
	les	di, gxBufPtr
	mov	si, position
	sub	si, di
	mov	bx, gxHandle
	mov	cx, si
	mov	dx, di
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 40h
	int	21h
	pop	ds
	clc
	mov	result, di
	cmp	ax, si
	je	Restore
	stc
	mov	result, -4
Restore:
	pop	dx
	pop	cx
	pop	bx
	mov	ax, result
	ret
gxWriteBuffer endp

; Attach an open file at the given position. Reading fills the buffer straight away.
gxOpenBuffer proc far uses ds es si di, handle:word, positionHigh:word, positionLow:word, writing:word, bufferSeg:word, bufferOff:word, sizeSeg:word, sizeOff:word
	local	result:word
	LoadData
	mov	ax, handle
	mov	gxHandle, ax
	push	bufferSeg
	push	bufferOff
	push	sizeSeg
	push	sizeOff
	call	gxGetBuffer
	mov	ax, positionHigh
	mov	gxFile_H, ax
	mov	ax, positionLow
	mov	gxFile_L, ax
	cmp	writing, 0
	jne	Opened
	push	word ptr gxBufPtr
	call	gxFillBuffer
	jae	Opened
	mov	result, -3
	jmp	short Finish
Opened:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxOpenBuffer endp

; Detach the file. The caller still has to close the DOS handle.
gxCloseBuffer proc far uses ds es si di
	local	result:word
	LoadData
	mov	gxHandle, -1
	mov	result, 0
	mov	ax, result
	ret
gxCloseBuffer endp

; New in 2.02. Claim the buffer, or return -999 if someone already has it.
; Nothing in the game calls this directly. The name is ours.
LockBuffer proc far uses ds es si di
	local	result:word
	LoadData
	cmp	byte ptr gxBufLock, 1
	jne	Claim
	mov	result, -999
	jmp	short Finish
Claim:
	mov	byte ptr gxBufLock, 1
	mov	result, 0
Finish:
	mov	ax, result
	ret
LockBuffer endp

; New in 2.02. Release the claim. The name is ours.
UnlockBuffer proc far uses ds es si di
	local	result:word
	LoadData
	mov	byte ptr gxBufLock, 0
	mov	result, 0
	mov	ax, result
	ret
UnlockBuffer endp
	end
