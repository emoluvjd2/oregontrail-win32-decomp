; Decode a PCX picture from memory onto the screen.
;
; pcxBufferDisplay checks the picture and jumps to the routine for the display. If the shared
; file buffer in gxSB is attached to a file, the picture can be longer than the buffer and
; gxFillBuffer reads the rest.

	.model large, pascal
	include genus.inc
	extrn gxBumpXGA:far
	extrn gxFillBuffer:far
	extrn gxGetBIOSMode:far
	extrn gxGetDisplay:far
	extrn gxGetDispStruc:far
	extrn gxMapToKernel:far
	extrn gxResetXGA:far
	extrn gxSetXGA:far
	.data
	extrn gxMcheck:word
	extrn pcxBdInit:word

; The drawing routine for each entry in modeRecords. InstallDrivers fills it in.
displayDrivers	dw	17 dup (-1)

	.code
	public pcxBufferDisplay

; Returns zero or a negative error. The picture may have fewer planes than the display, but not
; more, and must have the same bits per pixel. x is rounded down to a whole byte.
pcxBufferDisplay proc far uses ds es si di, buffer:dword, bufferSize:word, x:word, y:word, pageNumber:word
	local	result:word
	local	modeCheck:word
	local	unused:word
	local	bufferStart:word
	local	lastByte:word
	local	driverLocals[8]:byte
	local	fileLineBytes:word
	local	driverLocals2[12]:byte
	local	currentDisplay:word
	LoadData
	cmp	byte ptr pcxBdInit, 1
	je	CheckHeader
	call	InstallDrivers
CheckHeader:
	mov	ax, gxMcheck
	mov	modeCheck, ax
	lds	si, buffer
	mov	bufferStart, si
	mov	bx, bufferSize
	add	bx, bufferStart
	dec	bx
	mov	lastByte, bx
	mov	al, [si]
	cmp	al, 0Ah
	je	CheckDisplay
	mov	result, -3000
	jmp	BufferDisplayExit
CheckDisplay:
	call	gxGetDisplay
	or	ax, ax
	jge	CheckNumber
	mov	result, ax
	jmp	BufferDisplayExit
CheckNumber:
	mov	currentDisplay, ax
	cmp	ax, 28h
	jbe	FindRecord
	mov	result, -900
	jmp	short BufferDisplayExit
FindRecord:
	push	ax
	call	gxGetDispStruc
	jae	CheckMode
	mov	result, -999
	jmp	short BufferDisplayExit
CheckMode:
	mov	es, dx
	mov	di, ax
	cmp	modeCheck, 1
	jne	CheckPlanes
	cmp	byte ptr es:[di+dispNumber], 9
	je	CheckPlanes
	call	gxGetBIOSMode
	cmp	al, es:[di+dispBIOSMode]
	je	CheckPlanes
	mov	result, -7
	jmp	short BufferDisplayExit
CheckPlanes:
	mov	al, [si+pcxPlanes]
	cmp	al, es:[di+dispPlanes]
	jbe	CheckBits
	mov	result, -6
	jmp	short BufferDisplayExit
CheckBits:
	mov	al, [si+pcxBitsPerPixel]
	cmp	al, es:[di+dispBits]
	je	FindDriver
	mov	result, -6
	jmp	short BufferDisplayExit
FindDriver:
	mov	ax, [si+pcxBytesPerLine]
	mov	fileLineBytes, ax
	push	currentDisplay
	call	gxMapToKernel
	or	ax, ax
	jge	Dispatch
	mov	result, -999
	jmp	short BufferDisplayExit
Dispatch:
	mov	bx, ax
	shl	bx, 1
	push	ds
	LoadData
	add	bx, offset displayDrivers
	mov	bx, [bx]
	pop	ds
	jmp	bx
BufferDisplayExit:
	mov	ax, result
	ret
pcxBufferDisplay endp

