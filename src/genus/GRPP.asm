; Set a single pixel on any display or offscreen image.
;
; Each routine is named after the BIOS number of a video mode, and similar modes share one. HGC
; is Hercules, a T marks Trident modes, whose numbers clash with others, and V marks offscreen
; images. The Super VGA routines select the 64 KB bank themselves. Operation 0 replaces, 1 is
; AND, 2 is OR and 3 is XOR.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn grClipP:far
	extrn grWorldLocalX:far
	extrn grWorldLocalY:far
	extrn gxMapVirtual:far
	extrn gxPixelAddr04:far
	extrn gxPixelAddr06:far
	extrn gxPixelAddr0D:far
	extrn gxPixelAddr10:far
	extrn gxPixelAddr13:far
	extrn gxPixelAddr29:far
	extrn gxPixelAddr2D:far
	extrn gxPixelAddr30:far
	extrn gxPixelAddr38:far
	extrn gxPixelAddrHGC:far
	.data
	extrn grStatus:word
	extrn gxChipSet:word
	extrn gxDisp:word
	extrn gxWinGran:word

; The routine for each display number. The tables hold far addresses, but only the offset is
; used, because every routine is in this module.
	public grPPDJTbl
grPPDJTbl label word
	dd	grPutPixel04	; 0, CGA 320x200x4
	dd	grPutPixel06	; 1, CGA 640x200x2
	dd	grPutPixel0d	; 2, EGA 320x200x16
	dd	grPutPixel10	; 3, EGA 640x200x16
	dd	grPutPixel10	; 4, EGA 640x350x2
	dd	grPutPixel10	; 5, EGA 640x350x16
	dd	grPutPixel11	; 6, VGA 640x480x2
	dd	grPutPixel10	; 7, VGA 640x480x16
	dd	grPutPixel13	; 8, VGA 320x200x256
	dd	grPutPixelHGC	; 9, Hercules 720x348x2
	dd	grPutPixel29	; 10, Tseng 800x600x16
	dd	grPutPixel2d	; 11, Tseng 640x350x256
	dd	grPutPixel2d	; 12, Tseng 640x480x256
	dd	grPutPixel30	; 13, Tseng 800x600x256
	dd	grPutPixel29	; 14, Paradise 800x600x16
	dd	grPutPixel29	; 15, Paradise 800x600x2
	dd	grPutPixel5f	; 16, Paradise 640x400x256
	dd	grPutPixel5f	; 17, Paradise 640x480x256
	dd	grPutPixel29	; 18, Video7 800x600x16
	dd	grPutPixel67	; 19, Video7 640x400x256
	dd	grPutPixel67	; 20, Video7 640x480x256
	dd	grPutPixel69	; 21, Video7 800x600x256
	dd	grPutPixel29	; 22, ATI 800x600x16
	dd	grPutPixel62	; 23, ATI 640x400x256
	dd	grPutPixel62	; 24, ATI 640x480x256
	dd	grPutPixel63	; 25, ATI 800x600x256
	dd	grPutPixel38	; 26, Tseng 1024x768x256
	dd	grPutPixel5c	; 27, Paradise 800x600x256
	dd	grPutPixel60	; 28, Paradise 1024x768x256
	dd	grPutPixel6a	; 29, Video7 1024x768x256
	dd	grPutPixel64	; 30, ATI 1024x768x256
	dd	grPutPixel29	; 31, Trident 800x600x16
	dd	grPutPixelT5c	; 32, Trident 640x400x256
	dd	grPutPixelT5c	; 33, Trident 640x480x256
	dd	grPutPixelT5e	; 34, Trident 800x600x256
	dd	grPutPixelT62	; 35, Trident 1024x768x256
	dd	grPutPixel100	; 36, VESA 640x400x256
	dd	grPutPixel100	; 37, VESA 640x480x256
	dd	grPutPixel29	; 38, VESA 800x600x16
	dd	grPutPixel103	; 39, VESA 800x600x256
	dd	grPutPixel105	; 40, VESA 1024x768x256

; The routine for each kind of offscreen image.
	public grPPVJTbl
grPPVJTbl label word
	dd	grPutPixelV2
	dd	grPutPixelV4
	dd	grPutPixelV16
	dd	grPutPixelV256

	.code
	public grPutPixel
	public grPutPixel04
	public grPutPixel06
	public grPutPixel0d
	public grPutPixel10
	public grPutPixel100
	public grPutPixel103
	public grPutPixel105
	public grPutPixel11
	public grPutPixel13
	public grPutPixel29
	public grPutPixel2d
	public grPutPixel30
	public grPutPixel38
	public grPutPixel5c
	public grPutPixel5f
	public grPutPixel60
	public grPutPixel62
	public grPutPixel63
	public grPutPixel64
	public grPutPixel67
	public grPutPixel69
	public grPutPixel6a
	public grPutPixelHGC
	public grPutPixelT5c
	public grPutPixelT5e
	public grPutPixelT62
	public grPutPixelV16
	public grPutPixelV2
	public grPutPixelV256
	public grPutPixelV4

