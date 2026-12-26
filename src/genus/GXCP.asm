; Convert colors between display types.
;
; New in 2.02. These routines used to share a module with the ones that convert
; whole images, so every program carried both. Colors are red, green and blue
; levels from 0 to 63. The closest match has the smallest sum of squared differences.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	.data

; A VGA color level runs from 0 to 63. EGA has four levels per primary color.
; levelOf turns the first into the second.
levelOf	db	21 dup (0), 21 dup (1), 21 dup (2), 3
; Four spare runs, not used by the code in this module.
REPT_ROW macro
	local	n
n	=	0
	rept	21
	db	n
n	=	n + 1
	endm
	endm
	REPT_ROW
	REPT_ROW
	REPT_ROW
	db	0

; Red, green and blue levels for the older display types.
monoPalette	db	0, 1
cgaPalette	db	0, 0, 0,  0, 42, 0,  42, 0, 0,  42, 21, 0
cgaLow		db	0, 42, 0,  42, 0, 0,  42, 21, 0
cgaBright	db	21, 63, 21,  63, 21, 21,  63, 63, 21
cgaLowWhite	db	0, 42, 42,  42, 0, 42,  42, 42, 42
cgaBrightWhite	db	21, 63, 63,  63, 21, 63,  63, 63, 63

; The standard 16 colors. Brown replaces dark yellow.
Standard16 macro
	db	0, 0, 0,  0, 0, 42,  0, 42, 0,  0, 42, 42
	db	42, 0, 0,  42, 0, 42,  42, 21, 0,  42, 42, 42
	db	21, 21, 21,  21, 21, 63,  21, 63, 21,  21, 63, 63
	db	63, 21, 21,  63, 21, 63,  63, 63, 21,  63, 63, 63
	endm
palette16 label byte
	Standard16

; The default VGA palette. Sixteen standard colors, sixteen grays, then nine
; color wheels at three brightnesses and three strengths. Each wheel steps from
; blue through red and green back to blue, using five levels from low to high.
Gray macro level
	db	level, level, level
	endm
ColorWheel macro low, a, b, c, high
	db	low, low, high,  a, low, high,  b, low, high,  c, low, high
	db	high, low, high,  high, low, c,  high, low, b,  high, low, a
	db	high, low, low,  high, a, low,  high, b, low,  high, c, low
	db	high, high, low,  c, high, low,  b, high, low,  a, high, low
	db	low, high, low,  low, high, a,  low, high, b,  low, high, c
	db	low, high, high,  low, c, high,  low, b, high,  low, a, high
	endm
palette256 label byte
	Standard16
	irp	level, <0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63>
	Gray	level
	endm
	ColorWheel 0, 16, 31, 47, 63
	ColorWheel 31, 39, 47, 55, 63
	ColorWheel 45, 49, 54, 58, 63
	ColorWheel 0, 7, 14, 21, 28
	ColorWheel 14, 17, 21, 24, 28
	ColorWheel 20, 22, 24, 26, 28
	ColorWheel 0, 4, 8, 12, 16
	ColorWheel 8, 10, 12, 14, 16
	ColorWheel 11, 12, 13, 15, 16
	db	24 dup (0)

; Every combination of the four EGA levels, red changing fastest.
levels64 label byte
n	=	0
	rept	64
	db	(n and 3) * 21, ((n shr 2) and 3) * 21, (n shr 4) * 21
n	=	n + 1
	endm

; The same 64 colors in EGA register order. Bits 2, 1 and 0 add 42 to red,
; green and blue. Bits 5, 4 and 3 add 21.
ega64 label byte
n	=	0
	rept	64
	db	((n shr 2) and 1) * 42 + ((n shr 5) and 1) * 21
	db	((n shr 1) and 1) * 42 + ((n shr 4) and 1) * 21
	db	(n and 1) * 42 + ((n shr 3) and 1) * 21
n	=	n + 1
	endm

; Closest matches. gxSetConvertPalette recalculates these for a new palette.
monoTo16	db	0, 15
monoTo256	db	0, 15
map16 label byte
n	=	0
	rept	16
	db	n
n	=	n + 1
	endm