; Fill in displayDrivers. Runs once. The name is ours.
; The drawing routines follow it. firstBank is the group of rows that top falls in, and lastColumn
; is the last byte of a line that is drawn.
left	equ	<[bp+0Ah]>
top	equ	<[bp+8]>
drawPage	equ	<[bp+6]>
drawResult	equ	<[bp-2]>
toOddRow	equ	<[bp-4]>
firstBank	equ	<[bp-6]>
bufferEnd	equ	<[bp-0Ah]>
edgeMask	equ	<[bp-0Ch]>
hasEdge	equ	<[bp-0Eh]>
lastColumn	equ	<[bp-10h]>
rowsLeft	equ	<[bp-12h]>
lineBytes	equ	<[bp-14h]>
screenRowBytes	equ	<[bp-16h]>
planeMask	equ	<[bp-18h]>
lastPlane	equ	<[bp-1Ah]>
firstPlane	equ	<[bp-1Ch]>
bank	equ	<[bp-1Eh]>
copyBytes	equ	<[bp-20h]>
displayIndex	equ	<[bp-22h]>
InstallDrivers proc far
	mov	bx, offset displayDrivers
	mov	word ptr [bx], offset DrawCga
	add	bx, 2
	mov	word ptr [bx], offset DrawCga
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawVga256
	add	bx, 2
	mov	word ptr [bx], offset DrawHercules
	add	bx, 2
	mov	word ptr [bx], offset DrawBanked
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawBanked
	add	bx, 2
	mov	word ptr [bx], offset DrawBanked
	add	bx, 2
	mov	word ptr [bx], offset DrawPlanar
	add	bx, 2
	mov	word ptr [bx], offset DrawBanked
	add	bx, 2
	mov	word ptr [bx], offset DrawBanked
	add	bx, 2
	mov	byte ptr pcxBdInit, 1
	retf
	; CGA. Even rows are in the first 8 KB of screen memory and odd rows in the second.
	; DI moves along the whole line, clipped or not, and each step to the next row takes
	; that back.
DrawCga:
	mov	ax, [si+pcxRight]
	sub	ax, [si+pcxLeft]
	inc	ax
	mov	bx, left
	add	bx, ax
	cmp	bx, es:[di+dispWidth]
	jbe	CgaFindColumns
	mov	ax, es:[di+dispWidth]
	sub	ax, left
CgaFindColumns:
	mov	bl, [si+pcxBitsPerPixel]
	xor	bh, bh
	mul	bx
	mov	bl, 8
	div	bl
	mov	cl, ah
	xor	ah, ah
	mov	lastColumn, ax
	dec	word ptr lastColumn
	mov	word ptr hasEdge, 0
	or	cl, cl
	je	CgaClipBottom
	mov	word ptr hasEdge, 1
	mov	al, 80h
	dec	cl
	sar	al, cl
	mov	edgeMask, al
	inc	word ptr lastColumn
CgaClipBottom:
	mov	ax, [si+pcxBottom]
	sub	ax, [si+pcxTop]
	inc	ax
	mov	bx, top
	add	bx, ax
	cmp	bx, es:[di+dispHeight]
	jbe	CgaStart
	mov	ax, es:[di+dispHeight]
	sub	ax, top
CgaStart:
	mov	rowsLeft, ax
	mov	bx, left
	mov	ax, top
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	xor	bx, bx
	mov	dx, top
	and	dx, 1
	mov	firstBank, dx
	mov	ax, 2000h
	sub	ax, [si+pcxBytesPerLine]
	mov	toOddRow, ax
	add	si, PCX_HEADER_SIZE
	cld
	; A byte with its top two bits set is a run. The low six bits are the count and the next
	; byte is the value. Any other byte stands for itself.
