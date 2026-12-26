; Keep images on disk when memory is short.
;
; Four 16 KB slots in one 64 KB buffer show parts of the swap files. Version 2.02
; tracks unsaved changes separately from the access mode, and drops stale copies when
; the same page is in two slots.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxFarFree:far
	extrn gxFarMalloc:far
	.data

	extrn gxDMMDev:word
; Folder for the swap files, with a trailing backslash. DOS adds the name.
swapPath	db	65 dup (0)
swapPathEnd	dw	0

; The 64 KB buffer. "allocated" is the pointer DOS or the program gave us and
; pageSegment is rounded up to a paragraph. Version 2.01 kept only one.
callerSegment	dw	0
pageSegment	dw	0
allocated	dd	0

; Four slots: file handle, page, access mode and unsaved changes.
slots		dw	16 dup (0)


	.code
	public gxDMMFunc
	public gxDMMInstalled
	public gxInstallDMM
	public gxRemoveDMM

gxDMMInstalled proc far uses ds es si di
	local	result:word
	LoadData
	mov	result, 0
	cmp	byte ptr gxDMMDev, 1
	je	Finish
	mov	result, -29
Finish:
	mov	ax, result
	ret
gxDMMInstalled endp

; Set up the buffer and check that the swap folder can be written. A bufferSeg of
; zero asks gxFarMalloc for the memory.
gxInstallDMM proc far uses ds es si di, pathSeg:word, pathOff:word, bufferSeg:word
	local	result:word
	local	path[128]:byte
	LoadData
	cmp	byte ptr gxDMMDev, 1
	jne	CopyPath
	jmp	Success
CopyPath:
	push	ds
	cld
	push	dx
	mov	dx, pathSeg
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, pathOff
	mov	di, bp
	sub	di, 82h
	mov	pathSeg, es
	mov	pathOff, di
CopyPathByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyPathByte
	pop	ds
	push	dx
	mov	dx, ss
	mov	ds, dx
	pop	dx
	mov	si, bp
	sub	si, 82h
	mov	ax, @data
	mov	es, ax
	mov	di, offset swapPath
	cmp	byte ptr [si], 0
	je	UseCurrentDrive
	cmp	byte ptr [si+1], 3Ah
	jne	UseCurrentDrive
	movsb
	and	byte ptr es:[di-1], 0DFh
	movsb
	jmp	short CheckRoot
UseCurrentDrive::
	mov	ah, 19h
	int	21h
	add	al, 41h
	mov	es:[di], al
	inc	di
	mov	byte ptr es:[di], 3Ah
	inc	di
CheckRoot:
	cmp	byte ptr [si], 0
	je	GetCurrentFolder
	cmp	byte ptr [si], 5Ch
	je	AppendPath
GetCurrentFolder:
	mov	byte ptr es:[di], 5Ch
	inc	di
	push	ds
	push	si
	LoadData
	mov	si, di
	mov	dl, byte ptr swapPath
	sub	dl, 40h
	mov	ah, 47h
	int	21h
	pop	si
	pop	ds
	jae	FindEnd
BadPath:
	mov	result, -32
	jmp	Finish
FindEnd:
	mov	di, offset swapPath
	mov	ax, 0
	mov	cx, 41h
	repne scasb
	or	cx, cx
	je	BadPath
	dec	di
	cmp	byte ptr es:[di-1], 5Ch
	je	AppendPath
AddSeparator::
	mov	byte ptr es:[di], 5Ch
	inc	di
AppendPath:
	cld
	mov	ax, di
	sub	ax, offset swapPath
	mov	cx, 41h
	sub	cx, ax
AppendByte:
	movsb
	dec	cx
	je	BadPath
	cmp	byte ptr es:[di-1], 0
	jne	AppendByte
	dec	di
	cmp	byte ptr es:[di-1], 5Ch
	je	PathReady
	mov	byte ptr es:[di], 5Ch
	inc	di
	mov	byte ptr es:[di], 0
PathReady::
	LoadData
	mov	word ptr swapPathEnd, di
	mov	dx, offset swapPath
TryFile::
	mov	cx, 0
	mov	ah, 5Ah
	int	21h
	jae	RemoveTrial
	mov	result, -32
	jmp	Finish
RemoveTrial:
	mov	bx, ax
	mov	ah, 3Eh
	int	21h
	jb	TrialFailed
	mov	dx, offset swapPath
	mov	ah, 41h
	int	21h
	jae	GetBuffer
TrialFailed:
	mov	result, -32
	jmp	short Finish
GetBuffer:
	LoadData
	mov	dx, bufferSeg
	xor	ax, ax
	mov	word ptr allocated+2, dx
	mov	word ptr allocated, ax
	mov	word ptr callerSegment, dx
	cmp	dx, 0
	jne	ClearSlots
	mov	dx, 1
	push	dx
	mov	ax, 10h
	push	ax
	call	gxFarMalloc
	or	dx, dx
	jne	AlignBuffer
	mov	result, -26
	jmp	short Finish
AlignBuffer:
	mov	word ptr allocated+2, dx
	mov	word ptr allocated, ax
	or	ax, ax
	je	ClearSlots
	add	ax, 10h
	mov	cl, 4
	shr	ax, cl
	add	dx, ax