egaTo256 label byte
	db	0, 1, 2, 3, 4, 5, 116, 7, 176, 32, 123, 53, 109, 35, 26, 80
	db	192, 125, 48, 51, 6, 26, 45, 96, 123, 55, 49, 52, 159, 57, 71, 100
	db	184, 107, 117, 26, 40, 37, 43, 88, 107, 33, 167, 79, 39, 36, 65, 84
	db	115, 152, 47, 73, 41, 63, 44, 92, 8, 9, 10, 11, 12, 13, 14, 15
levelsTo16 label byte
	db	0, 0, 4, 4, 0, 6, 6, 6, 2, 2, 6, 6, 2, 10, 10, 14
	db	0, 8, 4, 12, 8, 8, 6, 12, 2, 8, 7, 12, 10, 10, 10, 14
	db	1, 1, 5, 5, 1, 8, 5, 12, 3, 3, 7, 7, 3, 10, 7, 14
	db	1, 9, 5, 13, 9, 9, 9, 13, 3, 9, 7, 13, 11, 11, 11, 15
map256 label byte
n	=	0
	rept	256
	db	n
n	=	n + 1
	endm

; Filled in by gxConvertSrcPalette.
grays16		db	16 dup (0)
egaColors	db	16 dup (0)
grays256	db	256 dup (0)


	.code
	public gxGetConvertPalette
	public gxFindClosestColor
	public CgaToRGB
	public gxConvertSrcPalette
	public gxSetConvertPalette

; Search the palette at DS:SI for the color in CL, DH and DL. CH is the number of
; entries, or zero for 256. The result goes in AL. Ties keep the first match.
FindNearest proc near
	push	di
	push	bx
	mov	di, -1
	xor	bx, bx
CompareColor:
	push	bx
	lodsb
	sub	al, cl
	imul	al
	mov	bx, ax
	lodsb
	sub	al, dh
	imul	al
	add	bx, ax
	lodsb
	sub	al, dl
	imul	al
	add	ax, bx
	pop	bx
	jne	CompareBest
	mov	bl, bh
	jmp	short NearestExit
CompareBest:
	cmp	ax, di
	jae	NextColor
	mov	bl, bh
	mov	di, ax
NextColor:
	inc	bh
	cmpb	bh, ch
	jne	CompareColor
NearestExit:
	mov	al, bl
	pop	bx
	pop	di
	ret
FindNearest endp

; Find a color in the current 16-color (type 4) or 256-color (type 5) palette.
gxFindClosestRGB proc far uses ds es si di, paletteType:word, red:word, green:word, blue:word
	local	result:word
	LoadData
	mov	cl, byte ptr red
	mov	dh, byte ptr green
	mov	dl, byte ptr blue
	and	cl, 3Fh
	and	dx, 3F3Fh
	mov	ax, paletteType
	cmp	ax, 4
	je	Search16
	cmp	ax, 5
	je	Search256
	mov	result, -9
	jmp	short Finish
Search16:
	mov	ch, 10h
	mov	si, offset palette16
	call	FindNearest
	jmp	short Found
Search256:
	xor	ch, ch
	mov	si, offset palette256
	call	FindNearest
Found:
	xor	ah, ah
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxFindClosestRGB endp

; Find the 16-color match for an EGA color number.
gxFindClosestColor proc far uses ds es si di, egaColor:word
	local	result:word
	LoadData
	mov	ax, egaColor
	and	al, 3Fh
	mov	ah, 24h
	and	ah, al
	mov	bh, 12h
	and	bh, al
	mov	ch, 9
	and	ch, al
	xor	cl, cl
	or	ah, ah
	je	RedDone
	mov	cl, 15h
	cmp	ah, 20h
	je	RedDone
	mov	cl, 2Ah
	cmp	ah, 4
	je	RedDone
	mov	cl, 3Fh
RedDone:
	xor	dh, dh
	or	bh, bh
	je	GreenDone
	mov	dh, 15h
GreenHigh::
	cmp	bh, 10h
	je	GreenDone
	mov	dh, 2Ah
	cmp	bh, 2
	je	GreenDone
	mov	dh, 3Fh
GreenDone:
	xor	dl, dl
	or	ch, ch
	je	Search
	mov	dl, 15h
	cmp	ch, 8
	je	Search
	mov	dl, 2Ah
	cmp	ch, 1
	je	Search
	mov	dl, 3Fh
