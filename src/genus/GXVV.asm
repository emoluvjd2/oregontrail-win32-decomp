; Copy part of one offscreen image to another.
;
; The two images can be in different kinds of memory and the pixels need not line up
; on byte boundaries. Operation 0 replaces, 1 is AND, 2 is OR and 3 is XOR.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxBumpVirtual:far
	extrn gxMapVirtual:far

	.code
	public gxVirtualVirtual

; Copy the source rectangle x1,y1 to x2,y2 so that its corner lands on x,y.
gxVirtualVirtual proc far uses ds es si di, source:dword, x1:word, y1:word, x2:word, y2:word, target:dword, x:word, y:word, operation:word
	local	result:word
	local	bitsPerPixel:word
	local	rowBits:word
	local	rowsLeft:word
	local	sourceBytes:word
	local	targetBytes:word
	local	sourceSkip[6]:byte
	local	sourceLastFit:word
	local	sourceBankEnd:word
	local	targetSkip[6]:byte
	local	targetLastFit:word
	local	targetBankEnd:word
	local	edgeMasks:word
	local	bitShift:word
	local	firstBits:word
	local	firstReads:word
	local	middleBytes:word
	local	lastRead:word
	local	firstRoutine:word
	local	middleRoutine:word
	local	lastRoutine:word
	local	sourceCopy[128]:byte
	LoadData
	mov	sourceBankEnd, 0
	mov	targetBankEnd, 0
	lds	si, source
	les	di, target
	mov	al, [si+imgPlanes]
	cmp	al, es:[di+imgPlanes]
	je	CheckBits
	mov	result, -6
	jmp	ResetWindows
CheckBits:
	mov	al, [si+imgBitsPerPixel]
	xor	ah, ah
	mov	bitsPerPixel, ax
	cmp	al, es:[di+imgBitsPerPixel]
	je	ClipLeft
	mov	result, -6
	jmp	ResetWindows
ClipLeft:
	mov	ax, x1
	or	ax, ax
	jge	CheckLeft
	neg	ax
	add	x, ax
	xor	ax, ax
	mov	x1, ax
CheckLeft:
	cmp	ax, [si+imgRight]
	jbe	ClipRight
	mov	result, 0
	jmp	ResetWindows
ClipRight:
	mov	ax, x2
	or	ax, ax
	jge	LimitRight
	mov	result, 0
	jmp	ResetWindows
LimitRight:
	cmp	ax, [si+imgRight]
	jbe	ClipTargetX
	mov	ax, [si+imgRight]
	mov	x2, ax
ClipTargetX:
	mov	ax, es:[di+imgRight]
	cmp	x, ax
	jbe	FindWidth
	mov	result, 0
	jmp	ResetWindows
FindWidth:
	sub	ax, x
	inc	ax
	mov	bx, x2
	sub	bx, x1
	inc	bx
	cmp	ax, bx
	jbe	CountBits
	mov	ax, bx
CountBits:
	mul	bitsPerPixel
	mov	rowBits, ax
	mov	bx, 8
	div	bx
	xor	bx, bx
	or	dx, dx
	je	ClipTop
	inc	ax
	inc	bx
ClipTop:
	mov	sourceBytes, ax
	mov	targetBytes, ax
	mov	firstReads, 1
	dec	ax
	mov	middleBytes, ax
	mov	lastRead, bx
	mov	ax, y1
	or	ax, ax
	jge	CheckTop
	neg	ax
	add	y, ax
	xor	ax, ax
	mov	y1, ax
CheckTop:
	cmp	ax, [si+imgBottom]
	jbe	ClipBottom
	mov	result, 0
	jmp	ResetWindows
ClipBottom:
	mov	ax, y2
	or	ax, ax
	jge	LimitBottom
	mov	result, 0
	jmp	ResetWindows
LimitBottom:
	cmp	ax, [si+imgBottom]
	jbe	ClipTargetY
	mov	ax, [si+imgBottom]
	mov	y2, ax
