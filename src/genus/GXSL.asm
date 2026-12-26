; Read, write and scale single rows of an offscreen image.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxBumpVirtual:far
	extrn gxMapVirtual:far

	.code
	public gxGetVirtualScanLine
	public gxScaleNext
	public gxScaleScanLine
	public gxSetVirtualScanLine

; Copy one row, with all its planes, out of an image.
gxGetVirtualScanLine proc far uses ds es si di, header:dword, row:word, buffer:dword
	local	result:word
	local	planesLeft:word
	local	rowBytes:word
	local	lastFit:word
	local	bankEnd:word
	LoadData
	lds	si, header
	les	di, buffer
	mov	al, [si+imgPlanes]
	xor	ah, ah
	mov	planesLeft, ax
	mov	ax, [si+imgStride]
	mov	rowBytes, ax
	mov	ax, [si+imgSlotCount]
	mov	bx, 4000h
	mul	bx
	mov	bankEnd, ax
	dec	ax
	sub	ax, rowBytes
	mov	lastFit, ax
	mov	ax, [si+imgBottom]
	cmp	ax, row
	jae	MapRow
	mov	result, -27
	jmp	short Finish
MapRow:
	push	ds
	push	si
	xor	ax, ax
	push	ax
	mov	ax, row
	push	ax
	mov	ax, 0
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	CopyRow
	mov	result, ax
	jmp	short Finish
CopyRow:
	mov	ds, dx
	mov	si, ax
	mov	bx, lastFit
	cld
NextPlane:
	mov	cx, rowBytes
	cmp	si, bx
	jbe	CopyWords
CopyByte:
	cmp	si, bankEnd
	jne	MoveByte
	mov	dx, word ptr header+2
	mov	ax, word ptr header
	clc
	call	gxBumpVirtual
	jae	MoveByte
	mov	result, ax
	jmp	short Finish
MoveByte:
	movsb
	loop	CopyByte
	jmp	short PlaneDone
CopyWords:
	shr	cx, 1
	rep movsw
PlaneDone:
	dec	planesLeft
	jne	NextPlane
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxGetVirtualScanLine endp

; Copy one row, with all its planes, into an image.
gxSetVirtualScanLine proc far uses ds es si di, header:dword, row:word, buffer:dword
	local	result:word
	local	planesLeft:word
	local	rowBytes:word
	local	lastFit:word
	local	bankEnd:word
	LoadData
	les	di, header
	lds	si, buffer
	mov	al, es:[di+imgPlanes]
	xor	ah, ah
	mov	planesLeft, ax
	mov	ax, es:[di+imgStride]
	mov	rowBytes, ax
	mov	ax, es:[di+imgSlotCount]
	mov	bx, 4000h
	mul	bx
	mov	bankEnd, ax
	dec	ax
	sub	ax, rowBytes
	mov	lastFit, ax
	mov	ax, es:[di+imgBottom]
	cmp	ax, row
	jae	MapRow
	mov	result, -27
	jmp	short Finish
MapRow:
	push	es
	push	di
	xor	ax, ax
	push	ax
	mov	ax, row
	push	ax
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	CopyRow
	mov	result, ax
	jmp	short Finish
CopyRow:
	mov	es, dx
	mov	di, ax
	mov	bx, lastFit
	cld
NextPlane:
	mov	cx, rowBytes
	cmp	di, bx
	jbe	CopyWords
CopyByte:
	cmp	di, bankEnd
	jne	MoveByte
	mov	dx, word ptr header+2
	mov	ax, word ptr header
	stc
	call	gxBumpVirtual
	jae	MoveByte
	mov	result, ax
	jmp	short Finish
MoveByte:
	movsb
	loop	CopyByte
	jmp	short PlaneDone
CopyWords:
	shr	cx, 1
	rep movsw
PlaneDone:
	dec	planesLeft
	jne	NextPlane
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxSetVirtualScanLine endp

; Move one step along while scaling. Whole steps are added to the position and the
; leftover is kept for next time.
gxScaleNext proc far uses ds es si di, position:dword, leftover:dword, sourceSize:word, targetSize:word
	local	result:word
	local	smaller:word
	LoadData
	mov	ax, sourceSize
	xor	dx, dx
	mov	bx, targetSize
	cmp	ax, bx
	jg	Divide
	xchg	ax, bx
Divide:
	mov	smaller, bx
	div	bx
	lds	si, leftover
	add	dx, [si]
	cmp	dx, smaller
	jb	StoreStep
	sub	dx, smaller
	inc	ax
