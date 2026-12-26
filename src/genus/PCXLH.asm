; Look at the header of a PCX picture in a library or in a file.

	.model large, pascal
	include genus.inc
	extrn gxCloseFile:far
	extrn gxOpenFile:far
	extrn pcxGetBufferType:far
	.data
	extrn gxHBuff:word

	.code
	public pcxGetLibHeader
	public pcxGetLibType
	public pcxVerifyLib

; Read the header into gxHBuff and check that its first byte is 0Ah. Returns zero, or -3000 if
; the file is not a PCX picture.
pcxVerifyLib proc far uses ds es si di, library:dword, file:dword
	local	result:word
	local	handle:word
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
	jge	ReadHeader
	mov	result, ax
	jmp	short VerifyLibExit
ReadHeader:
	mov	handle, ax
	mov	si, offset gxHBuff
	mov	bx, handle
	mov	cx, PCX_HEADER_SIZE
	mov	dx, si
	mov	ah, 3Fh
	int	21h
	cmp	ax, PCX_HEADER_SIZE
	je	CheckMark
	mov	result, -3000
	jmp	short VerifyClose
CheckMark:
	mov	al, [si]
	cmp	al, 0Ah
	je	VerifySuccess
	mov	result, -3000
	jmp	short VerifyClose
VerifySuccess:
	mov	result, 0
VerifyClose:
	mov	ax, word ptr library+2
	push	ax
	mov	ax, word ptr library
	push	ax
	call	gxCloseFile
VerifyLibExit:
	mov	ax, result
	ret
pcxVerifyLib endp

; Copy the 128-byte header to the caller.
pcxGetLibHeader proc far uses ds es si di, library:dword, file:dword, header:dword
	local	result:word
	LoadData
	mov	ax, word ptr library+2
	push	ax
	mov	ax, word ptr library
	push	ax
	mov	ax, word ptr file+2
	push	ax
	mov	ax, word ptr file
	push	ax
	call	pcxVerifyLib
	cmp	ax, 0
	je	CopyHeader
	mov	result, ax
	jmp	short GetLibHeaderExit
CopyHeader:
	mov	si, offset gxHBuff
	les	di, header
	cld
	mov	cx, PCX_HEADER_SIZE
	rep movsb
	mov	result, 0
GetLibHeaderExit:
	mov	ax, result
	ret
pcxGetLibHeader endp

; Return the number of the display that suits the picture, or a negative error.
; See pcxGetBufferType.
pcxGetLibType proc far uses ds es si di, library:dword, file:dword
	local	result:word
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
	mov	ax, offset gxHBuff
	push	ax
	call	pcxGetLibHeader
	or	ax, ax
	je	FindType
	mov	result, ax
	jmp	short GetLibTypeExit
FindType:
	push	ds
	mov	ax, offset gxHBuff
	push	ax
	call	pcxGetBufferType
	mov	result, ax
GetLibTypeExit:
	mov	ax, result
	ret
pcxGetLibType endp
	end