ClipTargetY:
	mov	ax, es:[di+imgBottom]
	cmp	y, ax
	jbe	FindHeight
	mov	result, 0
	jmp	ResetWindows
FindHeight:
	sub	ax, y
	inc	ax
	mov	bx, y2
	sub	bx, y1
	inc	bx
	cmp	ax, bx
	jbe	CheckSameImage
	mov	ax, bx
	; An image copied onto itself needs a second header, so each side can have its own
	; position.
CheckSameImage:
	mov	bl, es:[di+imgPlanes]
	xor	bh, bh
	mul	bx
	mov	rowsLeft, ax
	cmp	si, di
	jne	ShareWindow
	push	ds
	pop	ax
	push	es
	pop	bx
	cmp	ax, bx
	jne	ShareWindow
	mov	ax, ss
	mov	es, ax
	lea	di, sourceCopy
	mov	word ptr target+2, ax
	mov	word ptr target, di
	mov	cx, 40h
	push	si
	push	di
	rep movsw
	pop	di
	pop	si
	; Two images in the same kind of memory get two pages of the window each.
ShareWindow:
	mov	ax, [si+imgMemoryType]
	cmp	ax, es:[di+imgMemoryType]
	jne	FindMasks
	cmp	ax, 0
	je	FindMasks
	mov	bx, 8000h
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 2
	mov	sourceBankEnd, bx
	mov	word ptr es:[di+imgFirstSlot], 2
	mov	word ptr es:[di+imgSlotCount], 2
	mov	targetBankEnd, bx
FindMasks:
	mov	edgeMasks, 0FFh
	mov	bitShift, 0
	cmp	byte ptr bitsPerPixel, 8
	jne	FirstMask
	jmp	FindSkips
FirstMask:
	mov	ax, x
	mul	bitsPerPixel
	push	ax
	and	ax, 7
	mov	cx, ax
	mov	al, 0FFh
	shr	al, cl
	mov	byte ptr edgeMasks, al
	mov	bx, 8
	sub	bx, cx
	mov	firstBits, bx
	pop	ax
	add	ax, rowBits
	and	ax, 7
	mov	cx, ax
	mov	ah, 0FFh
	shr	ah, cl
	not	ah
	mov	byte ptr edgeMasks+1, ah
	cmp	bx, rowBits
	jl	FindShift
	mov	bx, rowBits
	mov	firstBits, bx
	or	ah, ah
	je	FindShift
	and	byte ptr edgeMasks, ah
	mov	byte ptr edgeMasks+1, 0
FindShift:
	mov	ax, x
	sub	ax, x1
	mul	bitsPerPixel
	and	ax, 7
	mov	bitShift, ax
	mov	firstReads, 1
	mov	ax, x1
	mul	bitsPerPixel
	and	ax, 7
	mov	bx, ax
	mov	ax, x
	mul	bitsPerPixel
	and	ax, 7
	cmp	bx, ax
	jle	CountMiddle
	inc	firstReads
CountMiddle:
	mov	ax, rowBits
	sub	ax, firstBits
	mov	bx, 8
	xor	dx, dx
	div	bx
	mov	middleBytes, ax
	or	dx, dx
	jne	CheckLastRead
	mov	byte ptr edgeMasks+1, 0
CheckLastRead:
	mov	lastRead, 0
	cmp	dx, bitShift
	jbe	CountReads
	inc	lastRead
CountReads:
	mov	ax, firstReads
	add	ax, middleBytes
	add	ax, lastRead
	mov	sourceBytes, ax
	mov	ax, middleBytes
	inc	ax
	cmp	byte ptr edgeMasks+1, 0
	je	CountWrites
	inc	ax
CountWrites:
	mov	targetBytes, ax