; Set one pixel on the screen or in the active offscreen image. World coordinates and the origin
; are applied first. Returns zero or a negative error. If clipping rejects the pixel, the return
; value is whatever was on the stack.
grPutPixel proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	cmp	word ptr [si+grsWorld], 1
	jne	AddOrigin
	push	x
	call	grWorldLocalX
	mov	x, ax
	push	y
	call	grWorldLocalY
	mov	y, ax
AddOrigin:
	mov	ax, [si+grsScreenX]
	mov	bx, ax
	or	bx, [si+grsScreenY]
	je	ClipPixel
	mov	bx, [si+grsScreenY]
	add	x, ax
	add	y, bx
ClipPixel:
	mov	ax, x
	mov	bx, y
	cmp	word ptr [si+grsClipping], 1
	jne	ChooseTable
	call	grClipP
	jb	PutPixelExit
ChooseTable:
	mov	si, offset grStatus
	cmp	word ptr [si+grsTarget], 1
	jne	UseDisplay
	mov	dx, [si+grsKind]
	mov	si, offset grPPVJTbl
	jmp	short CallRoutine
UseDisplay:
	mov	si, offset grPPDJTbl
	mov	dx, gxDisp
	cmp	dx, 28h
	jbe	CallRoutine
	mov	result, -6
	jmp	short PutPixelExit
CallRoutine:
	push	ax
	push	bx
	push	color
	shl	dx, 1
	shl	dx, 1
	add	si, dx
	push	cs
	call	word ptr [si]
	mov	result, ax
PutPixelExit:
	mov	ax, result
	ret
grPutPixel endp

; CGA, 320 by 200 in 4 colors.
grPutPixel04 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr04
	mov	al, byte ptr color
	and	al, 3
	shl	ax, cl
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode04Replace
	cmp	dl, 3
	je	Mode04Xor
	cmp	dl, 1
	je	Mode04And
	or	es:[bx], al
	jmp	short Mode04Done
Mode04And:
	not	ah
	or	al, ah
	and	es:[bx], al
	jmp	short Mode04Done
Mode04Xor:
	xor	es:[bx], al
	jmp	short Mode04Done
Mode04Replace:
	not	ah
	and	es:[bx], ah
	or	es:[bx], al
Mode04Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel04 endp

; CGA, 640 by 200 in 2 colors. Here and in the other 2-color routines, a color of zero leaves
; the pixel alone for OR and XOR, and a color of one does for AND.
grPutPixel06 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr06
	mov	al, byte ptr color
	and	al, 1
	shl	ax, cl
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode06Replace
	cmp	dl, 3
	je	Mode06Xor
	cmp	dl, 1
	je	Mode06And
	test	al, al
	je	Mode06Done
	or	es:[bx], al
	jmp	short Mode06Done
Mode06And:
	test	al, al
	jne	Mode06Done
	not	ah
	and	es:[bx], ah
	jmp	short Mode06Done
Mode06Xor:
	test	al, al
	je	Mode06Done
	xor	es:[bx], al
	jmp	short Mode06Done
Mode06Replace:
	not	ah
	and	es:[bx], ah
	or	es:[bx], al
Mode06Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel06 endp

; Hercules, 720 by 348 in 2 colors.
grPutPixelHGC proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddrHGC
	mov	al, byte ptr color
	and	al, 1
	shl	ax, cl
	mov	si, offset grStatus
	add	bx, [si+grsPageStart]
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	HercReplace
	cmp	dl, 3
	je	HercXor
	cmp	dl, 1
	je	HercAnd
	test	al, al
	je	HercDone
	or	es:[bx], al
	jmp	short HercDone
HercAnd:
	test	al, al
	jne	HercDone
	not	ah
	and	es:[bx], ah
	jmp	short HercDone
HercXor:
	test	al, al
	je	HercDone
	xor	es:[bx], al
	jmp	short HercDone
HercReplace:
	not	ah
	and	es:[bx], ah
	or	es:[bx], al
HercDone:
	mov	result, 0
	mov	ax, result
	ret
grPutPixelHGC endp