CgaNextCode:
	xor	ch, ch
	mov	cl, 1
	lodsb
	mov	ah, al
	and	ah, 0C0h
	cmp	ah, 0C0h
	jne	CgaNextByte
	mov	cl, al
	sub	cl, 0C0h
	lodsb
	or	cx, cx
	je	CgaNextCode
	; BX counts bytes in the line and CX bytes left in the run. DX is 1 on odd rows.
CgaNextByte:
	cmp	bx, lastColumn
	jb	CgaStoreWhole
	ja	CgaCheckLine
	cmp	word ptr hasEdge, 1
	jne	CgaStoreWhole
	push	ax
	; Keep the pixels that edgeMask leaves out.
	mov	ah, es:[di]
	or	ah, edgeMask
	sub	ah, edgeMask
	and	al, edgeMask
	or	al, ah
	mov	es:[di], al
	pop	ax
	jmp	short CgaCheckLine
CgaStoreWhole:
	mov	es:[di], al
CgaCheckLine:
	inc	di
	inc	bx
	cmp	bx, lineBytes
	jne	CgaRunNext
	xor	bx, bx
	dec	word ptr rowsLeft
	je	CgaSuccess
	xor	dx, 1
	cmp	dx, 1
	jne	CgaToEvenRow
	add	di, toOddRow
	jmp	short CgaRunNext
CgaToEvenRow:
	sub	di, 1FB0h
	sub	di, lineBytes
CgaRunNext:
	loop	CgaNextByte
	cmp	si, bufferEnd
	jbe	CgaGoToNextCode
	push	si
	call	gxFillBuffer
	mov	si, ax
	jae	CgaGoToNextCode
	mov	word ptr drawResult, -3
	jmp	short CgaExit
CgaGoToNextCode:
	jmp	short CgaNextCode
CgaSuccess:
	mov	word ptr drawResult, 0
CgaExit:
	mov	ax, drawResult
	LeaveDriver 0Ch
	; EGA and VGA, 16 colors or fewer. The map mask register picks the plane for each line.
	; A picture with one plane goes to all four at once. One with three leaves the fourth as
	; it was.
DrawPlanar:
	mov	ax, es:[di+dispWidth]
	mov	cl, 3
	shr	ax, cl
	mov	screenRowBytes, ax
	mov	word ptr hasEdge, 0
	mov	ax, [si+pcxRight]
	sub	ax, [si+pcxLeft]
	inc	ax
	mov	bx, left
	add	bx, ax
	dec	bx
	cmp	bx, es:[di+dispWidth]
	jb	PlanarFindColumns
	mov	ax, es:[di+dispWidth]
	sub	ax, left
	test	al, 7
	je	PlanarFindColumns
	inc	ax
	and	al, 0F8h
PlanarFindColumns:
	mov	bl, [si+pcxBitsPerPixel]
	xor	bh, bh
	mul	bx
	mov	bl, 8
	div	bl
	mov	cl, ah
	xor	ah, ah
	mov	lastColumn, ax
	dec	word ptr lastColumn
	or	cl, cl
	je	PlanarClipBottom
	mov	word ptr hasEdge, 1
	mov	al, 80h
	dec	cl
	sar	al, cl
	mov	edgeMask, al
	inc	word ptr lastColumn
PlanarClipBottom:
	mov	ax, [si+pcxBottom]
	sub	ax, [si+pcxTop]
	inc	ax
	mov	bx, top
	add	bx, ax
	cmp	bx, es:[di+dispHeight]
	jbe	PlanarStart
	mov	ax, es:[di+dispHeight]
	sub	ax, top
PlanarStart:
	mov	rowsLeft, ax
	mov	al, 5
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	byte ptr planeMask, 1
	mov	al, 2
	mov	ah, planeMask
	mov	dx, 3C4h
	out	dx, ax
	mov	word ptr firstPlane, 1
	mov	word ptr lastPlane, 8
	cmp	byte ptr [si+pcxPlanes], 3
	jne	PlanarCheckMono
	mov	word ptr lastPlane, 4