FindSkips:
	mov	ax, sourceBankEnd
	sub	ax, sourceBytes
	mov	sourceLastFit, ax
	mov	ax, [si+imgStride]
	sub	ax, sourceBytes
	mov	word ptr sourceSkip, ax
	mov	ax, targetBankEnd
	sub	ax, targetBytes
	mov	targetLastFit, ax
	mov	ax, es:[di+imgStride]
	sub	ax, targetBytes
	mov	word ptr targetSkip, ax
	mov	ax, operation
	cmp	ax, 3
	je	UseXor
	cmp	ax, 1
	je	UseAnd
	cmp	ax, 2
	je	UseOr
	mov	firstRoutine, offset FirstReplace
	mov	middleRoutine, offset MiddleReplace
	mov	lastRoutine, offset LastReplace
	jmp	short MapSource
UseXor:
	mov	firstRoutine, offset FirstXor
	mov	middleRoutine, offset MiddleXor
	mov	lastRoutine, offset LastXor
	jmp	short MapSource
UseAnd:
	mov	firstRoutine, offset FirstAnd
	mov	middleRoutine, offset MiddleAnd
	mov	lastRoutine, offset LastAnd
	jmp	short MapSource
UseOr:
	mov	firstRoutine, offset FirstOr
	mov	middleRoutine, offset MiddleOr
	mov	lastRoutine, offset LastOr
MapSource:
	push	ds
	push	si
	push	x1
	push	y1
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	MapTarget
	mov	result, ax
	jmp	ResetWindows
MapTarget:
	mov	ds, dx
	mov	si, ax
	push	es
	push	di
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	Start
	mov	result, ax
	jmp	ResetWindows
Start:
	mov	es, dx
	mov	di, ax
	cld
NextRow:
	mov	cx, bitShift
	cmp	byte ptr firstReads, 1
	je	FirstByte
	lodsb
	mov	ch, al
	cmp	si, sourceBankEnd
	jne	FirstByte
	mov	dx, word ptr source+2
	mov	ax, word ptr source
	clc
	call	gxBumpVirtual
	jae	FirstByte
	mov	result, ax
	jmp	ResetWindows
FirstByte:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	mov	bl, byte ptr edgeMasks
	and	al, bl
	jmp	firstRoutine
FirstXor::
	xor	es:[di], al
	jmp	short FirstDone
FirstAnd::
	not	bl
	or	al, bl
	and	es:[di], al
	jmp	short FirstDone
FirstOr::
	or	es:[di], al
	jmp	short FirstDone
FirstReplace::
	not	bl
	and	es:[di], bl
	or	es:[di], al
FirstDone:
	inc	di
	mov	bx, middleBytes
	or	bx, bx
	jne	ChooseMiddle
	jmp	LastByte
ChooseMiddle:
	cmp	operation, 0
	jne	MiddleByte
	or	cl, cl
	jne	MiddleByte
	cmp	si, sourceLastFit
	ja	MiddleByte
	cmp	di, targetLastFit
	jbe	FastMiddle
MiddleByte:
	cmp	di, targetBankEnd
	jne	MiddleSource
	mov	dx, word ptr target+2
	mov	ax, word ptr target
	stc
	call	gxBumpVirtual
	jae	MiddleSource
	mov	result, ax
	jmp	ResetWindows
MiddleSource:
	cmp	si, sourceBankEnd
	jne	ShiftMiddle
	mov	dx, word ptr source+2
	mov	ax, word ptr source
	clc
	call	gxBumpVirtual
	jae	ShiftMiddle
	mov	result, ax
	jmp	ResetWindows
ShiftMiddle:
	lodsb
	mov	ah, ch
	mov	ch, al
	ror	ax, cl
	jmp	middleRoutine
MiddleXor::
	xor	es:[di], al
	jmp	short MiddleDone
MiddleAnd::
	and	es:[di], al
	jmp	short MiddleDone
MiddleOr::
	or	es:[di], al
	jmp	short MiddleDone
MiddleReplace::
	mov	es:[di], al