Search:
	mov	ch, 10h
	mov	si, offset palette16
	call	FindNearest
	xor	ah, ah
	mov	result, ax
	mov	ax, result
	ret
gxFindClosestColor endp

; Expand a CGA palette header into four colors. The name is ours.
CgaToRGB proc far uses ds es si di, source:dword, target:dword
	local	result:word
	LoadData
	lds	si, source
	les	di, target
	lodsb
	xor	ah, ah
	mov	bx, ax
	shl	bx, 1
	add	bx, ax
	LoadData
	mov	si, offset palette16
	add	si, bx
	mov	cx, 3
	rep movsb
	lds	si, source
	mov	bl, [si+1]
	and	bl, 3
	LoadData
	mov	si, offset cgaLow
	cmp	bl, 0
	je	CopyThree
	mov	si, offset cgaBright
	cmp	bl, 1
	je	CopyThree
	mov	si, offset cgaLowWhite
	cmp	bl, 2
	je	CopyThree
	mov	si, offset cgaBrightWhite
CopyThree:
	mov	cx, offset ds:[9]
	rep movsb
	mov	result, 0
	mov	ax, result
	ret
CgaToRGB endp

; Expand a two-color palette. The first color is black.
MonoToRGB proc far uses ds es si di, source:dword, target:dword
	local	result:word
	LoadData
	lds	si, source
	les	di, target
	xor	al, al
	mov	cx, 3
	rep stosb
	lodsb
	xor	ah, ah
	mov	bx, ax
	shl	bx, 1
	add	bx, ax
	LoadData
	mov	si, offset palette16
	add	si, bx
	mov	cx, 3
	rep movsb
	mov	result, 0
	mov	ax, result
	ret
MonoToRGB endp

; Turn EGA color numbers into levels, 16 at most.
EgaToRGB proc far uses ds es si di, count:word, source:dword, target:dword
	local	result:word
	LoadData
	lds	si, source
	les	di, target
	mov	cx, count
	or	cx, cx
	jne	LimitCount
	mov	result, -10
	jmp	short Finish
LimitCount:
	cmp	cx, 10h
	jbe	NextEntry
	mov	cx, 10h
NextEntry:
	lodsb
	mov	dh, 24h
	and	dh, al
	mov	dl, 12h
	and	dl, al
	mov	ah, 9
	and	ah, al
	xor	al, al
	or	dh, dh
	je	StoreRed
	mov	al, 15h
	cmp	dh, 20h
	je	StoreRed
	mov	al, 2Ah
	cmp	dh, 4
	je	StoreRed
	mov	al, 3Fh
StoreRed:
	stosb
	xor	al, al
	or	dl, dl
	je	StoreGreen
	mov	al, 15h
	cmp	dl, 10h
	je	StoreGreen
	mov	al, 2Ah
	cmp	dl, 2
	je	StoreGreen
	mov	al, 3Fh
StoreGreen:
	stosb
	xor	al, al
	or	ah, ah
	je	StoreBlue
	mov	al, 15h
	cmp	ah, 8
	je	StoreBlue
	mov	al, 2Ah
	cmp	ah, 1
	je	StoreBlue
	mov	al, 3Fh
StoreBlue:
	stosb
	loop	NextEntry
	mov	result, 0
Finish:
	mov	ax, result
	ret
EgaToRGB endp

; Choose the background and the closest of the four fixed CGA palettes.
RGBToCga proc far uses ds es si di, count:word, source:dword, target:dword
	local	result:word
	local	difference:word
	local	bestDifference:word
	local	choice:word
	LoadData
	lds	si, source
	cmp	count, 0
	jne	FindBackground
	mov	result, -10
	jmp	Finish
FindBackground:
	mov	ax, 4
	push	ax
	lodsb
	push	ax
	lodsb
	push	ax
	lodsb
	push	ax
	call	gxFindClosestRGB
	mov	choice, ax
	dec	count
	jne	LimitCount
	jmp	Success
LimitCount:
	xor	cx, cx
	cmp	count, 3
	jbe	TryPalette
	mov	count, 3