ClearSlots:
	mov	word ptr pageSegment, dx
	mov	si, offset slots
	mov	cx, 4
ClearSlot:
	mov	word ptr [si], -1
	mov	word ptr [si+2], -1
	mov	word ptr [si+4], -1
	mov	word ptr [si+6], 0
	add	si, 8
	loop	ClearSlot
	mov	byte ptr gxDMMDev, 1
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxInstallDMM endp

; Free the buffer if we allocated it.
gxRemoveDMM proc far uses ds es si di
	local	result:word
	LoadData
	mov	result, 0
	cmp	byte ptr gxDMMDev, 0
	je	Removed
	cmp	word ptr callerSegment, 0
	jne	Removed
	push	word ptr allocated+2
	push	word ptr allocated
	call	gxFarFree
	or	ax, ax
	je	Removed
	mov	result, -25
	jmp	short RemoveExit
Removed:
	mov	byte ptr gxDMMDev, 0
	mov	result, 0
RemoveExit:
	mov	ax, result
Unused::
	ret
gxRemoveDMM endp

; One entry point for everything, numbered like expanded memory calls. The function
; is in the high byte: 41h buffer address, 42h free pages, 43h allocate, 44h map,
; 45h free, 4Ch pages in use. The low byte is the slot. BX is the page or count, CX
; the access mode and DX the handle.
gxDMMFunc proc far uses ds es si di, functionAndSlot:word
	local	result:word
	local	pageNumber:word
	local	access:word
	local	handle:word
	local	namePtr:dword
	local	foundSlot:word
	local	foundAccess:word
	local	foundChanged:word
	LoadData
	mov	pageNumber, bx
	mov	access, cx
	mov	handle, dx
	mov	ax, es
	mov	word ptr namePtr+2, ax
	mov	word ptr namePtr, di
	mov	ah, byte ptr functionAndSlot+1
	mov	byte ptr functionAndSlot+1, 0
	cmp	ah, 42h
	jne	CheckInstalled
	jmp	FreePages
CheckInstalled:
	cmp	byte ptr gxDMMDev, 1
	je	CheckMap
	mov	result, -29
	jmp	Finish
CheckMap:
	cmp	ah, 44h
	jne	CheckAddress
	jmp	short MapPage
CheckAddress:
	cmp	ah, 41h
	jne	CheckSize
	jmp	BufferAddress
CheckSize:
	cmp	ah, 4Ch
	jne	CheckAllocate
	jmp	PagesInUse
CheckAllocate:
	cmp	ah, 43h
	jne	CheckFree
	jmp	Allocate
CheckFree:
	cmp	ah, 45h
	jne	BadFunction
	jmp	Free
BadFunction:
	mov	result, -30
	jmp	Finish
MapPage:
	mov	ax, @data
	mov	es, ax
	mov	di, offset slots
	mov	dx, handle
	mov	bx, pageNumber
	xor	ax, ax
	mov	cx, -1
	mov	foundSlot, -1
	; Look for the page. Prefer the copy with the highest access mode.
TrySlot:
	cmp	es:[di], dx
	jne	NextSlot
	cmp	es:[di+2], bx
	jne	NextSlot
	cmp	es:[di+4], cx
	jle	NextSlot
	mov	cx, es:[di+6]
	mov	foundChanged, cx
	mov	cx, es:[di+4]
	mov	foundAccess, cx
	mov	foundSlot, ax
NextSlot:
	add	di, 8
	inc	al
	cmp	al, 4
	jb	TrySlot
	mov	ax, foundSlot
	cmp	ax, -1
	je	ReplaceSlot
	cmp	byte ptr functionAndSlot, al
	jne	ReplaceSlot
	mov	di, offset slots
	mov	bl, 8
	mul	bl
	add	di, ax
	cmp	word ptr es:[di+4], -1
	je	ReplaceSlot
	mov	cx, access
	cmp	es:[di+4], cx
	jne	ReuseSlot
	jmp	Mapped
ReuseSlot:
	mov	es:[di+4], cx
	mov	word ptr es:[di+6], 1
	jmp	Mapped
	; Write the old page back if it has unsaved changes.
ReplaceSlot:
	mov	di, offset slots
	mov	al, 8
	mul	byte ptr functionAndSlot
	add	di, ax
	cmp	word ptr es:[di], -1
	je	FillSlot
	cmp	word ptr es:[di+6], 0
	je	FillSlot
	mov	ax, 4000h
	mul	word ptr es:[di+2]
	mov	bx, es:[di]
	mov	cx, dx
	mov	dx, ax
	mov	al, 0
	mov	ah, 42h
	int	21h
	jb	SaveFailed
	mov	ax, 4000h
	mul	functionAndSlot
	mov	bx, es:[di]
	mov	cx, 4000h
	mov	dx, ax
	push	ds
	mov	ax, word ptr pageSegment
	mov	ds, ax
	mov	ah, 40h
	int	21h
	pop	ds
	jae	FillSlot
SaveFailed:
	jmp	DiskError
