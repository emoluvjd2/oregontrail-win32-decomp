; The state shared by all of Graphics, and the choice of drawing target.
;
; Drawing goes either to the screen or to one active offscreen image, which Genus
; calls a virtual screen. grVirts has a record for each kind of image and grDisps one
; for each display.

	.model large, pascal
	include genus.inc
	.data
	public grStatus
	public grGpInit
	public grDlInit
	public grOtInit
	public grCaInit
	public grRfInit
	public grEqMask
	public grPattern
	public grDisps
	public grVirts

	db	' GX Graphics  2.01'

; The settings used by every drawing routine. The names of the fields are in genus.inc.
grStatus	dw	0, 0			; target, kind of image
	dd	0				; active image
	dw	0, 0				; page and its start
	dw	1, 0				; color, background color
	dw	1				; clipping on
	dw	0, 0				; current position
	dw	0, 0				; operation, and one spare word
	dw	0, 0, 1023, 1023		; clipping rectangle
	dw	0, 0, 1				; fill pattern, color and style
	dw	0FFFFh, 1			; line pattern and width
	dw	0, 0, 0, 0			; view origin, and its place on the screen
	dw	0, 0, 1023, 1023		; viewport
	dw	0				; world coordinates off
	dw	0, 0, 0, 0			; world rectangle
	dd	0, 0				; horizontal and vertical scale
	dw	1, 3, 1, 1, 1			; world Y grows upward, then four numbers

; Each is set to 1 when a drawing module has stored its routines in the tables below.
grGpInit	db	0
grDlInit	db	0
grOtInit	db	0
grCaInit	db	0
grRfInit	db	0

; The events the program asked for. Zero turns the event queue off.
grEqMask	dw	0

; Twelve fill patterns, eight rows of eight pixels each. The leftmost pixel is the high bit.
grPattern	db	0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh, 0FFh	; solid
	db	0FFh, 000h, 0FFh, 000h, 0FFh, 000h, 0FFh, 000h	; horizontal lines
	db	088h, 044h, 022h, 011h, 088h, 044h, 022h, 011h	; thin lines falling to the right
	db	0CCh, 066h, 033h, 099h, 0CCh, 066h, 033h, 099h	; thick lines falling to the right
	db	011h, 022h, 044h, 088h, 011h, 022h, 044h, 088h	; thin lines rising to the right
	db	033h, 066h, 0CCh, 099h, 033h, 066h, 0CCh, 099h	; thick lines rising to the right
	db	020h, 050h, 088h, 005h, 002h, 005h, 088h, 050h	; thin crossed lines
	db	030h, 078h, 0CCh, 087h, 003h, 087h, 0CCh, 078h	; thick crossed lines
	db	0FFh, 088h, 088h, 088h, 0FFh, 088h, 088h, 088h	; grid
	db	088h, 000h, 022h, 000h, 088h, 000h, 022h, 000h	; scattered dots
	db	0AAh, 055h, 0AAh, 055h, 0AAh, 055h, 0AAh, 055h	; every other pixel
	db	000h, 04Ah, 0ACh, 0A8h, 068h, 020h, 0C0h, 000h	; a small figure

; One record per display: its number, the height of a pixel as a percentage of its width,
; the bytes in a row, the line routine, a spare word and the routine that clears an area.
; The drawing modules fill in the routines.
DrawRecord macro number, aspect, rowBytes
	db	number, aspect
	dw	rowBytes
	dd	0
	dw	0
	dd	0
	endm

grDisps	label word
	DrawRecord	0, 120, 80
	DrawRecord	1, 240, 80
	DrawRecord	2, 120, 40
	DrawRecord	3, 240, 80
	DrawRecord	4, 126, 80
	DrawRecord	5, 137, 80
	DrawRecord	6, 100, 80
	DrawRecord	7, 100, 80
	DrawRecord	8, 120, 320
	DrawRecord	9, 143, 90
	DrawRecord	11, 137, 640
	DrawRecord	15, 100, 100
	DrawRecord	36, 120, 640
	DrawRecord	37, 100, 640
	DrawRecord	38, 100, 100
	DrawRecord	39, 100, 800
	DrawRecord	40, 100, 1024

; The same for offscreen images with 1, 2, 4 and 8 bits per pixel. The row size varies.
grVirts	label word
	DrawRecord	0, 100, 0
	DrawRecord	1, 100, 0
	DrawRecord	2, 100, 0
	DrawRecord	3, 100, 0

	.code
	public grGetActiveVirtual
	public grGetDispStruc
	public grGetVersion
	public grGetVirtual
	public grSetActiveVirtual
	public grSetVirtual