PlanarCheckMono:
	cmp	byte ptr [si+pcxPlanes], 1
	jne	PlanarAddress
	mov	word ptr firstPlane, 0Fh
	mov	word ptr lastPlane, 1
	mov	al, 2
	mov	ah, 0Fh
	mov	dx, 3C4h
	out	dx, ax
PlanarAddress:
	mov	ax, es:[di+dispPageSize]
	mov	bx, drawPage
	mul	bx
	push	ax
	mov	bx, left
	mov	ax, top
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	xor	bx, bx
	add	si, PCX_HEADER_SIZE
	cld
	; The codes work as in DrawCga.
PlanarNextCode:
	mov	cx, 1
	lodsb
	mov	ah, al
	and	ah, 0C0h
	cmp	ah, 0C0h
	jne	PlanarNextByte
	mov	cl, al
	sub	cl, 0C0h
	lodsb
	or	cx, cx
	je	PlanarNextCode
PlanarNextByte:
	cmp	bx, lastColumn
	jb	PlanarStoreWhole
	ja	PlanarCheckLine
	cmp	word ptr hasEdge, 1
	jne	PlanarStoreWhole
	push	ax
	mov	al, 8
	mov	ah, edgeMask
	mov	dx, 3CEh
	out	dx, ax
	; This read loads the old byte into the card, which keeps the pixels outside edgeMask.
	mov	al, es:[bx+di]
	pop	ax
	mov	es:[bx+di], al
	push	ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	pop	ax
	jmp	short PlanarCheckLine
PlanarStoreWhole:
	mov	es:[bx+di], al
PlanarCheckLine:
	inc	bx
	cmp	bx, lineBytes
	jne	PlanarRunNext
	xor	bx, bx
	mov	dx, lastPlane
	shl	byte ptr planeMask, 1
	cmp	planeMask, dl
	jbe	PlanarSelect
	mov	dx, firstPlane
	mov	planeMask, dl
	add	di, screenRowBytes
	dec	word ptr rowsLeft
	je	PlanarSuccess
PlanarSelect:
	push	ax
	mov	al, 2
	mov	ah, planeMask
	mov	dx, 3C4h
	out	dx, ax
	pop	ax
PlanarRunNext:
	loop	PlanarNextByte
	cmp	si, bufferEnd
	jbe	PlanarGoToNextCode
	push	si
	call	gxFillBuffer
	mov	si, ax
	jae	PlanarGoToNextCode
	mov	word ptr drawResult, -3
	jmp	short PlanarExit
PlanarGoToNextCode:
	jmp	PlanarNextCode
PlanarSuccess:
	mov	al, 2
	mov	ah, 0FFh
	mov	dx, 3C4h
	out	dx, ax
	mov	word ptr drawResult, 0
PlanarExit:
	mov	ax, drawResult
	LeaveDriver 0Ch
	; VGA, 256 colors. Each pixel is one byte.
DrawVga256:
	mov	ax, es:[di+dispWidth]
	mov	screenRowBytes, ax
	mov	ax, [si+pcxRight]
	sub	ax, [si+pcxLeft]
	inc	ax
	mov	bx, left
	add	bx, ax
	cmp	bx, es:[di+dispWidth]
	jbe	VgaClipBottom
	mov	ax, es:[di+dispWidth]
	sub	ax, left
VgaClipBottom:
	dec	ax
	mov	lastColumn, ax
	mov	ax, [si+pcxBottom]
	sub	ax, [si+pcxTop]
	inc	ax
	mov	bx, top
	add	bx, ax
	cmp	bx, es:[di+dispHeight]
	jbe	VgaStart
	mov	ax, es:[di+dispHeight]
	sub	ax, top
VgaStart:
	mov	rowsLeft, ax
	mov	bx, left
	mov	ax, top
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	xor	bx, bx
	add	si, PCX_HEADER_SIZE
	cld
