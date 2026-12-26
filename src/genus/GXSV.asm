; Switch memory banks on Super VGA cards.
;
; A 64 KB window shows one part of the card's memory. Each manufacturer has its
; own way to move it. gxQC identifies the chipset and stores its number.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	.data
	extrn gxChipSet:word
	extrn gxWingran:word

	.code
	public gxBumpXGA
	public gxResetXGA
	public gxSetXGA

; Prepare the card, then select the bank for a page.
gxSetXGA proc far uses ds es si di, displayPage:word, bank:word
	local	result:word
	local	unused[6]:byte
	LoadData
	mov	ax, gxChipSet
	cmp	ax, 3
	jne	CheckTrident
	mov	al, 6
	mov	ah, 0EAh
	mov	dx, 3C4h
	out	dx, ax
	jmp	short SelectBank
	; New in 2.02. Reading register 0Bh puts the Trident chip in its own
	; banking mode. Then set the memory map bits to 01.
CheckTrident:
	cmp	ax, 6
	jne	SelectBank
	mov	dx, 3C4h
	mov	al, 0Bh
	out	dx, al
	inc	dx
	in	al, dx
	mov	dx, 3CEh
	mov	al, 6
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0F3h
	or	al, 4
	out	dx, al
SelectBank:
	push	displayPage
	push	bank
	call	gxBumpXGA
	mov	result, ax
	mov	ax, result
	ret
gxSetXGA endp

; Select a bank. An unknown chipset returns -34.
gxBumpXGA proc far uses ds es si di, displayPage:word, bank:word
	local	result:word
	LoadData
	push	bx
	push	cx
	push	dx
	mov	result, 0
	mov	ax, gxChipSet
	cmp	ax, 1
	jne	Paradise
	mov	al, byte ptr bank
	mov	ah, al
	shl	ah, 1
	shl	ah, 1
	shl	ah, 1
	or	al, ah
	or	al, 40h
	mov	dx, 3CDh
	out	dx, al
	jmp	Restore
Paradise:
	cmp	ax, 2
	jne	Video7
	push	cx
	mov	ch, byte ptr bank
	mov	cl, 4
	shl	ch, cl
	mov	al, 9
	mov	ah, ch
	mov	dx, 3CEh
	out	dx, ax
	pop	cx
	jmp	Restore
Video7:
	cmp	ax, 3
	jne	ATI
	push	bx
	mov	bh, byte ptr bank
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
Video7Bank::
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
	jmp	Restore
ATI:
	cmp	ax, 4
	jne	Tseng4000
	push	cx
	mov	ch, byte ptr bank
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
	jmp	short Restore
Tseng4000:
	cmp	ax, 5
	jne	Trident
	mov	al, byte ptr bank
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
	jmp	short Restore
Trident:
	cmp	ax, 6
	jne	VESA
	mov	al, byte ptr bank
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
	jmp	short Restore
	; VESA counts in units of the window granularity. Set window B, then A.
VESA:
	cmp	ax, 7
	jne	UnknownChipset
	push	bx
	mov	al, byte ptr bank
	mov	bl, byte ptr gxWingran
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
	jmp	short Restore
UnknownChipset:
	mov	result, -34
Restore:
	pop	dx
	pop	cx
	pop	bx
	mov	ax, result
	ret
gxBumpXGA endp

; Go back to bank zero.
gxResetXGA proc far uses ds es si di, displayPage:word
	local	result:word
	LoadData
	xor	ax, ax
	push	ax
	push	ax
	call	gxBumpXGA
	mov	result, 0
	mov	ax, result
	ret
gxResetXGA endp
	end
