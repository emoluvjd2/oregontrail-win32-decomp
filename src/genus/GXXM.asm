; Keep images in extended memory.
;
; The same four-slot scheme as gxDM, with an XMS handle in place of a file. Version
; 2.02 has the same two fixes.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxFarFree:far
	extrn gxFarMalloc:far
	.data

	extrn gxXMMDev:word
; Entry point of the extended memory driver.
xmsDriver	dd	0

; The 64 KB buffer, kept the same way as in gxDM.
callerSegment	dw	0
pageSegment	dw	0
allocated	dd	0

; Four slots: handle, page, access mode and unsaved changes.
slots		dw	16 dup (0)

; Copy request for the driver: length, source handle and offset, then target
; handle and offset.
moveBlock	dd	0
		dw	0
		dd	0
		dw	0
		dd	0


	.code
	public gxInstallXMM
	public gxRemoveXMM
	public gxXMMFunc
	public gxXMMInstalled
	public gxXMSInstalled

; Find the driver. It must be version 2.0 or later.
gxXMSInstalled proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, 4300h
	int	2Fh
	cmp	al, 80h
	je	GetEntry
	mov	result, -36
	jmp	short Finish
GetEntry:
	mov	ax, 4310h
	int	2Fh
	mov	word ptr xmsDriver, bx
	mov	word ptr xmsDriver+2, es
	mov	ah, 0
	call	dword ptr xmsDriver
	cmp	ax, 200h
	jae	Success
	mov	result, -36
	jmp	short Finish
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxXMSInstalled endp

gxXMMInstalled proc far uses ds es si di
	local	result:word
	LoadData
	mov	result, 0
	cmp	byte ptr gxXMMDev, 1
	je	Finish
	mov	result, -36
Finish:
	mov	ax, result
	ret
gxXMMInstalled endp

; Set up the 64 KB buffer. A bufferSeg of zero asks gxFarMalloc for it.
gxInstallXMM proc far uses ds es si di, bufferSeg:word
	local	result:word
	LoadData
	cmp	byte ptr gxXMMDev, 1
	jne	CheckDriver
	jmp	Success
CheckDriver:
	call	gxXMSInstalled
	or	ax, ax
	je	GetBuffer
	mov	result, -36
	jmp	short Finish
GetBuffer:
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
	mov	si, offset moveBlock
	mov	ax, 4000h
	mov	[si], ax
	mov	word ptr [si+2], 0
	mov	byte ptr gxXMMDev, 1
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxInstallXMM endp

; Free the buffer if we allocated it.
gxRemoveXMM proc far uses ds es si di
	local	result:word
	LoadData
	mov	result, 0
	cmp	byte ptr gxXMMDev, 0
	je	Removed
	cmp	word ptr callerSegment, 0
	jne	Removed
	push	word ptr allocated+2
	push	word ptr allocated
	call	gxFarFree
	or	ax, ax
	je	Removed
	mov	result, -25
	jmp	short Finish
Removed:
	mov	byte ptr gxXMMDev, 0
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxRemoveXMM endp

; Takes the same function numbers and registers as gxDMMFunc.
gxXMMFunc proc far uses ds es si di, functionAndSlot:word
	local	result:word
	local	pageNumber:word
	local	access:word
	local	handle:word
	local	foundSlot:word
	local	foundAccess:word
	local	foundChanged:word
	LoadData
	mov	pageNumber, bx
	mov	access, cx
	mov	handle, dx
	mov	ah, byte ptr functionAndSlot+1
	mov	byte ptr functionAndSlot+1, 0
	cmp	ah, 42h
	jne	CheckInstalled
	jmp	FreePages
CheckInstalled:
	cmp	byte ptr gxXMMDev, 1
	je	CheckMap
	mov	result, -36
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
	mov	result, -37
	jmp	Finish
MapPage:
	mov	ax, @data
	mov	es, ax
	mov	di, offset slots
	mov	si, offset moveBlock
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
	mov	word ptr [si+4], 0
	mov	ax, functionAndSlot
	mul	word ptr [si]
	mov	dx, word ptr pageSegment
	mov	[si+8], dx
	mov	[si+6], ax
	mov	dx, es:[di]
	mov	[si+0Ah], dx
	mov	ax, es:[di+2]
	mul	word ptr [si]
	mov	[si+0Eh], dx
	mov	[si+0Ch], ax
	mov	ah, 0Bh
	call	dword ptr xmsDriver
	or	ax, ax
	jne	FillSlot
	jmp	MoveFailed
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
	mov	[si+4], dx
	mov	ax, bx
	mul	word ptr [si]
	mov	[si+8], dx
	mov	[si+6], ax
	mov	word ptr [si+0Ah], 0
	mov	ax, functionAndSlot
	mul	word ptr [si]
	mov	dx, word ptr pageSegment
	mov	[si+0Eh], dx
	mov	[si+0Ch], ax
	mov	ah, 0Bh
	call	dword ptr xmsDriver
	or	ax, ax
	jne	Mapped
	jmp	short MoveFailed
	; Another slot already has this page, so copy it and retire the old copy.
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
MoveFailed:
	mov	result, -37
	jmp	Finish
BufferAddress:
	mov	bx, word ptr pageSegment
	mov	result, 0
	jmp	Finish
FreePages:
	cmp	byte ptr gxXMMDev, 1
	je	AskDriver
	call	gxXMSInstalled
	or	ax, ax
	je	AskDriver
	mov	result, ax
	jmp	Finish
AskDriver:
	mov	ah, 8
	call	dword ptr xmsDriver
	mov	cl, 4
	shr	ax, cl
	shr	dx, cl
	mov	bx, ax
	mov	result, 0
	jmp	short Finish
PagesInUse:
	mov	dx, handle
	mov	ah, 0Eh
	call	dword ptr xmsDriver
	or	ax, ax
	je	BadHandle
	mov	cl, 4
	shr	dx, cl
	mov	bx, dx
	mov	result, 0
	jmp	short Finish
BadHandle:
	mov	result, -37
	jmp	short Finish
Allocate:
	mov	dx, pageNumber
	mov	cl, 4
	shl	dx, cl
	mov	ah, 9
	call	dword ptr xmsDriver
	or	ax, ax
	je	NoMemory
	mov	result, 0
	jmp	short Finish
NoMemory:
	mov	result, -38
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
	mov	dx, handle
	mov	ah, 0Ah
	call	dword ptr xmsDriver
	or	ax, ax
	je	FreeFailed
	mov	result, 0
	jmp	short Finish
FreeFailed:
	mov	result, -37
Finish:
	mov	ax, result
	ret
gxXMMFunc endp
	end