; EGA, 320 by 200 in 16 colors. The bit mask register picks the pixel, and
; write mode 2 spreads the color over the planes. The byte read first loads the old pixels into
; the card. The function register does the operation.
grPutPixel0d proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr0D
	shl	ah, cl
	mov	dx, 3CEh
	mov	al, 8
	out	dx, ax
	mov	ax, 205h
	out	dx, ax
	mov	si, offset grStatus
	add	bx, [si+grsPageStart]
	mov	ah, [si+grsOperation]
	mov	cl, 3
	shl	ah, cl
	mov	al, 3
	out	dx, ax
	mov	al, es:[bx]
	mov	al, byte ptr color
	mov	es:[bx], al
	mov	ax, 0FF08h
	out	dx, ax
	mov	ax, 5
	out	dx, ax
	mov	ax, 3
	out	dx, ax
	mov	result, 0
	mov	ax, result
	ret
grPutPixel0d endp

; EGA and VGA, 640 pixels wide in 16 colors, and the 2-color EGA mode. See grPutPixel0d.
grPutPixel10 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr10
	shl	ah, cl
	mov	dx, 3CEh
	mov	al, 8
	out	dx, ax
	mov	ax, 205h
	out	dx, ax
	mov	si, offset grStatus
	add	bx, [si+grsPageStart]
	mov	ah, [si+grsOperation]
	mov	cl, 3
	shl	ah, cl
	mov	al, 3
	out	dx, ax
	mov	ah, byte ptr color
	mov	al, es:[bx]
	mov	es:[bx], ah
	mov	ax, 0FF08h
	out	dx, ax
	mov	ax, 5
	out	dx, ax
	mov	ax, 3
	out	dx, ax
	mov	result, 0
	mov	ax, result
	ret
grPutPixel10 endp

; VGA, 640 by 480 in 2 colors.
grPutPixel11 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr10
	mov	al, byte ptr color
	and	al, 1
	shl	ax, cl
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode11Replace
	cmp	dl, 3
	je	Mode11Xor
	cmp	dl, 1
	je	Mode11And
	test	al, al
	je	Mode11Done
	or	es:[bx], al
	jmp	short Mode11Done
Mode11And:
	test	al, al
	jne	Mode11Done
	not	ah
	and	es:[bx], ah
	jmp	short Mode11Done
Mode11Xor:
	test	al, al
	je	Mode11Done
	xor	es:[bx], al
	jmp	short Mode11Done
Mode11Replace:
	not	ah
	and	es:[bx], ah
	or	es:[bx], al
Mode11Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel11 endp

; VGA, 320 by 200 in 256 colors.
grPutPixel13 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr13
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode13Replace
	cmp	dl, 3
	je	Mode13Xor
	cmp	dl, 1
	je	Mode13And
	or	es:[bx], al
	jmp	short Mode13Done
Mode13And:
	and	es:[bx], al
	jmp	short Mode13Done
Mode13Xor:
	xor	es:[bx], al
	jmp	short Mode13Done
Mode13Replace:
	mov	es:[bx], al
Mode13Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel13 endp

; Super VGA, 800 by 600 in 16 colors, all cards. See grPutPixel0d. There is only one page.
grPutPixel29 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr29
	shl	ah, cl
	mov	dx, 3CEh
	mov	al, 8
	out	dx, ax
	mov	ax, 205h
	out	dx, ax
	mov	si, offset grStatus
	mov	ah, [si+grsOperation]
	mov	cl, 3
	shl	ah, cl
	mov	al, 3
	out	dx, ax
	mov	al, es:[bx]
	mov	al, byte ptr color
	mov	es:[bx], al
	mov	ax, 0FF08h
	out	dx, ax
	mov	ax, 5
	out	dx, ax
	mov	ax, 3
	out	dx, ax
	mov	result, 0
	mov	ax, result
	ret
grPutPixel29 endp

; Tseng, 640 pixels wide in 256 colors. The bank register differs
; between the two Tseng chips. gxChipSet is 1 for the ET3000.
grPutPixel2d proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr2D
	cmp	gxChipSet, 1
	jne	Mode2dEt4000
	mov	al, dl
	mov	ah, al
	shl	ah, 1
	shl	ah, 1
	shl	ah, 1
	or	al, ah
	or	al, 40h
	mov	dx, 3CDh
	out	dx, al
	jmp	short Mode2dDraw
	; The first two writes unlock the bank register of the ET4000. It has one half for writing
	; and one for reading.
Mode2dEt4000:
	mov	al, dl
	mov	ah, al
	mov	dx, 3BFh
	mov	al, 3
	out	dx, al
	mov	dl, 0D8h
	mov	al, 0A0h
	out	dx, al
	and	ah, 0Fh
	mov	al, ah
	shl	al, 1
	shl	al, 1
	shl	al, 1
	shl	al, 1
	or	al, ah
	mov	dl, 0CDh
	out	dx, al
