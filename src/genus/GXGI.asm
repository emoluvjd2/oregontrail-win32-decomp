; Copy part of the screen into an image.
;
; The screen rectangle can start at any pixel. Its left edge is moved to a byte boundary
; in the image. gxGetImage works out the sizes and jumps to the routine for the display.

	.model large, pascal
	include genus.inc
	extrn gxBumpXGA:far
	extrn gxGetBIOSMode:far
	extrn gxGetDisplay:far
	extrn gxGetDispStruc:far
	extrn gxMapVirtual:far
	extrn gxResetXGA:far
	extrn gxSetXGA:far
	.data
	extrn gxGIInit:word
	extrn gxMcheck:word

	.code
	public gxGetImage

; Copy screen rectangle x1,y1 to x2,y2 to the top left of an image in conventional
; memory. The image must have the same pixel format as the screen. Anything that does
; not fit in the image is left out. Returns 0 or an error. A rectangle that starts
; outside the screen, even above or to the left of it, copies nothing and still returns
; 0.
gxGetImage proc far uses ds es si di, header:dword, x1:word, y1:word, x2:word, y2:word, pageNumber:word
	local	result:word
	local	modeCheck:word
	local	rowsLeft:dword
	local	rowBytes:word
	local	screenRowBytes:word
	local	sourceSkip[16]:byte
	local	targetSkip:word
	local	currentDisplay[6]:byte
	LoadData
	cmp	byte ptr gxGIInit, 1
	je	MapImage
	call	InstallDrivers
MapImage:
	mov	ax, gxMcheck
	mov	modeCheck, ax
	les	di, header
	push	es
	push	di
	xor	ax, ax
	push	ax
	push	ax
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	CheckDisplay
	mov	result, ax
	jmp	GetImageExit
CheckDisplay:
	call	gxGetDisplay
	or	ax, ax
	jge	FindRecord
	mov	result, ax
	jmp	GetImageExit
FindRecord:
	mov	word ptr currentDisplay, ax
	push	ax
	call	gxGetDispStruc
	jae	CheckMode
	mov	result, -999
	jmp	GetImageExit
CheckMode:
	mov	ds, dx
	mov	si, ax
	cmp	modeCheck, 1
	jne	CheckPlanes
	cmp	byte ptr [si+dispNumber], 9
	je	CheckPlanes
	call	gxGetBIOSMode
	cmp	al, [si+dispBIOSMode]
	je	CheckPlanes
	mov	result, -7
	jmp	GetImageExit
CheckPlanes:
	mov	al, [si+dispPlanes]
	cmp	al, es:[di+imgPlanes]
	je	CheckBits
	mov	result, -6
	jmp	GetImageExit
CheckBits:
	mov	al, [si+dispBits]
	cmp	al, es:[di+imgBitsPerPixel]
	je	CheckLeft
	mov	result, -6
	jmp	GetImageExit
CheckLeft:
	mov	ax, [si+dispWidth]
	cmp	x1, ax
	jb	ClipRight
	mov	result, 0
	jmp	GetImageExit
ClipRight:
	cmp	x2, ax
	jb	FindWidth
	dec	ax
	mov	x2, ax
FindWidth:
	mov	ax, es:[di+imgRowBytes]
	mov	rowBytes, ax
	mov	ax, x2
	sub	ax, x1
	inc	ax
	or	ax, ax
	jg	LimitWidth
	mov	result, -27
	jmp	short GetImageExit
LimitWidth:
	cmp	ax, es:[di+imgWidth]
	jge	CheckTop
	xor	bx, bx
	mov	bl, [si+dispBits]
	mul	bx
	mov	bx, 8
	div	bx
	or	dx, dx
	je	StoreRowBytes
	inc	ax
StoreRowBytes:
	mov	rowBytes, ax
CheckTop:
	mov	ax, [si+dispHeight]
	cmp	y1, ax
	jb	ClipBottom
	mov	result, 0
	jmp	short GetImageExit
ClipBottom:
	cmp	y2, ax
	jb	FindHeight
	dec	ax
	mov	y2, ax