FillSlot:
	mov	dx, handle
	mov	es:[di], dx
	mov	bx, pageNumber
	mov	es:[di+2], bx
	mov	cx, access
	mov	es:[di+4], cx
	mov	es:[di+6], cx
	cmp	byte ptr foundSlot, 0FFh
	jne	CopySlot
	mov	ax, 4000h
	mul	bx
	mov	bx, handle
	mov	cx, dx
	mov	dx, ax
	mov	al, 0
	mov	ah, 42h
	int	21h
	jb	LoadFailed
	mov	ax, 4000h
	mul	functionAndSlot
	mov	bx, handle
	mov	cx, 4000h
	mov	dx, ax
	push	ds
	mov	ax, word ptr pageSegment
	mov	ds, ax
	mov	ah, 3Fh
	int	21h
	pop	ds
	jae	Mapped
LoadFailed:
	jmp	short DiskError
	; Another slot already has this page, so copy it. New in 2.02: unsaved changes
	; move with it and the old slot no longer counts as current.
CopySlot:
	cmp	foundChanged, 1
	jne	CopyPage
	mov	ax, foundChanged
	mov	es:[di+6], ax
CopyPage:
	mov	bx, word ptr pageSegment
	mov	cx, 4000h
	mov	ds, bx
	mov	ax, foundSlot
	mul	cx
	mov	si, ax
	mov	es, bx
	mov	ax, functionAndSlot
	mul	cx
	mov	di, ax
	shr	cx, 1
	rep movsw
	mov	ax, @data
	mov	es, ax
	mov	di, offset slots
	mov	al, 8
	mul	byte ptr foundSlot
	add	di, ax
	mov	cx, access
	cmp	foundSlot, word ptr -1
	je	CheckStale
	cmp	word ptr es:[di+4], 0
	je	MarkOldSlot
CheckStale:
	cmp	es:[di+4], cx
	jne	Mapped
	mov	word ptr es:[di], -1
	mov	word ptr es:[di+2], -1
	mov	word ptr es:[di+4], -1
MarkOldSlot:
	mov	word ptr es:[di+4], -1
	mov	word ptr es:[di+6], 0
Mapped:
	mov	result, 0
	jmp	Finish
DiskError:
	mov	result, -30
	jmp	Finish
BufferAddress:
	mov	bx, word ptr pageSegment
	mov	result, 0
	jmp	Finish
FreePages:
	cmp	byte ptr gxDMMDev, 1
	je	SwapDrive
	mov	ah, 19h
	int	21h
	inc	al
	mov	dl, al
	jmp	short AskDos
SwapDrive:
	mov	dl, byte ptr swapPath
	and	dl, 0DFh
	sub	dl, 40h
AskDos:
	mov	ah, 36h
	int	21h
	cmp	ax, -1
	je	NoDrive
	mul	cx
	mul	bx
	mov	bx, 4000h
	div	bx
	mov	bx, ax
	mov	dx, ax
	mov	result, 0
	jmp	Finish
NoDrive:
	mov	result, -30
	jmp	Finish
PagesInUse:
	mov	bx, dx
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
	mov	bx, 4000h
	div	bx
	mov	bx, ax
	mov	result, 0
	jmp	Finish
Allocate:
	mov	si, word ptr swapPathEnd
	mov	byte ptr [si], 0
	mov	cx, 0
	mov	dx, offset swapPath
	mov	ah, 5Ah
	int	21h
	jae	FillFile
	mov	result, -32
	jmp	Finish
FillFile:
	mov	dx, ax
	mov	cx, pageNumber
WritePage:
	push	cx
	push	dx
	mov	bx, dx
	mov	cx, 4000h
	mov	dx, 0
	push	ds
	mov	ax, word ptr pageSegment
	mov	ds, ax
	mov	ah, 40h
	int	21h
	pop	ds
	pop	dx
	pop	cx
	jb	DiskFull
	loop	WritePage
	mov	cx, 0Dh
	cld
	LoadData
	mov	si, word ptr swapPathEnd
	les	di, namePtr
	rep movsb
	mov	result, 0
	jmp	short Finish
DiskFull:
	mov	result, -32
	jmp	short Finish
Free:
	mov	si, offset slots
	mov	dx, handle
	mov	ax, -1
	mov	cx, 4
ForgetSlot:
	cmp	[si], dx
	jne	ForgetNext
	mov	[si], ax
	mov	[si+2], ax
	mov	word ptr [si+4], 0
ForgetNext:
	add	si, 8
	loop	ForgetSlot
	mov	bx, handle
	mov	ah, 3Eh
	int	21h
	jb	FreeFailed
	mov	cx, 0Dh
	cld
	mov	ax, @data
	mov	es, ax
	mov	di, word ptr swapPathEnd
	lds	si, namePtr
	rep movsb
	mov	dx, offset swapPath
	push	ds
	mov	ax, es
	mov	ds, ax
	mov	ah, 41h
	int	21h
	pop	ds
	jb	FreeFailed
	mov	result, 0
	jmp	short Finish
FreeFailed:
	mov	result, -30
Finish:
	mov	ax, result
	ret
gxDMMFunc endp
	end