Mode2dDraw:
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode2dReplace
	cmp	dl, 3
	je	Mode2dXor
	cmp	dl, 1
	je	Mode2dAnd
	or	es:[bx], al
	jmp	short Mode2dDone
Mode2dAnd:
	and	es:[bx], al
	jmp	short Mode2dDone
Mode2dXor:
	xor	es:[bx], al
	jmp	short Mode2dDone
Mode2dReplace:
	mov	es:[bx], al
Mode2dDone:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel2d endp

; Tseng, 800 pixels wide in 256 colors.
grPutPixel30 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr30
	cmp	gxChipSet, 1
	jne	Mode30Et4000
	mov	al, dl
	mov	ah, al
	shl	ah, 1
	shl	ah, 1
	shl	ah, 1
	or	al, ah
	or	al, 40h
	mov	dx, 3CDh
	out	dx, al
	jmp	short Mode30Draw
Mode30Et4000:
	mov	al, dl
	mov	ah, al
	mov	dx, 3BFh
	mov	al, 3
	out	dx, al
	mov	dl, 0D8h
	mov	al, 0A0h
	out	dx, al
	and	ah, 0Fh
	mov	al, ah
	shl	al, 1
	shl	al, 1
	shl	al, 1
	shl	al, 1
	or	al, ah
	mov	dl, 0CDh
	out	dx, al
Mode30Draw:
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode30Replace
	cmp	dl, 3
	je	Mode30Xor
	cmp	dl, 1
	je	Mode30And
	or	es:[bx], al
	jmp	short Mode30Done
Mode30And:
	and	es:[bx], al
	jmp	short Mode30Done
Mode30Xor:
	xor	es:[bx], al
	jmp	short Mode30Done
Mode30Replace:
	mov	es:[bx], al
Mode30Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel30 endp

; Paradise, 640 pixels wide in 256 colors.
; Banks are 64 KB, but the card counts in 4 KB steps.
grPutPixel5f proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	al, 0Fh
	mov	ah, 5
	mov	dx, 3CEh
	out	dx, ax
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr2D
	push	cx
	mov	ch, dl
	mov	cl, 4
	shl	ch, cl
	mov	al, 9
	mov	ah, ch
	mov	dx, 3CEh
	out	dx, ax
	pop	cx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode5fReplace
	cmp	dl, 3
	je	Mode5fXor
	cmp	dl, 1
	je	Mode5fAnd
	or	es:[bx], al
	jmp	short Mode5fDone
Mode5fAnd:
	and	es:[bx], al
	jmp	short Mode5fDone
Mode5fXor:
	xor	es:[bx], al
	jmp	short Mode5fDone
Mode5fReplace:
	mov	es:[bx], al
Mode5fDone:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel5f endp

; Video7, 640 pixels wide in 256 colors.
; The bank number is spread over three registers.
grPutPixel67 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	al, 6
	mov	ah, 0EAh
	mov	dx, 3C4h
	out	dx, ax
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr2D
	push	bx
	mov	bh, dl
	mov	bl, bh
	and	bl, 1
	mov	al, 0F9h
	mov	ah, bl
	mov	dx, 3C4h
	out	dx, ax
	mov	bl, bh
	and	bl, 2
	shl	bl, 1
	shl	bl, 1
	shl	bl, 1
	shl	bl, 1
	mov	dx, 3CCh
	in	al, dx
	and	al, 0DFh
	or	bl, al
	mov	al, bl
	mov	dx, 3C2h
	out	dx, al
	mov	al, 0F6h
	mov	dx, 3C4h
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0F0h
	and	bh, 0Ch
	mov	bl, bh
	shr	bl, 1
	shr	bl, 1
	or	al, bh
	or	al, bl
	out	dx, al
	pop	bx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode67Replace
	cmp	dl, 3
	je	Mode67Xor
	cmp	dl, 1
	je	Mode67And
	or	es:[bx], al
	jmp	short Mode67Done
Mode67And:
	and	es:[bx], al
	jmp	short Mode67Done
Mode67Xor:
	xor	es:[bx], al
	jmp	short Mode67Done
Mode67Replace:
	mov	es:[bx], al
Mode67Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel67 endp

