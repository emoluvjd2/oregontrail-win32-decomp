; Read, write and check the header of a PCX picture in memory.

	.model large, pascal
	include genus.inc

	.code
	public pcxGetBufferHeader
	public pcxGetBufferType
	public pcxSetBufferHeader
	public pcxVerifyBuffer

; Return zero if the first byte is 0Ah, the mark of a PCX file, or -3000 if not.
pcxVerifyBuffer proc far uses ds es si di, buffer:dword
	local	result:word
	LoadData
	lds	si, buffer
	cmp	byte ptr [si], 0Ah
	je	BufferIsPcx
	mov	result, -3000
	jmp	short VerifyBufferExit
BufferIsPcx:
	mov	result, 0
VerifyBufferExit:
	mov	ax, result
	ret
pcxVerifyBuffer endp

; Copy the 128-byte header out of the buffer.
pcxGetBufferHeader proc far uses ds es si di, buffer:dword, header:dword
	local	result:word
	LoadData
	mov	ax, word ptr buffer+2
	push	ax
	mov	ax, word ptr buffer
	push	ax
	call	pcxVerifyBuffer
	or	ax, ax
	je	CopyFromBuffer
	mov	result, -3000
	jmp	short GetBufferHeaderExit
CopyFromBuffer:
	lds	si, buffer
	les	di, header
	mov	cx, PCX_HEADER_SIZE
	rep movsb
	mov	result, 0
GetBufferHeaderExit:
	mov	ax, result
	ret
pcxGetBufferHeader endp

; Copy a header into the buffer. Only the new header is checked.
pcxSetBufferHeader proc far uses ds es si di, buffer:dword, header:dword
	local	result:word
	LoadData
	mov	ax, word ptr header+2
	push	ax
	mov	ax, word ptr header
	push	ax
	call	pcxVerifyBuffer
	or	ax, ax
	je	CopyToBuffer
	mov	result, -3000
	jmp	short SetBufferHeaderExit
CopyToBuffer:
	lds	si, header
	les	di, buffer
	mov	cx, PCX_HEADER_SIZE
	rep movsb
	mov	result, 0
SetBufferHeaderExit:
	mov	ax, result
	ret
pcxSetBufferHeader endp

; Return the number of the display that suits the picture, or -6 if there is none. The screen
; size is looked up three times: in the DPI fields, in the screen size fields and last from the
; bounds of the picture. The first size that matches a display wins.
pcxGetBufferType proc far uses ds es si di, buffer:dword
	local	result:word
	LoadData
	les	di, buffer
	cmp	byte ptr es:[di], 0Ah
	je	ReadFormat
	mov	result, -3000
	jmp	GetBufferTypeExit
ReadFormat:
	xor	cx, cx
	mov	dl, es:[di+pcxBitsPerPixel]
	mov	dh, es:[di+pcxPlanes]
	; Three planes need a 16-color display, the same as four.
	cmp	dh, 3
	jne	NextSize
	inc	dh
NextSize:
	inc	cx
	cmp	cx, 1
	je	UseDpi
	cmp	cx, 2
	je	UseScreenSize
	cmp	cx, 3
	je	UseBounds
	jmp	UnknownType
UseDpi:
	mov	ax, es:[di+pcxHorizontalDpi]
	mov	bx, es:[di+pcxVerticalDpi]
	jmp	short CheckFormat
UseScreenSize:
	mov	ax, es:[di+pcxScreenWidth]
	mov	bx, es:[di+pcxScreenHeight]
	jmp	short CheckFormat
UseBounds:
	mov	ax, es:[di+pcxRight]
	sub	ax, es:[di+pcxLeft]
	inc	ax
	mov	bx, es:[di+pcxBottom]
	sub	bx, es:[di+pcxTop]
	inc	bx
CheckFormat:
	cmp	dh, 4
	je	Planar
	cmp	dh, 1
	je	SinglePlane
	jmp	UnknownType
	; Four planes of one bit: 16 colors.
Planar:
	cmp	dl, 1
	je	PlanarWidth
	jmp	UnknownType
PlanarWidth:
	cmp	ax, 140h
	je	Planar320
	cmp	ax, 280h
	je	Planar640
	cmp	ax, 320h
	je	Planar800
	jmp	short NextSize