FindHeight:
	mov	ax, es:[di+imgHeight]
	mov	word ptr rowsLeft, ax
	mov	ax, y2
	sub	ax, y1
	inc	ax
	or	ax, ax
	jg	LimitHeight
	mov	result, -27
	jmp	short GetImageExit
LimitHeight:
	cmp	ax, es:[di+imgHeight]
	jge	Dispatch
	mov	word ptr rowsLeft, ax
Dispatch:
	mov	ax, [si+dispRowBytes]
	mov	screenRowBytes, ax
	sub	ax, rowBytes
	mov	word ptr sourceSkip, ax
	mov	ax, es:[di+imgStride]
	sub	ax, rowBytes
	mov	targetSkip, ax
	cld
	jmp	word ptr [si+dispGetImage]
GetImageExit:
	mov	ax, result
	ret
gxGetImage endp

; Store the routine for each entry in modeRecords. Runs once. The routines themselves
; follow. They are reached from gxGetImage by a jump, so BP still points at its
; variables. These are names for the ones they use. The name of this routine is ours.
screenX	equ	<[bp+0Eh]>
screenY	equ	<[bp+0Ch]>
screenPage	equ	<[bp+6]>
status	equ	<[bp-2]>
rowStep	equ	<[bp-4]>
bankRow	equ	<[bp-6]>
rowCount	equ	<[bp-8]>
copyBytes	equ	<[bp-0Ah]>
screenStride	equ	<[bp-0Ch]>
planes	equ	<[bp-10h]>
bank	equ	<[bp-14h]>
screenSkip	equ	<[bp-1Ch]>
imageSkip	equ	<[bp-1Eh]>
bitShift	equ	<[bp-20h]>
bankLastFit	equ	<[bp-22h]>
displayNumber	equ	<[bp-24h]>

InstallDrivers proc far
	xor	ax, ax
	push	ax
	call	gxGetDispStruc
	mov	bx, ax
	mov	word ptr [bx+dispGetImage], offset GetCga
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetCga
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetVga256
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetHercules
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetPlanar
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	word ptr [bx+dispGetImage], offset GetBanked
	add	bx, DISPLAY_SIZE
	mov	byte ptr gxGIInit, 1
	retf
	; CGA. Even rows are in the first 8 KB of screen memory and odd rows in the second, so
	; rowStep switches between 2000h and -1FB0h. Each byte is made from two screen bytes,
	; rotated until the wanted pixels line up.
GetCga:
	mov	ax, screenX
	mov	cl, [si+dispBits]
	dec	cl
	shl	ax, cl
	and	al, 7
	mov	bitShift, al
	push	es
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr [si+dispPixelAddr]
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	pop	es
	mov	bx, 2000h
	mov	ax, screenY
	test	ax, 1
	je	CgaStart
	; DX is not used after this.
	add	dx, bx
	mov	bx, 0E050h
CgaStart:
	mov	rowStep, bx
	mov	cl, bitShift
	les	di, dword ptr es:[di+imgPixels]
CgaRow:
	push	si
	mov	bx, copyBytes
CgaByte:
	lodsw
	dec	si
	rol	ax, cl
	stosb
	dec	bx
	jne	CgaByte
	add	di, imageSkip
	pop	si
	add	si, rowStep
	xor	word ptr rowStep, 0C050h
	dec	word ptr rowCount
	jne	CgaRow
	mov	word ptr status, 0
	mov	ax, status
	LeaveDriver 0Eh
	; EGA and VGA, 16 colors or fewer. Read one plane at a time. The image keeps the planes
	; of a row one after another. CH is the current plane.
GetPlanar:
	mov	al, 5
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 4
	mov	ah, 0
	mov	dx, 3CEh
	out	dx, ax
	mov	al, 8
	mov	ah, 0FFh
	mov	dx, 3CEh
	out	dx, ax
	mov	ax, screenX
	and	al, 7
	mov	bitShift, al
	push	es
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr [si+dispPixelAddr]
	mov	ax, [si+dispPageSize]
	mov	dx, screenPage
	mul	dx
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	add	ax, bx
	mov	si, ax
	pop	es
	mov	al, es:[di+imgPlanes]
	mov	planes, al
	xor	ch, ch
	mov	cl, bitShift
	les	di, dword ptr es:[di+imgPixels]