MiddleDone:
	inc	di
	dec	bx
	jne	MiddleByte
	jmp	short LastByte
	; The pixels line up and the row stays in one bank, so copy whole words.
FastMiddle:
	cmp	di, targetBankEnd
	jne	FastSource
	mov	dx, word ptr target+2
	mov	ax, word ptr target
	stc
	call	gxBumpVirtual
	jae	FastSource
	mov	result, ax
	jmp	ResetWindows
FastSource:
	cmp	si, sourceBankEnd
	jne	CopyMiddle
	mov	dx, word ptr source+2
	mov	ax, word ptr source
	clc
	call	gxBumpVirtual
	jae	CopyMiddle
	mov	result, ax
	jmp	ResetWindows
CopyMiddle:
	mov	cx, bx
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
LastByte:
	mov	bh, byte ptr edgeMasks+1
	or	bh, bh
	je	RowDone
	cmp	di, targetBankEnd
	jne	LastSource
	mov	dx, word ptr target+2
	mov	ax, word ptr target
	stc
	call	gxBumpVirtual
	jae	LastSource
	mov	result, ax
	jmp	ResetWindows
LastSource:
	cmp	byte ptr lastRead, 0
	je	ShiftLast
	cmp	si, sourceBankEnd
	jne	ReadLast
	mov	dx, word ptr source+2
	mov	ax, word ptr source
	clc
	call	gxBumpVirtual
	jae	ReadLast
	mov	result, ax
	jmp	ResetWindows
ReadLast:
	lodsb
ShiftLast:
	mov	ah, ch
	ror	ax, cl
	mov	dx, bx
	not	dx
	and	al, bh
	jmp	lastRoutine
LastXor::
	xor	es:[di], al
	jmp	short LastDone
LastAnd::
	or	al, dh
	and	es:[di], al
	jmp	short LastDone
LastOr::
	or	es:[di], al
	jmp	short LastDone
LastReplace::
	and	es:[di], dh
	or	es:[di], al
LastDone:
	inc	di
RowDone:
	dec	rowsLeft
	je	Success
	cmp	di, targetBankEnd
	jne	EndSource
	mov	dx, word ptr target+2
	mov	ax, word ptr target
	stc
	call	gxBumpVirtual
	jae	EndSource
	mov	result, ax
	jmp	short ResetWindows
EndSource:
	cmp	si, sourceBankEnd
	jne	SkipSource
	mov	dx, word ptr source+2
	mov	ax, word ptr source
	clc
	call	gxBumpVirtual
	jae	SkipSource
	mov	result, ax
	jmp	short ResetWindows
SkipSource:
	add	si, word ptr sourceSkip
	jb	BumpSource
	cmp	sourceBankEnd, 0
	je	SkipTarget
	cmp	si, sourceBankEnd
	jb	SkipTarget
BumpSource:
	mov	dx, word ptr source+2
	mov	ax, word ptr source
	clc
	call	gxBumpVirtual
	jae	SkipTarget
	mov	result, ax
	jmp	short ResetWindows
SkipTarget:
	add	di, word ptr targetSkip
	jb	BumpTarget
	cmp	targetBankEnd, 0
	je	GoToNextRow
	cmp	di, targetBankEnd
	jb	GoToNextRow
BumpTarget:
	mov	dx, word ptr target+2
	mov	ax, word ptr target
	stc
	call	gxBumpVirtual
	jae	GoToNextRow
	mov	result, ax
	jmp	short ResetWindows
GoToNextRow:
	jmp	NextRow
Success:
	mov	result, 0
ResetWindows:
	lds	si, source
	mov	word ptr [si+imgFirstSlot], 0
	mov	word ptr [si+imgSlotCount], 4
	les	di, target
	mov	word ptr es:[di+imgFirstSlot], 0
	mov	word ptr es:[di+imgSlotCount], 4
	mov	ax, result
	ret
gxVirtualVirtual endp
	end