TryPalette:
	mov	ax, @data
	mov	es, ax
	mov	di, offset cgaLow
	cmp	cx, 0
	je	ComparePalette
	mov	di, offset cgaBright
	cmp	cx, 1
	je	ComparePalette
	mov	di, offset cgaLowWhite
	cmp	cx, 2
	je	ComparePalette
	mov	di, offset cgaBrightWhite
ComparePalette:
	push	ds
	push	si
	push	cx
	xor	bx, bx
	mov	bestDifference, -1
AddDifference:
	mov	ax, bx
	shl	ax, 1
	add	ax, bx
	add	di, ax
	mov	cl, es:[di]
	mov	dh, es:[di+1]
	mov	dl, es:[di+2]
	lodsb
	sub	al, cl
	imul	al
	mov	difference, ax
	lodsb
	sub	al, dh
	imul	al
	add	difference, ax
	lodsb
	sub	al, dl
	imul	al
	add	difference, ax
	inc	bx
	cmp	bx, count
	jb	AddDifference
	pop	cx
	pop	si
	pop	ds
	mov	ax, difference
	cmp	bestDifference, ax
	jb	NextPalette
	mov	bestDifference, ax
	mov	byte ptr choice+1, cl
	or	ax, ax
	je	Finish
NextPalette:
	inc	cx
	cmp	cx, 4
	jb	TryPalette
	les	di, target
	mov	ax, choice
	stosw
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
RGBToCga endp

; Find the match for the second color.
RGBToMono proc far uses ds es si di, source:dword, target:dword
	local	result:word
	LoadData
	lds	si, source
	add	si, 3
	les	di, target
	mov	ax, 4
	push	ax
	lodsb
	push	ax
	lodsb
	push	ax
	lodsb
	push	ax
	call	gxFindClosestRGB
	stosb
	mov	result, 0
	mov	ax, result
	ret
RGBToMono endp

; Turn levels into EGA color numbers, 16 at most.
RGBToEga proc far uses ds es si di, count:word, source:dword, target:dword
	local	result:word
	local	bothBits:byte
	local	highBit:byte
	local	lowBit:byte
	local	noBits:byte
	LoadData
	mov	noBits, 0
	mov	lowBit, 8
	mov	highBit, 1
	mov	bothBits, 9
	lds	si, source
	les	di, target
	mov	cx, count
	xor	bx, bx
	or	cx, cx
	jne	LimitCount
	mov	result, -10
	jmp	short Finish
LimitCount:
	cmp	cx, 10h
	jbe	NextEntry
	mov	cx, 10h
NextEntry:
	lodsb
	mov	bl, al
	lodsb
	mov	dh, al
	lodsb
	mov	dl, al
	push	ds
	push	si
	LoadData
	mov	si, offset levelOf
	mov	al, [bx+si]
	mov	bl, dh
	mov	dh, [bx+si]
	mov	bl, dl
	mov	dl, [bx+si]
	xor	si, si
	mov	bl, al
	mov	si, bx
	mov	al, noBits[si]
	shl	al, 1
	shl	al, 1
	mov	bl, dh
	mov	si, bx
	mov	dh, noBits[si]
	shl	dh, 1
	mov	bl, dl
	mov	si, bx
	mov	dl, noBits[si]
	or	al, dh
	or	al, dl
	pop	si
	pop	ds
	stosb
	loop	NextEntry
	mov	result, 0
Finish:
	mov	ax, result
	ret
RGBToEga endp

; Brightness is 30% red, 59% green and 11% blue. Dark results become black.
RGBToGray proc far uses ds es si di, count:word, source:dword, threshold:word, target:dword
	local	result:word
	LoadData
	lds	si, source
	les	di, target
	mov	dh, 1Eh
	mov	dl, 3Bh
	mov	ch, 0Bh
NextEntry:
	lodsb
	mul	dh
	mov	bx, ax
	lodsb
	mul	dl
	add	bx, ax
	lodsb
	mul	ch
	add	ax, bx
	mov	bl, 64h
	div	bl
	mov	bh, 31h
	sub	bh, ah
	adc	al, 0
	cmp	al, byte ptr threshold
	jbe	MakeBlack
	cmp	al, 15h
	jne	StoreGray