PlanarRow:
	mov	bx, copyBytes
	push	si
PlanarByte:
	lodsw
	dec	si
	rol	ax, cl
	stosb
	dec	bx
	jne	PlanarByte
	add	di, imageSkip
	pop	si
	inc	ch
	cmp	ch, planes
	jb	PlanarSelect
	xor	ch, ch
	add	si, screenStride
	dec	word ptr rowCount
	jne	PlanarSelect
	jmp	short PlanarDone
PlanarSelect:
	mov	al, 4
	mov	ah, ch
	mov	dx, 3CEh
	out	dx, ax
	jmp	short PlanarRow
PlanarDone:
	mov	word ptr status, 0
	mov	ax, status
	LeaveDriver 0Eh
	; VGA, 256 colors. Each pixel is one byte.
GetVga256:
	push	es
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr [si+dispPixelAddr]
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	pop	es
	mov	cx, copyBytes
	les	di, dword ptr es:[di+imgPixels]
VgaRow:
	push	cx
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
	pop	cx
	add	si, screenSkip
	add	di, imageSkip
	dec	word ptr rowCount
	jne	VgaRow
	mov	word ptr status, 0
	mov	ax, status
	LeaveDriver 0Eh
	; Hercules. Rows are spread over four 8 KB banks.
GetHercules:
	mov	ax, screenX
	and	al, 7
	mov	bitShift, al
	push	es
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr [si+dispPixelAddr]
	mov	ax, [si+dispPageSize]
	mov	dx, screenPage
	mul	dx
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	add	ax, bx
	mov	si, ax
	pop	es
	mov	ax, screenY
	and	al, 3
	mov	byte ptr bankRow, 4
	sub	bankRow, al
	mov	cl, bitShift
	les	di, dword ptr es:[di+imgPixels]
HercRow:
	mov	bx, copyBytes
	push	si
HercByte:
	lodsw
	dec	si
	rol	ax, cl
	stosb
	dec	bx
	jne	HercByte
	add	di, imageSkip
	pop	si
	add	si, 2000h
	dec	byte ptr bankRow
	jne	HercNextRow
	sub	si, 7FA6h
	mov	byte ptr bankRow, 4
HercNextRow:
	dec	word ptr rowCount
	jne	HercRow
	mov	word ptr status, 0
	mov	ax, status
	LeaveDriver 0Eh
	; Super VGA, 256 colors. gxBumpXGA moves on to the next 64 KB of the screen.
GetBanked:
	push	es
	mov	bx, screenX
	mov	ax, screenY
	call	dword ptr [si+dispPixelAddr]
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	mov	bank, dl
	push	word ptr displayNumber
	push	word ptr bank
	call	gxSetXGA
	pop	es
	mov	ax, copyBytes
	not	ax
	mov	bankLastFit, ax
	les	di, dword ptr es:[di+imgPixels]
BankedRow:
	mov	cx, copyBytes
	cmp	si, bankLastFit
	jbe	BankedFast
	; This row crosses into the next bank, so copy one byte at a time and watch for the end.
BankedByte:
	movsb
	or	si, si
	jne	BankedNextByte
	inc	byte ptr bank
	push	word ptr displayNumber
	push	word ptr bank
	call	gxBumpXGA
BankedNextByte:
	loop	BankedByte
	jmp	short BankedRowDone
BankedFast:
	shr	cx, 1
	rep movsw
	rcl	cx, 1
	rep movsb
BankedRowDone:
	add	di, imageSkip
	add	si, screenSkip
	jae	BankedNextRow
	inc	byte ptr bank
	push	word ptr displayNumber
	push	word ptr bank
	call	gxBumpXGA
BankedNextRow:
	dec	word ptr rowCount
	je	BankedDone
	jmp	short BankedRow
BankedDone:
	mov	word ptr status, 0
	push	word ptr displayNumber
	call	gxResetXGA
	mov	ax, status
	LeaveDriver 0Eh
InstallDrivers endp
	end
