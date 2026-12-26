; Identify the video card.
;
; 1 Tseng ET3000, 2 Paradise, 3 Video 7, 4 ATI, 5 Tseng ET4000, 6 Trident, 7 VESA.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxVideoInfo:far
	.data
	extrn gxChipSet:word
	extrn gxHBuff:word

	.code
	public gxChipSetInfo
	public gxGetChipInfo
	public gxGetChipSet
	public gxQueryChipSet
	public gxSetChipSet
	public gxVESAInstalled

; Ask for the VESA information block and check that it starts with "VESA".
gxVESAInstalled proc far uses ds es si di, buffer:dword
	local	result:word
	LoadData
	mov	result, -39
	les	di, buffer
	mov	ah, 4Fh
	mov	al, 0
	int	10h
	cmp	ax, 4Fh
	jne	Finish
	cmp	byte ptr es:[di], 56h
	jne	Finish
	cmp	byte ptr es:[di+1], 45h
	jne	Finish
	cmp	byte ptr es:[di+2], 53h
	jne	Finish
	cmp	byte ptr es:[di+3], 41h
	jne	Finish
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxVESAInstalled endp

; Try each card in turn. Returns 0 if none is recognized.
gxQueryChipSet proc far uses ds es si di
	local	result:word
	local	videoInfo:dword
	LoadData
	push	ss
	lea	ax, videoInfo
	push	ax
	call	gxVideoInfo
	cmp	byte ptr videoInfo, 5
	je	CheckAti
	jmp	NotFound
	; "31" in the BIOS marks an ATI card.
CheckAti:
	push	dx
	mov	dx, 0C000h
	mov	es, dx
	pop	dx
	mov	di, 40h
	cmp	byte ptr es:[di], 33h
	jne	CheckVideo7
	cmp	byte ptr es:[di+1], 31h
	jne	CheckVideo7
	mov	result, 4
	jmp	QueryExit
	; Video 7 answers this BIOS call with "V7".
CheckVideo7:
	xor	al, al
	push	bp
	mov	ah, 6Fh
	int	10h
	pop	bp
	cmp	bx, 5637h
	jne	CheckParadise
	mov	result, 3
	jmp	QueryExit
	; Write 5 to unlock the Paradise registers, then see if 5 and 10 can be stored.
CheckParadise:
	mov	dx, 3CEh
	mov	al, 0Fh
	out	dx, al
	inc	dx
	mov	al, 5
	out	dx, al
	dec	dx
	mov	al, 9
	out	dx, al
	inc	dx
	in	al, dx
	mov	bh, al
	mov	al, 5
	out	dx, al
	xor	al, al
	in	al, dx
	cmp	al, 5
	jne	CheckTseng
	mov	al, 0Ah
	out	dx, al
	xor	al, al
	in	al, dx
	cmp	al, 0Ah
	jne	CheckTseng
	mov	al, bh
	out	dx, al
	mov	result, 2
	jmp	short QueryExit
	; A Tseng card can store any value in its bank register. The ET4000 also has a
	; register 33h that the ET3000 lacks.
CheckTseng:
	mov	dx, 3CDh
	in	al, dx
	mov	cl, al
	mov	al, 0AAh
	out	dx, al
	in	al, dx
	cmp	al, 0AAh
	jne	CheckTrident
	mov	al, 55h
	out	dx, al
	in	al, dx
	cmp	al, 55h
	jne	CheckTrident
	mov	al, cl
	out	dx, al
	mov	result, 1
	push	dx
	mov	dx, 40h
	mov	es, dx
	pop	dx
	mov	dx, es:[63h]
	mov	al, 33h
	out	dx, al
	inc	dx
	in	al, dx
	mov	cl, al
	dec	dx
	mov	ax, 0A33h
	out	dx, ax
	mov	al, 33h
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0Fh
	cmp	al, 0Ah
	jne	QueryExit
	dec	dx
	mov	ax, 533h
	out	dx, ax
	mov	al, 33h
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0Fh
	cmp	al, 5
	jne	QueryExit
	dec	dx
	mov	al, 33h
	mov	ah, cl
	out	dx, ax
	mov	result, 5
	jmp	short QueryExit
CheckTrident:
	mov	dx, 3C4h
	mov	al, 0Bh
	out	dx, al
	inc	dx
	in	al, dx
	test	al, 0Eh
	je	NotFound
	mov	result, 6
	jmp	short QueryExit
NotFound:
	mov	result, 0
QueryExit:
	mov	ax, result
	ret
gxQueryChipSet endp

; Choose the card by hand. VESA must really be present.
gxSetChipSet proc far uses ds es si di, chipset:word
	local	result:word
	LoadData
	mov	result, -34
	mov	di, chipset
	cmp	di, 7
	ja	Finish
	jb	StoreChipset
	push	ds
	mov	si, offset gxHBuff
	push	si
	call	gxVESAInstalled
	or	ax, ax
	je	StoreChipset
	mov	result, -39
	jmp	short Finish
StoreChipset:
	mov	gxChipSet, di
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxSetChipSet endp

gxGetChipSet proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, gxChipSet
	mov	result, ax
	mov	ax, result
	ret
gxGetChipSet endp