; Video7, 800 pixels wide in 256 colors.
grPutPixel69 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	al, 6
	mov	ah, 0EAh
	mov	dx, 3C4h
	out	dx, ax
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr30
	push	bx
	mov	bh, dl
	mov	bl, bh
	and	bl, 1
	mov	al, 0F9h
	mov	ah, bl
	mov	dx, 3C4h
	out	dx, ax
	mov	bl, bh
	and	bl, 2
	shl	bl, 1
	shl	bl, 1
	shl	bl, 1
	shl	bl, 1
	mov	dx, 3CCh
	in	al, dx
	and	al, 0DFh
	or	bl, al
	mov	al, bl
	mov	dx, 3C2h
	out	dx, al
	mov	al, 0F6h
	mov	dx, 3C4h
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0F0h
	and	bh, 0Ch
	mov	bl, bh
	shr	bl, 1
	shr	bl, 1
	or	al, bh
	or	al, bl
	out	dx, al
	pop	bx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode69Replace
	cmp	dl, 3
	je	Mode69Xor
	cmp	dl, 1
	je	Mode69And
	or	es:[bx], al
	jmp	short Mode69Done
Mode69And:
	and	es:[bx], al
	jmp	short Mode69Done
Mode69Xor:
	xor	es:[bx], al
	jmp	short Mode69Done
Mode69Replace:
	mov	es:[bx], al
Mode69Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel69 endp

; ATI, 640 pixels wide in 256 colors. The bank goes in bits 1 to 4 of extended register 0B2h.
; Interrupts are off so that nothing else selects another register in between.
grPutPixel62 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr2D
	push	cx
	mov	ch, dl
	cli
	mov	dx, 1CEh
	mov	al, 0B2h
	out	dx, al
	inc	dl
	in	al, dx
	mov	ah, al
	and	ah, 0E1h
	shl	ch, 1
	or	ah, ch
	dec	dl
	mov	al, 0B2h
	out	dx, ax
	sti
	pop	cx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode62Replace
	cmp	dl, 3
	je	Mode62Xor
	cmp	dl, 1
	je	Mode62And
	or	es:[bx], al
	jmp	short Mode62Done
Mode62And:
	and	es:[bx], al
	jmp	short Mode62Done
Mode62Xor:
	xor	es:[bx], al
	jmp	short Mode62Done
Mode62Replace:
	mov	es:[bx], al
Mode62Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel62 endp

; ATI, 800 pixels wide in 256 colors.
grPutPixel63 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr30
	push	cx
	mov	ch, dl
	cli
	mov	dx, 1CEh
	mov	al, 0B2h
	out	dx, al
	inc	dl
	in	al, dx
	mov	ah, al
	and	ah, 0E1h
	shl	ch, 1
	or	ah, ch
	dec	dl
	mov	al, 0B2h
	out	dx, ax
	sti
	pop	cx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode63Replace
	cmp	dl, 3
	je	Mode63Xor
	cmp	dl, 1
	je	Mode63And
	or	es:[bx], al
	jmp	short Mode63Done
Mode63And:
	and	es:[bx], al
	jmp	short Mode63Done
Mode63Xor:
	xor	es:[bx], al
	jmp	short Mode63Done
Mode63Replace:
	mov	es:[bx], al
Mode63Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel63 endp

; Tseng ET4000, 1024 pixels wide in 256 colors.
grPutPixel38 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr38
	mov	al, dl
	mov	ah, al
	mov	dx, 3BFh
	mov	al, 3
	out	dx, al
	mov	dl, 0D8h
	mov	al, 0A0h
	out	dx, al
	and	ah, 0Fh
	mov	al, ah
	shl	al, 1
	shl	al, 1
	shl	al, 1
	shl	al, 1
	or	al, ah
	mov	dl, 0CDh
	out	dx, al
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode38Replace
	cmp	dl, 3
	je	Mode38Xor
	cmp	dl, 1
	je	Mode38And
	or	es:[bx], al
	jmp	short Mode38Done
Mode38And:
	and	es:[bx], al
	jmp	short Mode38Done
Mode38Xor:
	xor	es:[bx], al
	jmp	short Mode38Done
Mode38Replace:
	mov	es:[bx], al
Mode38Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel38 endp

; Paradise, 800 pixels wide in 256 colors.
grPutPixel5c proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	al, 0Fh
	mov	ah, 5
	mov	dx, 3CEh
	out	dx, ax
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr30
	push	cx
	mov	ch, dl
	mov	cl, 4
	shl	ch, cl
	mov	al, 9
	mov	ah, ch
	mov	dx, 3CEh
	out	dx, ax
	pop	cx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode5cReplace
	cmp	dl, 3
	je	Mode5cXor
	cmp	dl, 1
	je	Mode5cAnd
	or	es:[bx], al
	jmp	short Mode5cDone
Mode5cAnd:
	and	es:[bx], al
	jmp	short Mode5cDone
Mode5cXor:
	xor	es:[bx], al
	jmp	short Mode5cDone
Mode5cReplace:
	mov	es:[bx], al
Mode5cDone:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel5c endp