VgaNextCode:
	mov	cx, 1
	lodsb
	mov	ah, al
	and	ah, 0C0h
	cmp	ah, 0C0h
	jne	VgaNextByte
	mov	cl, al
	sub	cl, 0C0h
	lodsb
	or	cx, cx
	je	VgaNextCode
VgaNextByte:
	cmp	bx, lastColumn
	ja	VgaCheckLine
	mov	es:[bx+di], al
VgaCheckLine:
	inc	bx
	cmp	bx, lineBytes
	jne	VgaRunNext
	xor	bx, bx
	add	di, screenRowBytes
	dec	word ptr rowsLeft
	je	VgaSuccess
VgaRunNext:
	loop	VgaNextByte
	cmp	si, bufferEnd
	jbe	VgaGoToNextCode
	push	si
	call	gxFillBuffer
	mov	si, ax
	jae	VgaGoToNextCode
	mov	word ptr drawResult, -3
	jmp	short VgaExit
VgaGoToNextCode:
	jmp	short VgaNextCode
VgaSuccess:
	mov	word ptr drawResult, 0
VgaExit:
	mov	ax, drawResult
	LeaveDriver 0Ch
	; Hercules. Rows are spread over four 8 KB banks.
DrawHercules:
	mov	ax, [si+pcxRight]
	sub	ax, [si+pcxLeft]
	inc	ax
	mov	bx, left
	add	bx, ax
	cmp	bx, es:[di+dispWidth]
	jbe	HercFindColumns
	mov	ax, es:[di+dispWidth]
	sub	ax, left
HercFindColumns:
	mov	bl, 8
	div	bl
	mov	cl, ah
	xor	ah, ah
	mov	lastColumn, ax
	dec	word ptr lastColumn
	mov	word ptr hasEdge, 0
	or	cl, cl
	je	HercClipBottom
	mov	word ptr hasEdge, 1
	mov	al, 80h
	dec	cl
	sar	al, cl
	mov	edgeMask, al
	inc	word ptr lastColumn
HercClipBottom:
	mov	ax, [si+pcxBottom]
	sub	ax, [si+pcxTop]
	inc	ax
	mov	rowsLeft, ax
	mov	bx, top
	add	bx, ax
	cmp	bx, es:[di+dispHeight]
	jbe	HercStart
	mov	ax, es:[di+dispHeight]
	sub	ax, top
	mov	rowsLeft, ax
HercStart:
	mov	ax, es:[di+dispPageSize]
	mov	bx, drawPage
	mul	bx
	push	ax
	mov	ax, top
	mov	bx, left
	call	dword ptr es:[di+dispPixelAddr]
	pop	ax
	add	ax, bx
	mov	di, ax
	mov	ax, top
	xor	ah, ah
	and	al, 3
	mov	firstBank, ax
	xor	bx, bx
	mov	dx, firstBank
	add	si, PCX_HEADER_SIZE
	cld
HercNextCode:
	mov	cx, 1
	lodsb
	mov	ah, al
	and	ah, 0C0h
	cmp	ah, 0C0h
	jne	HercNextByte
	mov	cl, al
	sub	cl, 0C0h
	lodsb
	or	cx, cx
	je	HercNextCode
	; Only the low byte of the column is compared. A line longer than 256 bytes starts to
	; draw again past the edge. We keep the bug to match the original.
HercNextByte:
	cmp	bl, lastColumn
	jb	HercStoreWhole
	ja	HercCheckLine
	cmp	word ptr hasEdge, 1
	jne	HercStoreWhole
	push	ax
	mov	ah, es:[bx+di]
	or	ah, edgeMask
	sub	ah, edgeMask
	and	al, edgeMask
	or	al, ah
	mov	es:[bx+di], al
	pop	ax
	jmp	short HercCheckLine
HercStoreWhole:
	mov	es:[bx+di], al