StoreStep:
	mov	[si], dx
	lds	si, position
	add	[si], ax
	mov	result, 0
	mov	ax, result
	ret
gxScaleNext endp

; Stretch or shrink one row by repeating or skipping pixels.
gxScaleScanLine proc far uses ds es si di, source:dword, sourceRowBytes:word, sourceWidth:word, planes:word, bits:word, targetWidth:word, target:dword
	local	result:word
	local	sourceBit:word
	local	planesDone:word
	local	shrinking:word
	local	extraSteps:word
	local	leftover:word
	local	divisor:word
	local	pixelsLeft:word
	local	targetRowBytes:word
	LoadData
	lds	si, source
	les	di, target
	mov	planesDone, 0
	mov	ax, sourceWidth
	xor	dx, dx
	mov	bx, targetWidth
	mov	shrinking, 1
	cmp	ax, bx
	jge	Divide
	xchg	ax, bx
	mov	shrinking, 0
Divide:
	mov	divisor, bx
	div	bx
	cmp	ax, 0
	je	CheckFormat
	dec	ax
CheckFormat:
	mov	extraSteps, ax
	mov	leftover, dx
	mov	ax, planes
	mov	bx, bits
	cmp	ax, 1
	je	OnePlane
	cmp	ax, 3
	je	CheckPlanar
	cmp	ax, 4
	je	CheckPlanar
	jmp	short BadFormat
OnePlane:
	cmp	bx, 1
	je	ScaleBits
	cmp	bx, 2
	jne	Check256
	jmp	ScalePairs
Check256:
	cmp	bx, 8
	jne	BadFormat
	jmp	ScaleBytes
CheckPlanar:
	cmp	bx, 1
	je	PlaneRowBytes
BadFormat:
	mov	result, -6
	jmp	Finish
PlaneRowBytes:
	mov	ax, targetWidth
	xor	dx, dx
	mov	bx, 8
	div	bx
	or	dx, dx
	je	EvenRowBytes
	inc	ax
EvenRowBytes:
	mov	bx, ax
	and	bx, 1
	add	ax, bx
	mov	targetRowBytes, ax
ScaleBits:
	cmp	shrinking, 1
	je	ShrinkBits
	jmp	short StretchBits
ShrinkBits:
	mov	ax, targetWidth
	mov	pixelsLeft, ax
	mov	bx, leftover
	xor	dl, dl
	mov	dh, 0
	mov	ah, 0
	; AH is the bit position in the source byte and DH the one in the target byte.
TakeBit:
	mov	al, [si]
	mov	cl, ah
	rol	al, cl
	and	al, 80h
	mov	cl, dh
	ror	al, cl
	or	dl, al
	inc	dh
	cmp	dh, 8
	jne	SkipBits
	mov	es:[di], dl
	inc	di
	xor	dx, dx
SkipBits:
	xor	cx, cx
	mov	cl, ah
	inc	cx
	add	cx, extraSteps
	add	bx, leftover
	cmp	bx, divisor
	jb	SkipBytes
	sub	bx, divisor
	inc	cx
SkipBytes:
	cmp	cx, 8
	jb	BitTaken
	push	cx
	shr	cx, 1
	shr	cx, 1
	shr	cx, 1
	add	si, cx
	pop	cx
	and	cx, 7
BitTaken:
	mov	ah, cl
	dec	pixelsLeft
	jne	TakeBit
	or	dx, dx
	je	ShrinkBitsDone
	mov	es:[di], dl
	inc	di
ShrinkBitsDone:
	jmp	short NextPlane
StretchBits:
	mov	ax, targetWidth
	mov	pixelsLeft, ax
	mov	bx, leftover
	xor	dl, dl
	mov	dh, 0
	mov	ah, [si]
	mov	sourceBit, 0
NextSourceBit:
	mov	al, ah
	and	al, 80h
	rol	ah, 1
	inc	sourceBit
	cmp	sourceBit, 8
	jne	CountRepeats
	mov	sourceBit, 0
	inc	si
	mov	ah, [si]
CountRepeats:
	mov	cx, extraSteps
	inc	cx
	add	bx, leftover
	cmp	bx, divisor
	jb	RepeatBit
	sub	bx, divisor
	inc	cx
RepeatBit:
	push	cx
	push	ax
	mov	cl, dh
	ror	al, cl
	or	dl, al
	pop	ax
	inc	dh
	cmp	dh, 8
	jne	BitRepeated
	mov	es:[di], dl
	inc	di
	xor	dx, dx
BitRepeated:
	pop	cx
	dec	pixelsLeft
	je	StretchBitsDone
	loop	RepeatBit
	jmp	short NextSourceBit