; Paradise, 1024 pixels wide in 256 colors.
grPutPixel60 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	al, 0Fh
	mov	ah, 5
	mov	dx, 3CEh
	out	dx, ax
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr38
	push	cx
	mov	ch, dl
	mov	cl, 4
	shl	ch, cl
	mov	al, 9
	mov	ah, ch
	mov	dx, 3CEh
	out	dx, ax
	pop	cx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode60Replace
	cmp	dl, 3
	je	Mode60Xor
	cmp	dl, 1
	je	Mode60And
	or	es:[bx], al
	jmp	short Mode60Done
Mode60And:
	and	es:[bx], al
	jmp	short Mode60Done
Mode60Xor:
	xor	es:[bx], al
	jmp	short Mode60Done
Mode60Replace:
	mov	es:[bx], al
Mode60Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel60 endp

; Video7, 1024 pixels wide in 256 colors.
grPutPixel6a proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	al, 6
	mov	ah, 0EAh
	mov	dx, 3C4h
	out	dx, ax
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr38
	push	bx
	mov	bh, dl
	mov	bl, bh
	and	bl, 1
	mov	al, 0F9h
	mov	ah, bl
	mov	dx, 3C4h
	out	dx, ax
	mov	bl, bh
	and	bl, 2
	shl	bl, 1
	shl	bl, 1
	shl	bl, 1
	shl	bl, 1
	mov	dx, 3CCh
	in	al, dx
	and	al, 0DFh
	or	bl, al
	mov	al, bl
	mov	dx, 3C2h
	out	dx, al
	mov	al, 0F6h
	mov	dx, 3C4h
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0F0h
	and	bh, 0Ch
	mov	bl, bh
	shr	bl, 1
	shr	bl, 1
	or	al, bh
	or	al, bl
	out	dx, al
	pop	bx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode6aReplace
	cmp	dl, 3
	je	Mode6aXor
	cmp	dl, 1
	je	Mode6aAnd
	or	es:[bx], al
	jmp	short Mode6aDone
Mode6aAnd:
	and	es:[bx], al
	jmp	short Mode6aDone
Mode6aXor:
	xor	es:[bx], al
	jmp	short Mode6aDone
Mode6aReplace:
	mov	es:[bx], al
Mode6aDone:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel6a endp

; ATI, 1024 pixels wide in 256 colors.
grPutPixel64 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr38
	push	cx
	mov	ch, dl
	cli
	mov	dx, 1CEh
	mov	al, 0B2h
	out	dx, al
	inc	dl
	in	al, dx
	mov	ah, al
	and	ah, 0E1h
	shl	ch, 1
	or	ah, ch
	dec	dl
	mov	al, 0B2h
	out	dx, ax
	sti
	pop	cx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode64Replace
	cmp	dl, 3
	je	Mode64Xor
	cmp	dl, 1
	je	Mode64And
	or	es:[bx], al
	jmp	short Mode64Done
Mode64And:
	and	es:[bx], al
	jmp	short Mode64Done
Mode64Xor:
	xor	es:[bx], al
	jmp	short Mode64Done
Mode64Replace:
	mov	es:[bx], al
Mode64Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel64 endp

; Trident, 640 pixels wide in 256 colors. The card stores bit 1 of the bank inverted.
grPutPixelT5c proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr2D
	mov	al, dl
	and	al, 0Fh
	xor	al, 2
	mov	ah, al
	mov	dx, 3C4h
	mov	al, 0Eh
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0F0h
	or	al, ah
	out	dx, al
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Trident5cReplace
	cmp	dl, 3
	je	Trident5cXor
	cmp	dl, 1
	je	Trident5cAnd
	or	es:[bx], al
	jmp	short Trident5cDone
Trident5cAnd:
	and	es:[bx], al
	jmp	short Trident5cDone
Trident5cXor:
	xor	es:[bx], al
	jmp	short Trident5cDone
Trident5cReplace:
	mov	es:[bx], al
Trident5cDone:
	mov	result, 0
	mov	ax, result
	ret
grPutPixelT5c endp

; Trident, 800 pixels wide in 256 colors.
grPutPixelT5e proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr30
	mov	al, dl
	and	al, 0Fh
	xor	al, 2
	mov	ah, al
	mov	dx, 3C4h
	mov	al, 0Eh
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0F0h
	or	al, ah
	out	dx, al
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Trident5eReplace
	cmp	dl, 3
	je	Trident5eXor
	cmp	dl, 1
	je	Trident5eAnd
	or	es:[bx], al
	jmp	short Trident5eDone
Trident5eAnd:
	and	es:[bx], al
	jmp	short Trident5eDone
Trident5eXor:
	xor	es:[bx], al
	jmp	short Trident5eDone
