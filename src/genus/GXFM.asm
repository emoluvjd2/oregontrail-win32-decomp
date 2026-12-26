; Allocate and free memory.
;
; DOS supplies the memory unless the program has installed its own routines with
; gxSetUserMalloc.

	.model large, pascal
	include genus.inc
	.data
	extrn gxFAPtr:word
	extrn gxFFPtr:word
	extrn gxFMPtr:word

	.code
	public gxFarAvail
	public gxFarFree
	public gxFarMalloc
	public gxSetUserMalloc

; Allocate "byteCount" bytes. Returns the address in DX:AX, or zero if there is not
; enough memory. DOS counts memory in 16-byte paragraphs. A request of 1 MB or more
; would overflow the division that converts to them.
gxFarMalloc proc far uses ds es si di, byteCount:dword
	local	result:word
	LoadData
	mov	dx, word ptr byteCount+2
	mov	ax, word ptr byteCount
	mov	si, offset gxFMPtr
	mov	bx, [si]
	add	bx, [si+2]
	je	AskDos
	push	dx
	push	ax
	call	dword ptr [si]
	jmp	short FarMallocDone
AskDos:
	mov	bx, 10h
	div	bx
	or	dx, dx
	je	CallDos
	inc	ax
CallDos:
	mov	bx, ax
	mov	ah, 48h
	int	21h
	jae	MakeAddress
	xor	dx, dx
	xor	ax, ax
	jmp	short FarMallocDone
MakeAddress:
	mov	dx, ax
	xor	ax, ax
FarMallocDone:
	mov	result, ax
	mov	ax, result
	ret
gxFarMalloc endp

; Free memory from gxFarMalloc. Returns 0, or -25 if it could not be freed.
gxFarFree proc far uses ds es si di, block:dword
	local	result:word
	LoadData
	les	di, block
	mov	si, offset gxFFPtr
	mov	bx, [si]
	add	bx, [si+2]
	je	FreeWithDos
	push	es
	push	di
	call	dword ptr [si]
	or	ax, ax
	je	FarFreeDone
	mov	result, -25
	jmp	short FarFreeExit
FreeWithDos:
	mov	ah, 49h
	int	21h
	jae	FarFreeDone
	mov	result, -25
	jmp	short FarFreeExit
FarFreeDone:
	mov	result, 0
FarFreeExit:
	mov	ax, result
	ret
gxFarFree endp

; Return the size in bytes of the largest block that can be allocated, in DX:AX.
gxFarAvail proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset gxFAPtr
	mov	bx, [si]
	add	bx, [si+2]
	je	AskDosSize
	call	dword ptr [si]
	jmp	short FarAvailDone
	; No block is this large. DOS refuses, but gives the largest size available in BX.
AskDosSize:
	mov	bx, -1
	mov	ah, 48h
	int	21h
	mov	ax, 10h
	mul	bx
FarAvailDone:
	mov	result, ax
	mov	ax, result
	ret
gxFarAvail endp

; Use the program's own memory routines, or go back to DOS if any of the three addresses
; is zero. They take the same parameters as gxFarMalloc, gxFarFree and gxFarAvail. The
; one that frees memory returns 0 if it worked.
gxSetUserMalloc proc far uses ds es si di, allocate:dword, release:dword, available:dword
	local	result:word
	LoadData
	mov	ax, word ptr allocate
	add	ax, word ptr allocate+2
	je	RemoveRoutines
	mov	ax, word ptr release
	add	ax, word ptr release+2
	je	RemoveRoutines
	mov	ax, word ptr available
	add	ax, word ptr available+2
	je	RemoveRoutines
	mov	ax, word ptr allocate
	mov	gxFMPtr, ax
	mov	ax, word ptr allocate+2
	mov	word ptr gxFMPtr+2, ax
	mov	ax, word ptr release
	mov	gxFFPtr, ax
	mov	ax, word ptr release+2
	mov	word ptr gxFFPtr+2, ax
	mov	ax, word ptr available
	mov	gxFAPtr, ax
	mov	ax, word ptr available+2
	mov	word ptr gxFAPtr+2, ax
	jmp	short SetUserMallocDone
	; AX is zero here.
RemoveRoutines:
	mov	gxFMPtr, ax
	mov	word ptr gxFMPtr+2, ax
	mov	gxFFPtr, ax
	mov	word ptr gxFFPtr+2, ax
	mov	gxFAPtr, ax
	mov	word ptr gxFAPtr+2, ax
SetUserMallocDone:
	mov	result, 0
	mov	ax, result
	ret
gxSetUserMalloc endp
	end