HercCheckLine:
	inc	bx
	cmp	bx, lineBytes
	jne	HercRunNext
	xor	bx, bx
	dec	word ptr rowsLeft
	je	HercSuccess
	inc	dx
	cmp	dx, 4
	jb	HercNextBank
	sub	di, 5FA6h
	xor	dx, dx
	jmp	short HercRunNext
HercNextBank:
	add	di, 2000h
HercRunNext:
	loop	HercNextByte
	cmp	si, bufferEnd
	jbe	HercGoToNextCode
	push	si
	call	gxFillBuffer
	mov	si, ax
	jae	HercGoToNextCode
	mov	word ptr drawResult, -3
	jmp	short HercExit
HercGoToNextCode:
	jmp	short HercNextCode
HercSuccess:
	mov	word ptr drawResult, 0
HercExit:
	mov	ax, drawResult
	LeaveDriver 0Ch
	; Super VGA, 256 colors. gxBumpXGA moves on to the next 64 KB of the screen.
DrawBanked:
	mov	ax, es:[di+dispWidth]
	mov	screenRowBytes, ax
	mov	ax, [si+pcxRight]
	sub	ax, [si+pcxLeft]
	inc	ax
	mov	bx, left
	add	bx, ax
	cmp	bx, es:[di+dispWidth]
	jbe	BankedClipBottom
	mov	ax, es:[di+dispWidth]
	sub	ax, left
BankedClipBottom:
	mov	copyBytes, ax
	dec	ax
	mov	lastColumn, ax
	mov	ax, [si+pcxBottom]
	sub	ax, [si+pcxTop]
	inc	ax
	mov	bx, top
	add	bx, ax
	cmp	bx, es:[di+dispHeight]
	jbe	BankedStart
	mov	ax, es:[di+dispHeight]
	sub	ax, top
BankedStart:
	mov	rowsLeft, ax
	mov	bx, left
	mov	ax, top
	call	dword ptr es:[di+dispPixelAddr]
	mov	di, bx
	mov	bank, dl
	push	word ptr displayIndex
	push	word ptr bank
	call	gxSetXGA
	xor	bx, bx
	mov	ax, copyBytes
	sub	screenRowBytes, ax
	add	si, PCX_HEADER_SIZE
	cld
BankedNextCode:
	mov	cx, 1
	lodsb
	mov	ah, al
	and	ah, 0C0h
	cmp	ah, 0C0h
	jne	BankedNextByte
	mov	cl, al
	sub	cl, 0C0h
	lodsb
	or	cx, cx
	je	BankedNextCode
BankedNextByte:
	cmp	bx, lastColumn
	ja	BankedCheckLine
	mov	es:[di], al
	inc	di
	jne	BankedCheckLine
	push	ax
	inc	byte ptr bank
	push	word ptr displayIndex
	push	word ptr bank
	call	gxBumpXGA
	pop	ax
BankedCheckLine:
	inc	bx
	cmp	bx, lineBytes
	jne	BankedRunNext
	xor	bx, bx
	add	di, screenRowBytes
	jae	BankedNextRow
	push	ax
	inc	byte ptr bank
	push	word ptr displayIndex
	push	word ptr bank
	call	gxBumpXGA
	pop	ax
BankedNextRow:
	dec	word ptr rowsLeft
	je	BankedSuccess
BankedRunNext:
	loop	BankedNextByte
	cmp	si, bufferEnd
	jbe	BankedGoToNextCode
	push	si
	call	gxFillBuffer
	mov	si, ax
	jae	BankedGoToNextCode
	mov	word ptr drawResult, -3
	jmp	short BankedExit
BankedGoToNextCode:
	jmp	short BankedNextCode
BankedSuccess:
	mov	word ptr drawResult, 0
BankedExit:
	push	word ptr displayIndex
	call	gxResetXGA
	mov	ax, drawResult
	LeaveDriver 0Ch
InstallDrivers endp
	end