; Describe the selected card, or detect it first.
gxChipSetInfo proc far uses ds es si di, infoHigh:word, infoLow:word
	local	result:word
	LoadData
	call	gxGetChipSet
	cmp	ax, 0
	jne	Describe
	call	gxQueryChipSet
Describe:
	push	ax
	push	infoHigh
	push	infoLow
	call	gxGetChipInfo
	mov	result, ax
	mov	ax, result
	ret
gxChipSetInfo endp

; Fill in three words: chipset, video memory in KB and the best display number.
gxGetChipInfo proc far uses ds es si di, chipset:word, info:dword
	local	result:word
	LoadData
	mov	result, 0
	les	di, info
	mov	ax, chipset
	cmp	ax, 1
	jne	CheckParadiseInfo
	mov	bx, 200h
	mov	cx, 0Dh
	jmp	StoreInfo
CheckParadiseInfo:
	cmp	ax, 2
	jne	CheckVideo7Info
	mov	dx, 3CEh
	mov	al, 0Bh
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 0C0h
	mov	bx, 400h
	mov	cx, 1Ch
	cmp	al, 0C0h
	je	ParadiseDone
	mov	bx, 200h
	mov	cx, 11h
	cmp	al, 80h
	je	ParadiseDone
	mov	bx, 100h
	mov	cx, 10h
ParadiseDone:
	jmp	StoreInfo
CheckVideo7Info:
	cmp	ax, 3
	jne	CheckAtiInfo
	mov	ax, 6F07h
	int	10h
	and	ah, 7Fh
	mov	bx, 400h
	mov	cx, 1Dh
	cmp	ah, 4
	jae	Video7Done
	mov	bx, 200h
	mov	cx, 15h
	cmp	ah, 2
	jae	Video7Done
	mov	bx, 100h
	mov	cx, 13h
Video7Done:
	jmp	StoreInfo
CheckAtiInfo:
	cmp	ax, 4
	jne	CheckTseng4000Info
	mov	ax, 0C000h
	mov	ds, ax
	mov	dx, word ptr ds:[10h]
	mov	bl, byte ptr ds:[43h]
	mov	bh, 1
	mov	cx, 17h
	cmp	bl, 33h
	jae	NewerAti
	cli
	mov	al, 0BBh
	out	dx, al
	inc	dx
	in	al, dx
	sti
	test	al, 20h
	je	AtiDone
	mov	bh, 2
	mov	cx, 19h
	jmp	short AtiDone
NewerAti:
	cli
	mov	al, 0B0h
	out	dx, al
	inc	dx
	in	al, dx
	sti
	test	al, 10h
	je	AtiMegabyte
	mov	bh, 2
	mov	cx, 19h
AtiMegabyte:
	cmp	bl, 34h
	jb	AtiDone
	test	al, 8
	je	AtiDone
	mov	bh, 4
	mov	cx, 1Eh
AtiDone:
	xor	bl, bl
	jmp	StoreInfo
CheckTseng4000Info:
	cmp	ax, 5
	jne	CheckTridentInfo
	push	dx
	mov	dx, 40h
	mov	ds, dx
	pop	dx
	mov	dx, word ptr ds:[63h]
	mov	al, 37h
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 3
	mov	bx, 400h
	mov	cx, 1Ah
	cmp	al, 3
	je	Tseng4000Done
	mov	bx, 200h
	mov	cx, 0Dh
	cmp	al, 2
	je	Tseng4000Done
	mov	bx, 100h
	mov	cx, 0Bh
Tseng4000Done:
	jmp	short StoreInfo
CheckTridentInfo:
	cmp	ax, 6
	jne	CheckVesaInfo
	push	dx
	mov	dx, 40h
	mov	ds, dx
	pop	dx
	mov	dx, word ptr ds:[63h]
	mov	al, 1Fh
	out	dx, al
	inc	dx
	in	al, dx
	and	al, 3
	mov	bx, 400h
	mov	cx, 23h
	cmp	al, 3
	je	TridentDone
	mov	bx, 200h
	mov	cx, 22h
	cmp	al, 1
	je	TridentDone
	mov	bx, 100h
	mov	cx, 20h
TridentDone:
	jmp	short StoreInfo
CheckVesaInfo:
	cmp	ax, 7
	jne	UnknownChipset
	LoadData
	mov	si, offset gxHBuff
	push	ds
	push	si
	call	gxVESAInstalled
	or	ax, ax
	jne	UnknownChipset
	mov	ax, [si+12h]
	mov	bx, 400h
	mov	cx, 28h
	cmp	ax, 10h
	jae	VesaDone
	mov	bx, 200h
	mov	cx, 27h
	cmp	ax, 8
	jae	VesaDone
	mov	bx, 100h
	mov	cx, 24h
VesaDone:
	jmp	short StoreInfo
UnknownChipset:
	mov	result, -34
	mov	ax, 0
	mov	chipset, ax
	xor	bx, bx
	mov	cx, -1
StoreInfo:
	mov	ax, chipset
	mov	es:[di], ax
	mov	es:[di+2], bx
	mov	es:[di+4], cx
	mov	ax, result
	ret
gxGetChipInfo endp
	end