Trident5eReplace:
	mov	es:[bx], al
Trident5eDone:
	mov	result, 0
	mov	ax, result
	ret
grPutPixelT5e endp

; Trident, 1024 pixels wide in 256 colors.
grPutPixelT62 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr38
	mov	al, dl
	and	al, 0Fh
	xor	al, 2
	mov	ah, al
	mov	dx, 3C4h
	mov	al, 0Eh
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0F0h
	or	al, ah
	out	dx, al
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Trident62Replace
	cmp	dl, 3
	je	Trident62Xor
	cmp	dl, 1
	je	Trident62And
	or	es:[bx], al
	jmp	short Trident62Done
Trident62And:
	and	es:[bx], al
	jmp	short Trident62Done
Trident62Xor:
	xor	es:[bx], al
	jmp	short Trident62Done
Trident62Replace:
	mov	es:[bx], al
Trident62Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixelT62 endp

; VESA, 640 pixels wide in 256 colors.
; The bank is converted to steps of gxWinGran and set for both of the windows.
grPutPixel100 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr2D
	push	bx
	mov	al, dl
	mov	bl, byte ptr gxWinGran
	mul	bl
	mov	bx, 1
	mov	dx, ax
	push	dx
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	pop	dx
	xor	bx, bx
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	pop	bx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode100Replace
	cmp	dl, 3
	je	Mode100Xor
	cmp	dl, 1
	je	Mode100And
	or	es:[bx], al
	jmp	short Mode100Done
Mode100And:
	and	es:[bx], al
	jmp	short Mode100Done
Mode100Xor:
	xor	es:[bx], al
	jmp	short Mode100Done
Mode100Replace:
	mov	es:[bx], al
Mode100Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel100 endp

; VESA, 800 pixels wide in 256 colors.
grPutPixel103 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr30
	push	bx
	mov	al, dl
	mov	bl, byte ptr gxWinGran
	mul	bl
	mov	bx, 1
	mov	dx, ax
	push	dx
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	pop	dx
	xor	bx, bx
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	pop	bx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode103Replace
	cmp	dl, 3
	je	Mode103Xor
	cmp	dl, 1
	je	Mode103And
	or	es:[bx], al
	jmp	short Mode103Done
Mode103And:
	and	es:[bx], al
	jmp	short Mode103Done
Mode103Xor:
	xor	es:[bx], al
	jmp	short Mode103Done
Mode103Replace:
	mov	es:[bx], al
Mode103Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel103 endp

; VESA, 1024 pixels wide in 256 colors.
grPutPixel105 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	ax, y
	mov	bx, x
	call	gxPixelAddr38
	push	bx
	mov	al, dl
	mov	bl, byte ptr gxWinGran
	mul	bl
	mov	bx, 1
	mov	dx, ax
	push	dx
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	pop	dx
	xor	bx, bx
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	pop	bx
	mov	al, byte ptr color
	mov	si, offset grStatus
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Mode105Replace
	cmp	dl, 3
	je	Mode105Xor
	cmp	dl, 1
	je	Mode105And
	or	es:[bx], al
	jmp	short Mode105Done
Mode105And:
	and	es:[bx], al
	jmp	short Mode105Done
Mode105Xor:
	xor	es:[bx], al
	jmp	short Mode105Done
Mode105Replace:
	mov	es:[bx], al
Mode105Done:
	mov	result, 0
	mov	ax, result
	ret
grPutPixel105 endp

; Offscreen image, 2 colors.
grPutPixelV2 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	push	word ptr [si+grsImage+2]
	push	word ptr [si+grsImage]
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	Image2Mapped
	mov	result, ax
	jmp	short PutPixelV2Exit
Image2Mapped:
	mov	es, dx
	mov	di, ax
	mov	cx, x
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	mov	al, byte ptr color
	and	al, 1
	shl	ax, cl
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Image2Replace
	cmp	dl, 3
	je	Image2Xor
	cmp	dl, 1
	je	Image2And
	test	al, al
	je	Image2Done
	or	es:[di], al
	jmp	short Image2Done
Image2And:
	test	al, al
	jne	Image2Done
	not	ah
	and	es:[di], ah
	jmp	short Image2Done
Image2Xor:
	test	al, al
	je	Image2Done
	xor	es:[di], al
	jmp	short Image2Done
Image2Replace:
	not	ah
	and	es:[di], ah
	or	es:[di], al
Image2Done:
	mov	result, 0
PutPixelV2Exit:
	mov	ax, result
	ret
grPutPixelV2 endp

; Offscreen image, 4 colors.
grPutPixelV4 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	push	word ptr [si+grsImage+2]
	push	word ptr [si+grsImage]
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	Image4Mapped
	mov	result, ax
	jmp	short PutPixelV4Exit