MakeBlack:
	xor	al, al
StoreGray:
	stosb
	dec	count
	jne	NextEntry
	mov	result, 0
	mov	ax, result
	ret
RGBToGray endp

; Prepare the tables for drawing one image in the colors of another. The byte at
; 74h in each image header gives its color format.
gxConvertSrcPalette proc far uses ds es si di, sourceImage:dword, sourcePalette:dword, targetImage:dword
	local	result:word
	local	expanded[48]:byte
	LoadData
	lds	si, sourceImage
	les	di, targetImage
	mov	ah, [si+imgColorFormat]
	mov	al, es:[di+imgColorFormat]
	cmp	ax, 200h
	jne	Check16To16
	mov	bx, [si+imgPaletteType]
	lds	si, sourcePalette
	mov	ax, @data
	mov	es, ax
	mov	di, offset grays16
	cmp	bx, 3
	jne	Gray16
	mov	cx, 10h
EgaGray:
	lodsb
	cmp	al, 2
	jbe	EgaBlack
	cmp	al, 38h
	jne	StoreEgaGray
EgaBlack:
	xor	al, al
StoreEgaGray:
	stosb
	loop	EgaGray
	jmp	Success
Gray16:
	mov	ax, 10h
	push	ax
	push	ds
	push	si
	mov	ax, 2
	push	ax
	push	es
	push	di
	call	RGBToGray
	jmp	Success
Check16To16:
	cmp	ax, 202h
	jne	Check16To256
	mov	bx, [si+imgPaletteType]
	lds	si, sourcePalette
	mov	ax, ss
	mov	es, ax
	lea	di, expanded
	cmp	bx, 3
	jne	CopyPalette16
	mov	ax, 10h
	push	ax
	push	ds
	push	si
	push	es
	push	di
	call	EgaToRGB
	jmp	short Match16
CopyPalette16:
	mov	cx, 18h
	rep movsw
Match16:
	LoadData
	lea	di, expanded
	xor	bx, bx
Match16Entry:
	mov	si, offset palette16
	mov	ch, 10h
	mov	cl, es:[di]
	mov	dh, es:[di+1]
	mov	dl, es:[di+2]
	call	FindNearest
	mov	si, offset map16
	mov	[bx+si], al
	add	di, 3
	inc	bx
	cmp	bx, 10h
	jb	Match16Entry
	jmp	Success
Check16To256:
	cmp	ax, 203h
	jne	Check256To2
	mov	bx, [si+imgPaletteType]
	lds	si, sourcePalette
	mov	ax, @data
	mov	es, ax
	mov	di, offset egaColors
	cmp	bx, 3
	jne	Colors16
	mov	cx, 10h
	rep movsb
	jmp	short Success
Colors16:
	mov	ax, 10h
	push	ax
	push	ds
	push	si
	push	es
	push	di
	call	RGBToEga
	jmp	short Success
Check256To2:
	cmp	ax, 300h
	jne	Check256To256
	lds	si, sourcePalette
	mov	ax, @data
	mov	es, ax
	mov	di, offset grays256
	mov	ax, 100h
	push	ax
	push	ds
	push	si
	mov	ax, 8
	push	ax
	push	es
	push	di
	call	RGBToGray
	jmp	short Success
Check256To256:
	cmp	ax, 303h
	jne	Success
	LoadData
	les	di, sourcePalette
	xor	bx, bx
Match256Entry:
	mov	si, offset palette256
	xor	ch, ch
	mov	cl, es:[di]
	mov	dh, es:[di+1]
	mov	dl, es:[di+2]
	call	FindNearest
	mov	si, offset map256
	mov	[bx+si], al
	add	di, 3
	inc	bx
	cmp	bx, 100h
	jb	Match256Entry
Success:
	mov	result, 0
	mov	ax, result
	ret
gxConvertSrcPalette endp

; Load a palette of the given type and recalculate its closest matches.
gxSetConvertPalette proc far uses ds es si di, paletteType:word, palette:dword
	local	result:word
	LoadData
	mov	ax, @data
	mov	es, ax
	lds	si, palette
	mov	ax, paletteType
	cmp	ax, 0
	jne	CheckCga
	jmp	short LoadMono