StretchBitsDone:
	or	dx, dx
	je	NextPlane
	mov	es:[di], dl
	inc	di
NextPlane:
	inc	planesDone
	mov	ax, planesDone
	cmp	ax, planes
	je	AllPlanesDone
	mov	si, word ptr source
	mov	bx, sourceRowBytes
	mul	bx
	add	si, ax
	mov	di, word ptr target
	mov	ax, planesDone
	mov	bx, targetRowBytes
	mul	bx
	add	di, ax
	jmp	ScaleBits
AllPlanesDone:
	mov	result, 0
	jmp	Finish
ScalePairs:
	cmp	shrinking, 1
	je	ShrinkPairs
	jmp	short StretchPairs
ShrinkPairs:
	mov	ax, targetWidth
	mov	pixelsLeft, ax
	mov	bx, leftover
	xor	dl, dl
	mov	dh, 0
	mov	ah, 0
TakePair:
	mov	al, [si]
	mov	cl, ah
	shl	cl, 1
	rol	al, cl
	and	al, 0C0h
	mov	cl, dh
	ror	al, cl
	or	dl, al
	inc	dh
	inc	dh
	cmp	dh, 8
	jne	SkipPairs
	mov	es:[di], dl
	inc	di
	xor	dx, dx
SkipPairs:
	xor	cx, cx
	mov	cl, ah
	inc	cx
	add	cx, extraSteps
	add	bx, leftover
	cmp	bx, divisor
	jb	SkipPairBytes
	sub	bx, divisor
	inc	cx
SkipPairBytes:
	cmp	cx, 4
	jb	PairTaken
	push	cx
	shr	cx, 1
	shr	cx, 1
	add	si, cx
	pop	cx
	and	cx, 3
PairTaken:
	mov	ah, cl
	dec	pixelsLeft
	jne	TakePair
	or	dx, dx
	je	PairsDone
	mov	es:[di], dl
	inc	di
PairsDone:
	mov	result, 0
	jmp	Finish
StretchPairs:
	mov	ax, targetWidth
	mov	pixelsLeft, ax
	mov	bx, leftover
	xor	dl, dl
	mov	dh, 0
	mov	ah, [si]
	mov	sourceBit, 0
NextSourcePair:
	mov	al, ah
	and	al, 0C0h
	rol	ah, 1
	rol	ah, 1
	inc	sourceBit
	cmp	sourceBit, 4
	jne	CountPairRepeats
	mov	sourceBit, 0
	inc	si
	mov	ah, [si]
CountPairRepeats:
	mov	cx, extraSteps
	inc	cx
	add	bx, leftover
	cmp	bx, divisor
	jb	RepeatPair
	sub	bx, divisor
	inc	cx
RepeatPair:
	push	cx
	push	ax
	mov	cl, dh
	ror	al, cl
	or	dl, al
	pop	ax
	inc	dh
	inc	dh
	cmp	dh, 8
	jne	PairRepeated
	mov	es:[di], dl
	inc	di
	xor	dx, dx
PairRepeated:
	pop	cx
	dec	pixelsLeft
	je	StretchPairsDone
	loop	RepeatPair
	jmp	short NextSourcePair
StretchPairsDone:
	or	dx, dx
	je	StretchSuccess
	mov	es:[di], dl
	inc	di
StretchSuccess:
	mov	result, 0
	jmp	short Finish
ScaleBytes:
	cmp	shrinking, 1
	jne	StretchBytes
	mov	bx, leftover
	mov	cx, targetWidth
TakeByte:
	movsb
	add	si, extraSteps
	add	bx, leftover
	cmp	bx, divisor
	jb	ByteTaken
	sub	bx, divisor
	inc	si
ByteTaken:
	loop	TakeByte
	mov	result, 0
	jmp	short Finish
StretchBytes:
	mov	bx, leftover
	mov	cx, targetWidth
NextSourceByte:
	lodsb
	stosb
	cmp	cx, extraSteps
	jl	ExtraByte
	push	cx
	mov	cx, extraSteps
	rep stosb
	pop	cx
	sub	cx, extraSteps
ExtraByte:
	add	bx, leftover
	cmp	bx, divisor
	jb	ByteDone
	sub	bx, divisor
	cmp	cx, 1
	jl	ByteDone
	stosb
	dec	cx
ByteDone:
	loop	NextSourceByte
	mov	result, 0
	jmp	short Finish
Finish:
	mov	ax, result
	ret
gxScaleScanLine endp
	end