Image4Mapped:
	mov	es, dx
	mov	di, ax
	mov	ah, 3
	mov	cx, x
	and	cl, ah
	xor	cl, ah
	shl	cl, 1
	mov	al, byte ptr color
	and	al, ah
	shl	ax, cl
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Image4Replace
	cmp	dl, 3
	je	Image4Xor
	cmp	dl, 1
	je	Image4And
	or	es:[di], al
	jmp	short Image4Done
Image4And:
	not	ah
	or	al, ah
	and	es:[di], al
	jmp	short Image4Done
Image4Xor:
	xor	es:[di], al
	jmp	short Image4Done
Image4Replace:
	not	ah
	and	es:[di], ah
	or	es:[di], al
Image4Done:
	mov	result, 0
PutPixelV4Exit:
	mov	ax, result
	ret
grPutPixelV4 endp

; Offscreen image, 16 colors. The four planes of a row follow each other, one stride apart, and each
; gets one bit of the color. The offset is not checked for passing the end of the segment.
grPutPixelV16 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	push	word ptr [si+grsImage+2]
	push	word ptr [si+grsImage]
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	je	Image16Failed
	mov	es, dx
	mov	di, ax
	mov	cx, x
	and	cl, 7
	xor	cl, 7
	mov	dl, [si+grsOperation]
	lds	si, dword ptr [si+grsImage]
	mov	si, [si+imgStride]
	mov	ah, 1
	mov	bl, byte ptr color
	mov	al, bl
	and	al, 1
	shl	ax, cl
	or	dl, dl
	jne	Image16CheckXor
	not	ah
	mov	bh, 4
Image16ReplacePlane:
	mov	dh, es:[di]
	and	dh, ah
	or	dh, al
	mov	es:[di], dh
	dec	bh
	je	Image16Done
	shr	bl, 1
	mov	al, bl
	and	al, 1
	shl	al, cl
	add	di, si
	jmp	short Image16ReplacePlane
Image16Done:
	mov	result, 0
PutPixelV16Exit:
	mov	ax, result
	ret
Image16Failed:
	mov	result, ax
	jmp	short PutPixelV16Exit
Image16CheckXor:
	cmp	dl, 3
	jne	Image16CheckAnd
	mov	bh, 4
	or	bl, bl
	je	Image16Done
Image16XorPlane:
	xor	es:[di], al
	dec	bh
	je	Image16Done
	shr	bl, 1
	mov	al, bl
	and	al, 1
	shl	al, cl
	add	di, si
	jmp	short Image16XorPlane
	; AND only has to clear the planes where the color has a zero.
Image16CheckAnd:
	cmp	dl, 1
	jne	Image16Or
	cmp	bl, 0Fh
	je	Image16Done
	mov	bh, 4
Image16AndPlane:
	or	al, al
	jne	Image16AndNext
	mov	al, 1
	shl	al, cl
	not	al
	and	es:[di], al
Image16AndNext:
	dec	bh
	je	Image16Done
	shr	bl, 1
	mov	al, bl
	and	al, 1
	add	di, si
	jmp	short Image16AndPlane
Image16Or:
	test	bl, bl
	je	Image16Done
	mov	bh, 4
Image16OrPlane:
	or	es:[di], al
	dec	bh
	je	Image16Done
	shr	bl, 1
	mov	al, bl
	and	al, 1
	shl	al, cl
	add	di, si
	jmp	short Image16OrPlane
grPutPixelV16 endp

; Offscreen image, 256 colors.
grPutPixelV256 proc far uses ds es si di, x:word, y:word, color:word
	local	result:word
	LoadData
	mov	si, offset grStatus
	push	word ptr [si+grsImage+2]
	push	word ptr [si+grsImage]
	push	x
	push	y
	mov	ax, 1
	push	ax
	call	gxMapVirtual
	or	dx, dx
	jne	Image256Mapped
	mov	result, ax
	jmp	short PutPixelV256Exit
Image256Mapped:
	mov	es, dx
	mov	di, ax
	mov	al, byte ptr color
	mov	dx, [si+grsOperation]
	cmp	dl, 0
	je	Image256Replace
	cmp	dl, 3
	je	Image256Xor
	cmp	dl, 1
	je	Image256And
	or	es:[di], al
	jmp	short Image256Done
Image256And:
	and	es:[di], al
	jmp	short Image256Done
Image256Xor:
	xor	es:[di], al
	jmp	short Image256Done
Image256Replace:
	mov	es:[di], al
Image256Done:
	mov	result, 0
PutPixelV256Exit:
	mov	ax, result
	ret
grPutPixelV256 endp
	end
