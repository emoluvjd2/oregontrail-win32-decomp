; Find a pixel in video memory.
;
; Each routine takes x in BX and y in AX. It returns the address in ES:BX.
; Modes with several pixels per byte also return a shift count in CL and a
; one-pixel mask in AH. The suffix is the BIOS mode number. Packed SVGA modes
; return the 64 KB bank in DX.
;
; Version 2.02 multiplies by the row length that gxSetDisplay read from the
; BIOS. Some cards leave unused space at the end of each row.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	.data
	extrn gxRowBytes:word

	.code
	public gxPixelAddr04
	public gxPixelAddr06
	public gxPixelAddr0D
	public gxPixelAddr10
	public gxPixelAddr13
	public gxPixelAddr29
	public gxPixelAddr2D
	public gxPixelAddr30
	public gxPixelAddr38
	public gxPixelAddrHGC

; CGA, 320 by 200 in 4 colors. Odd rows start 8 KB after the even rows.
gxPixelAddr04 proc far
	mov	cl, bl
	xchg	ah, al
	shr	ax, 1
	add	bh, al
	xor	al, al
	add	bx, ax
	shr	ax, 1
	shr	ax, 1
	add	bx, ax
	shr	bx, 1
	shr	bx, 1
	mov	ax, 0B800h
	mov	es, ax
	mov	ah, 3
	and	cl, ah
	xor	cl, ah
	shl	cl, 1
	retf
gxPixelAddr04 endp

; CGA, 640 by 200 in 2 colors.
gxPixelAddr06 proc far
	mov	cl, bl
	xchg	ah, al
	shr	bx, 1
	shr	ax, 1
	add	bh, al
	xor	al, al
	add	bx, ax
	shr	ax, 1
	shr	ax, 1
	add	bx, ax
	shr	bx, 1
	shr	bx, 1
	mov	ax, 0B800h
	mov	es, ax
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
gxPixelAddr06 endp

; Hercules, 720 by 348. The rows are split into four groups 8 KB apart, 90 bytes each.
gxPixelAddrHGC proc far
	mov	cl, bl
	shr	ax, 1
	rcr	bx, 1
	shr	ax, 1
	rcr	bx, 1
	shr	bx, 1
	mov	ah, 5Ah
	mul	ah
	add	bx, ax
	mov	ax, 0B000h
	mov	es, ax
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
gxPixelAddrHGC endp

; EGA, 320 by 200. A row takes 40 bytes.
gxPixelAddr0D proc far
	mov	cl, bl
	push	dx
	mov	dx, 50h
	shr	dx, 1
	mul	dx
	pop	dx
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	mov	ax, 0A000h
	mov	es, ax
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
gxPixelAddr0D endp

; EGA and VGA, 640 pixels wide. A row takes 80 bytes.
gxPixelAddr10 proc far
	mov	cl, bl
	push	dx
	mov	dx, 50h
	mul	dx
	pop	dx
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	mov	ax, 0A000h
	mov	es, ax
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
gxPixelAddr10 endp

; VGA, 320 by 200 in 256 colors. Offset = 256 * y + 64 * y + x.
gxPixelAddr13 proc far
	xchg	ah, al
	add	bx, ax
	shr	ax, 1
	shr	ax, 1
	add	bx, ax
	mov	ax, 0A000h
	mov	es, ax
	retf
gxPixelAddr13 endp

; SVGA, 800 by 600 in 16 colors. A row takes 100 bytes.
gxPixelAddr29 proc far
	mov	cl, bl
	push	dx
	mov	dx, 64h
	mul	dx
	pop	dx
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	mov	ax, 0A000h
	mov	es, ax
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
gxPixelAddr29 endp

; SVGA, 640 pixels wide in 256 colors.
gxPixelAddr2D proc far
	push	ds
	push	ax
	LoadData
	pop	ax
	mov	dx, gxRowBytes
	mul	dx
	add	bx, ax
	adc	dx, 0
	mov	ax, 0A000h
	mov	es, ax
	pop	ds
	retf
gxPixelAddr2D endp

; SVGA, 800 pixels wide in 256 colors.
gxPixelAddr30 proc far
	push	ds
	push	ax
	LoadData
	pop	ax
	mov	dx, gxRowBytes
	mul	dx
	add	bx, ax
	adc	dx, 0
	mov	ax, 0A000h
	mov	es, ax
	pop	ds
	retf
gxPixelAddr30 endp

; SVGA, 1024 pixels wide in 256 colors.
; The four routines after it locate pixels in images with 1, 2, 4 and 8 bits.
gxPixelAddr38 proc far
	push	ds
	push	ax
	LoadData
	pop	ax
	mov	dx, gxRowBytes
	mul	dx
	add	bx, ax
	adc	dx, 0
	mov	ax, 0A000h
	mov	es, ax
	pop	ds
	retf
	mov	cl, bl
	push	dx
	mov	dx, 50h
	mul	dx
	pop	dx
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	mov	ax, 0A000h
	mov	es, ax
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
	mov	cl, bl
	push	dx
	mov	dx, 50h
	mul	dx
	pop	dx
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	push	dx
	mov	dx, 0A000h
	mov	es, dx
	pop	dx
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
	mov	dx, [si+14h]
	mul	dx
	mov	cl, bl
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	adc	dx, 0
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
	mov	cl, bl
	push	dx
	mov	dx, 50h
	mul	dx
	pop	dx
	shr	bx, 1
	shr	bx, 1
	shr	bx, 1
	add	bx, ax
	push	dx
	mov	dx, 0A000h
	mov	es, dx
	pop	dx
	and	cl, 7
	xor	cl, 7
	mov	ah, 1
	retf
gxPixelAddr38 endp
	end
