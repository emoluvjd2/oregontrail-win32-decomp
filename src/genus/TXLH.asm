; Read the header of a font stored in a Genus library file.

	.model large, pascal
	include genus.inc
	extrn gxCloseFile:far
	extrn gxOpenFile:far
	extrn txVerifyBuffer:far
	.data
	extrn gxHBuff:word

	.code
	public txGetLibHeader
	public txVerifyLib

; Open the entry, read the 84-byte font header into gxHBuff and check it.
; Returns -1000 if the entry is shorter than a header.
txVerifyLib proc far uses ds es si di, librarySeg:word, libraryOff:word, nameSeg:word, nameOff:word
	local	result:word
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
	or	ax, ax
	jge	ReadHeader
	mov	result, ax
	jmp	short VerifyLibExit
ReadHeader:
	mov	handle, ax
	mov	si, offset gxHBuff
	mov	bx, handle
	mov	cx, 54h
	mov	dx, si
	mov	ah, 3Fh
	int	21h
	cmp	ax, 54h
	je	CheckHeader
	mov	result, -1000
	jmp	short CloseEntry
CheckHeader:
	push	ds
	push	si
	call	txVerifyBuffer
	mov	result, ax
CloseEntry:
	push	librarySeg
	push	libraryOff
	call	gxCloseFile
VerifyLibExit:
	mov	ax, result
	ret
txVerifyLib endp

; Copy the checked header to the caller.
txGetLibHeader proc far uses ds es si di, librarySeg:word, libraryOff:word, nameSeg:word, nameOff:word, header:dword
	local	result:word
	LoadData
	push	librarySeg
	push	libraryOff
	push	nameSeg
	push	nameOff
	call	txVerifyLib
	or	ax, ax
	je	CopyHeader
	mov	result, ax
	jmp	short GetLibHeaderExit
CopyHeader:
	mov	si, offset gxHBuff
	les	di, header
	cld
	mov	cx, 54h
	rep movsb
	mov	result, 0
GetLibHeaderExit:
	mov	ax, result
	ret
txGetLibHeader endp
	end