Planar320:
	cmp	bx, 0C8h
	je	PlanarIs320x200
	jmp	short NextSize
PlanarIs320x200:
	mov	ax, 2
	jmp	TypeFound
Planar640:
	cmp	bx, 0C8h
	je	PlanarIs640x200
	cmp	bx, 15Eh
	je	PlanarIs640x350
	cmp	bx, 1E0h
	je	PlanarIs640x480
	jmp	NextSize
PlanarIs640x200:
	mov	ax, 3
	jmp	TypeFound
PlanarIs640x350:
	mov	ax, 5
	jmp	TypeFound
PlanarIs640x480:
	mov	ax, 7
	jmp	TypeFound
Planar800:
	cmp	bx, 258h
	je	PlanarIs800x600
	jmp	NextSize
PlanarIs800x600:
	mov	ax, 26h
	jmp	TypeFound
SinglePlane:
	cmp	dl, 1
	je	Mono
	cmp	dl, 2
	je	FourColor
	cmp	dl, 8
	je	Packed
	jmp	UnknownType
	; One plane of one bit: 2 colors.
Mono:
	cmp	ax, 280h
	je	Mono640
	cmp	ax, 2D0h
	je	Mono720
	cmp	ax, 320h
	je	Mono800
	jmp	NextSize
Mono640:
	cmp	bx, 0C8h
	je	MonoIs640x200
	cmp	bx, 15Eh
	je	MonoIs640x350
	cmp	bx, 1E0h
	je	MonoIs640x480
	jmp	NextSize
MonoIs640x200:
	mov	ax, 1
	jmp	TypeFound
MonoIs640x350:
	mov	ax, 4
	jmp	TypeFound
MonoIs640x480:
	mov	ax, 6
	jmp	TypeFound
Mono720:
	cmp	bx, 15Ch
	je	MonoIs720x348
	jmp	NextSize
MonoIs720x348:
	mov	ax, 9
	jmp	TypeFound
Mono800:
	cmp	bx, 258h
	je	MonoIs800x600
	jmp	NextSize
MonoIs800x600:
	mov	ax, 0Fh
	jmp	short TypeFound
	; One plane of two bits: CGA.
FourColor:
	cmp	ax, 140h
	je	FourColor320
	jmp	NextSize
FourColor320:
	cmp	bx, 0C8h
	je	FourColorIs320x200
	jmp	NextSize
FourColorIs320x200:
	mov	ax, 0
	jmp	short TypeFound
	; One plane of eight bits: 256 colors. The Super VGA sizes return the VESA numbers,
	; except that 640 by 350 returns the Tseng display 0Bh.
Packed:
	cmp	ax, 140h
	je	Packed320
	cmp	ax, 280h
	je	Packed640
	cmp	ax, 320h
	je	Packed800
	cmp	ax, 400h
	je	Packed1024
	jmp	NextSize
Packed320:
	cmp	bx, 0C8h
	je	PackedIs320x200
	jmp	NextSize
PackedIs320x200:
	mov	ax, 8
	jmp	short TypeFound
Packed640:
	cmp	bx, 15Eh
	je	PackedIs640x350
	cmp	bx, 190h
	je	PackedIs640x400
	cmp	bx, 1E0h
	je	PackedIs640x480
	jmp	NextSize
PackedIs640x350:
	mov	ax, 0Bh
	jmp	short TypeFound
PackedIs640x400:
	mov	ax, 24h
	jmp	short TypeFound
PackedIs640x480:
	mov	ax, 25h
	jmp	short TypeFound
Packed800:
	cmp	bx, 258h
	je	PackedIs800x600
	jmp	NextSize
PackedIs800x600:
	mov	ax, 27h
	jmp	short TypeFound
Packed1024:
	cmp	bx, 300h
	je	PackedIs1024x768
	jmp	NextSize
PackedIs1024x768:
	mov	ax, 28h
TypeFound:
	mov	result, ax
	jmp	short GetBufferTypeExit
UnknownType:
	mov	result, -6
GetBufferTypeExit:
	mov	ax, result
	ret
pcxGetBufferType endp
	end