CheckCga:
	cmp	ax, 1
	jne	CheckMono
	push	ds
	push	si
	push	es
	mov	di, offset cgaPalette
	push	di
	call	CgaToRGB
	jmp	Success
CheckMono:
	cmp	ax, 2
	jne	CheckEga
LoadMono:
	mov	di, offset monoPalette
	movsw
	jmp	Success
CheckEga:
	cmp	ax, 3
	jne	Check16
	mov	di, offset palette16
	mov	ax, 10h
	push	ax
	push	ds
	push	si
	push	es
	push	di
	call	EgaToRGB
	jmp	short Match16
Check16:
	cmp	ax, 4
	jne	Check256
	mov	di, offset palette16
	mov	cx, 18h
	rep movsw
Match16:
	LoadData
	mov	di, offset levels64
	xor	bx, bx
Match16Entry:
	mov	si, offset palette16
	mov	ch, 10h
	mov	cl, es:[di]
	mov	dh, es:[di+1]
	mov	dl, es:[di+2]
	call	FindNearest
	mov	si, offset levelsTo16
	mov	[bx+si], al
	add	di, 3
	inc	bx
	cmp	bx, 40h
	jb	Match16Entry
	mov	di, offset monoTo16
	xor	bx, bx
MatchMono16:
	mov	si, offset palette16
	mov	ch, 10h
	mov	cl, bh
	mov	dh, bh
	mov	dl, bh
	call	FindNearest
	mov	es:[di], al
	add	bh, 3Fh
	inc	bl
	inc	di
	cmp	bl, 2
	jb	MatchMono16
	jmp	short Success
Check256:
	cmp	ax, 5
	jne	BadType
	mov	di, offset palette256
	mov	cx, 180h
	rep movsw
	LoadData
	mov	di, offset ega64
	xor	bx, bx
Match256Entry:
	mov	si, offset palette256
	xor	ch, ch
	mov	cl, es:[di]
	mov	dh, es:[di+1]
	mov	dl, es:[di+2]
	call	FindNearest
	mov	si, offset egaTo256
	mov	[bx+si], al
	add	di, 3
	inc	bx
	cmp	bx, 40h
	jb	Match256Entry
	mov	di, offset monoTo256
	xor	bx, bx
MatchMono256:
	mov	si, offset palette256
	xor	ch, ch
	mov	cl, bh
	mov	dh, bh
	mov	dl, bh
	call	FindNearest
	mov	es:[di], al
	add	bh, 3Fh
	inc	bl
	inc	di
	cmp	bl, 2
	jb	MatchMono256
Success:
	mov	result, 0
	jmp	short Finish
BadType:
	mov	result, -9
Finish:
	mov	ax, result
	ret
gxSetConvertPalette endp

; Return the current palette in the format of the given type.
gxGetConvertPalette proc far uses ds es si di, paletteType:word, palette:dword
	local	result:word
	local	unused:dword
	LoadData
	les	di, palette
	mov	ax, paletteType
	cmp	ax, 0
	jne	CheckCga
	jmp	short CopyMono
CheckCga:
	cmp	ax, 1
	jne	CheckMono
	mov	ax, 4
	push	ax
	push	ds
	mov	si, offset cgaPalette
	push	si
	push	es
	push	di
	call	RGBToCga
	jmp	short Success
CheckMono:
	cmp	ax, 2
	jne	CheckEga
CopyMono:
	mov	si, offset monoPalette
	movsw
	jmp	short Success
CheckEga:
	cmp	ax, 3
	jne	Check16
	mov	si, offset palette16
	mov	ax, 10h
	push	ax
	push	ds
	push	si
	push	es
	push	di
	call	RGBToEga
	mov	byte ptr es:[di+10h], 0
	jmp	short Success
Check16:
	cmp	ax, 4
	jne	Check256
	mov	si, offset palette16
	mov	cx, 18h
	rep movsw
	jmp	short Success
Check256:
	cmp	ax, 5
	jne	BadType
	mov	si, offset palette256
	mov	cx, 180h
	rep movsw
Success:
	mov	result, 0
	jmp	short Finish
BadType:
	mov	result, -9
Finish:
	mov	ax, result
	ret
gxGetConvertPalette endp
	end