; Return the address of a display's record in DX:AX. The number is an entry in grDisps
; from 0 to 16. While drawing goes to an image, the number is ignored and the record for
; that kind of image is returned. A bad number returns -6 with the carry flag set.
grGetDispStruc proc far uses ds es si di, displayIndex:word
	local	result:word
	LoadData
	mov	ax, displayIndex
	cmp	ax, 0
	jb	BadDisplay
	cmp	ax, 10h
	jbe	DisplayInRange
BadDisplay:
	mov	result, -6
	stc
	jmp	short GetDispStrucExit
DisplayInRange:
	mov	si, offset grStatus
	cmp	word ptr [si+grsTarget], 1
	jne	UseDisplays
	mov	ax, [si+grsKind]
	mov	displayIndex, ax
	mov	si, offset grVirts
	jmp	short FindRecord
UseDisplays:
	mov	si, offset grDisps
FindRecord:
	mov	dx, DEVICE_SIZE
	mul	dx
	add	si, ax
	mov	ax, si
	mov	dx, ds
	mov	result, ax
	clc
GetDispStrucExit:
	mov	ax, result
	ret
grGetDispStruc endp

; Return the version of the library, 2.1. The version text in the data says 2.01.
grGetVersion proc far uses ds es si di, major:dword, minor:dword
	local	result:word
	LoadData
	les	di, major
	mov	word ptr es:[di], 2
	les	di, minor
	mov	word ptr es:[di], 1
	mov	result, 0
	mov	ax, result
	ret
grGetVersion endp

; Return the address of the active image header. It is zero if none was set.
grGetActiveVirtual proc far uses ds es si di, imageOut:dword
	local	result:word
	LoadData
	mov	si, offset grStatus
	les	di, imageOut
	mov	ax, [si+grsImage]
	mov	es:[di], ax
	mov	ax, [si+grsImage+2]
	mov	es:[di+2], ax
	mov	result, 0
	mov	ax, result
	ret
grGetActiveVirtual endp

; Choose the image that grSetVirtual(1) will draw into. Returns -28 if the header does not
; have the image signature. This does not redirect drawing by itself.
grSetActiveVirtual proc far uses ds es si di, image:dword
	local	result:word
	LoadData
	mov	ax, @data
	mov	es, ax
	mov	di, offset grStatus
	lds	si, image
	cmp	word ptr [si+imgSignature], IMAGE_SIGNATURE
	je	FindImageKind
	mov	result, -28
	jmp	short SetActiveVirtualExit
FindImageKind:
	; Planes times bits is 1, 2, 4 or 8. Turn that into 0, 1, 2 or 3.
	mov	al, [si+imgPlanes]
	mov	bl, [si+imgBitsPerPixel]
	mul	bl
	cmp	ax, 2
	jbe	StoreImage
	shr	ax, 1
	cmp	ax, 4
	je	StoreImage
	inc	ax
StoreImage:
	dec	ax
	mov	es:[di+grsKind], ax
	mov	ax, ds
	mov	es:[di+grsImage+2], ax
	mov	es:[di+grsImage], si
	mov	result, 0
SetActiveVirtualExit:
	mov	ax, result
	ret
grSetActiveVirtual endp

; Return 1 if drawing goes to the active image and 0 if it goes to the screen.
grGetVirtual proc far uses ds es si di
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, [si+grsTarget]
	mov	result, ax
	mov	ax, result
	ret
grGetVirtual endp

; Send drawing to the active image (1) or to the screen (0). The image signature is checked
; in both cases, so switching to the screen before an image was chosen does take effect but
; returns -28. A value above 1 is stored as given and acts like the screen.
grSetVirtual proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	mov	ax, enabled
	cmp	ax, 1
	je	CheckImage
	mov	word ptr [si+grsTarget], 0
	mov	result, 0
CheckImage:
	les	di, dword ptr [si+grsImage]
	cmp	word ptr es:[di+imgSignature], IMAGE_SIGNATURE
	je	StoreTarget
	mov	result, -28
	jmp	short SetVirtualExit
StoreTarget:
	mov	[si+grsTarget], ax
	mov	result, 0
SetVirtualExit:
	mov	ax, result
	ret
grSetVirtual endp
	end
