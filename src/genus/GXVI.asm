; Find out which video cards and displays are installed.
;
; A computer can have two cards. The answer is a two-byte entry for each one, with the
; card in use first. The BIOS describes newer cards. The older ones are found by testing
; whether their display controller chip answers.

	.model large, pascal
	include genus.inc

; What each two-byte entry holds: the kind of adapter, then the kind of display on it.
infoAdapter	equ	0
infoDisplay	equ	1

ADAPTER_NONE	equ	0
ADAPTER_MDA	equ	1
ADAPTER_CGA	equ	2
ADAPTER_EGA	equ	3
ADAPTER_MCGA	equ	4
ADAPTER_VGA	equ	5
ADAPTER_HERCULES equ	80h
ADAPTER_HERCULES_PLUS equ 81h
ADAPTER_INCOLOR	equ	82h

DISPLAY_NONE	equ	0
DISPLAY_MDA	equ	1
DISPLAY_CGA	equ	2
DISPLAY_EGA	equ	3
DISPLAY_PS2_MONO equ	4
DISPLAY_PS2_COLOR equ	5

	extrn gxGetBIOSMode:far

	.code
	public gxVideoInfo

; Fill in the four bytes at "info". A card that is not found leaves zeros. Always
; returns 0.
gxVideoInfo proc far uses ds es si di, info:dword
	local	result:word
	local	lookForPs2:word
	local	lookForEga:word
	local	lookForCga:word
	local	lookForMono:word
	LoadData
	les	di, info
	mov	word ptr es:[di], 0
	mov	word ptr es:[di+2], 0
	mov	byte ptr lookForPs2, 1
	mov	byte ptr lookForEga, 1
	mov	byte ptr lookForCga, 1
	mov	byte ptr lookForMono, 1
	cmp	byte ptr lookForPs2, 1
	jne	CheckEga
	call	FindPs2
CheckEga:
	cmp	byte ptr lookForEga, 1
	jne	CheckCga
	call	FindEga
CheckCga:
	cmp	byte ptr lookForCga, 1
	jne	CheckMono
	call	FindCga
CheckMono:
	cmp	byte ptr lookForMono, 1
	jne	OrderAdapters
	call	FindMono
OrderAdapters:
	call	PutActiveFirst
	mov	result, 0
	mov	ax, result
	ret
gxVideoInfo endp

; Ask a PS/2 or VGA BIOS for its two displays. If it answers, the other searches are not
; needed, except to tell an MDA from a Hercules card. ES:DI points to the entries in
; this and the following routines. The name is ours.
;
; BP still belongs to gxVideoInfo here and in FindEga, so these are its lookFor
; variables.
tryEga	equ	<[bp-6]>
tryCga	equ	<[bp-8]>
tryMono	equ	<[bp-0Ah]>

FindPs2 proc far
	xor	al, al
	push	bp
	mov	ah, 1Ah
	int	10h
	pop	bp
	cmp	al, 1Ah
	je	HavePs2Bios
	jmp	FindPs2Exit
HavePs2Bios:
	mov	cx, 2
	; BL is the code of the active display and BH the code of the other one.
NextCode:
	or	bl, bl
	jne	CodeMda
	mov	byte ptr es:[di+infoAdapter], ADAPTER_NONE
	mov	byte ptr es:[di+infoDisplay], DISPLAY_NONE
	jmp	CodeDone
CodeMda:
	cmp	bl, 1
	jne	CodeCga
	mov	byte ptr es:[di+infoAdapter], ADAPTER_MDA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_MDA
	jmp	short CodeDone
CodeCga:
	cmp	bl, 2
	jne	CodeEgaColor
	mov	byte ptr es:[di+infoAdapter], ADAPTER_CGA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_CGA
	jmp	short CodeDone
CodeEgaColor:
	cmp	bl, 4
	jne	CodeEgaMono
	mov	byte ptr es:[di+infoAdapter], ADAPTER_EGA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_EGA
	jmp	short CodeDone
CodeEgaMono:
	cmp	bl, 5
	jne	CodeVgaMono
	mov	byte ptr es:[di+infoAdapter], ADAPTER_EGA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_MDA
	jmp	short CodeDone
CodeVgaMono:
	cmp	bl, 7
	jne	CodeVgaColor
	mov	byte ptr es:[di+infoAdapter], ADAPTER_VGA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_PS2_MONO
	jmp	short CodeDone
CodeVgaColor:
	cmp	bl, 8
	jne	CodeMcgaDigital
	mov	byte ptr es:[di+infoAdapter], ADAPTER_VGA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_PS2_COLOR
	jmp	short CodeDone
CodeMcgaDigital:
	cmp	bl, 0Ah
	jne	CodeMcgaMono
	mov	byte ptr es:[di+infoAdapter], ADAPTER_MCGA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_EGA
	jmp	short CodeDone
CodeMcgaMono:
	cmp	bl, 0Bh
	jne	CodeMcgaColor
	mov	byte ptr es:[di+infoAdapter], ADAPTER_MCGA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_PS2_MONO
	jmp	short CodeDone
CodeMcgaColor:
	cmp	bl, 0Ch
	jne	CodeDone
	mov	byte ptr es:[di+infoAdapter], ADAPTER_MCGA
	mov	byte ptr es:[di+infoDisplay], DISPLAY_PS2_COLOR
CodeDone:
	dec	cx
	je	SkipOtherSearches
	mov	bl, bh
	add	di, 2
	jmp	NextCode
	; DI is back at the first entry.
SkipOtherSearches:
	sub	di, 2
	mov	byte ptr tryEga, 0
	mov	byte ptr tryCga, 0
	mov	byte ptr tryMono, 0
	push	di
	cmp	byte ptr es:[di+infoAdapter], ADAPTER_MDA
	je	RetryMono
	add	di, 2
	cmp	byte ptr es:[di+infoAdapter], ADAPTER_MDA
	jne	FindPs2Done
	; The BIOS uses the same code for MDA and Hercules, so clear the entry and test the card
	; itself.
RetryMono:
	mov	byte ptr tryMono, 1
	mov	word ptr es:[di], 0
FindPs2Done:
	pop	di
FindPs2Exit:
	retf
FindPs2 endp

; Ask for an EGA BIOS. The switches on the back of the card tell which display it has.
; That display cannot also belong to an older card, so skip the search for one of the
; same kind. The name is ours.
FindEga proc far
	mov	bl, 10h
	push	bp
	mov	ah, 12h
	int	10h
	pop	bp
	cmp	bl, 10h
	je	FindEgaExit
	mov	al, cl
	cmp	al, 1
	ja	EgaSwitches3
	mov	ah, DISPLAY_CGA
	jmp	short AddEga
EgaSwitches3:
	cmp	al, 3
	ja	EgaSwitches5
	mov	ah, DISPLAY_EGA
	jmp	short AddEga
EgaSwitches5:
	cmp	al, 5
	ja	EgaSwitches7
	mov	ah, DISPLAY_MDA
	jmp	short AddEga
EgaSwitches7:
	cmp	al, 7
	ja	EgaSwitches9
	mov	ah, DISPLAY_CGA
	jmp	short AddEga
EgaSwitches9:
	cmp	al, 9
	ja	EgaSwitchesMono
	mov	ah, DISPLAY_EGA
	jmp	short AddEga
EgaSwitchesMono:
	mov	ah, DISPLAY_MDA
AddEga:
	mov	al, ADAPTER_EGA
	call	AddAdapter
	cmp	ah, DISPLAY_MDA
	je	SkipMono
	mov	byte ptr tryCga, 0
	jmp	short FindEgaExit
SkipMono:
	mov	byte ptr tryMono, 0
FindEgaExit:
	retf
FindEga endp

; Look for a CGA. The name is ours.
FindCga proc far
	mov	dx, 3D4h
	call	FindController
	jb	FindCgaExit
	mov	al, ADAPTER_CGA
	mov	ah, DISPLAY_CGA
	call	AddAdapter
FindCgaExit:
	retf
FindCga endp

; Look for a monochrome card and tell the kinds apart. The top bit of the status port
; changes with each screen refresh on a Hercules card but never on an MDA. Three more
; bits give the Hercules model. The name is ours.
FindMono proc far
	mov	dx, 3B4h
	call	FindController
	jb	FindMonoExit
	mov	dx, 3BAh
	in	al, dx
	and	al, 80h
	mov	ah, al
	mov	cx, 8000h
WaitForRefresh:
	in	al, dx
	and	al, 80h
	cmp	ah, al
	loope	WaitForRefresh
	jne	HerculesModel
	mov	al, ADAPTER_MDA
	mov	ah, DISPLAY_MDA
	jmp	short AddMono
HerculesModel:
	in	al, dx
	mov	dl, al
	and	dl, 70h
	mov	ah, DISPLAY_MDA
	mov	al, ADAPTER_HERCULES_PLUS
	cmp	dl, 10h
	je	AddMono
	mov	al, ADAPTER_HERCULES
	cmp	dl, 50h
	jne	AddMono
	mov	al, ADAPTER_INCOLOR
	mov	ah, DISPLAY_EGA
AddMono:
	call	AddAdapter
FindMonoExit:
	retf
FindMono endp

; Test for a 6845 display controller at port DX. Its cursor position register should
; keep a number written to it. The old number is put back. Sets the carry flag if there
; is no controller. The name is ours.
FindController proc far
	mov	al, 0Fh
	out	dx, al
	inc	dx
	in	al, dx
	mov	ah, al
	mov	al, 66h
	out	dx, al
	mov	cx, 100h
ControllerDelay:
	loop	ControllerDelay
	in	al, dx
	xchg	ah, al
	out	dx, al
	cmp	ah, 66h
	je	ControllerFound
	stc
	jmp	short FindControllerExit
ControllerFound:
	clc
FindControllerExit:
	retf
FindController endp

; If there are two cards, use the current video mode to put the active one first. The
; comparisons are signed, so the Hercules types (80h and up) count as less than 4. The
; name is ours.
PutActiveFirst proc far
	cmp	byte ptr es:[di+2], ADAPTER_NONE
	je	PutActiveFirstExit
	cmp	byte ptr es:[di+infoAdapter], ADAPTER_MCGA
	jge	PutActiveFirstExit
	cmp	byte ptr es:[di+2], ADAPTER_MCGA
	jge	PutActiveFirstExit
	; Modes 7 and 0Fh are the monochrome ones.
	call	gxGetBIOSMode
	and	al, 7
	cmp	al, 7
	je	MonoActive
	cmp	byte ptr es:[di+infoDisplay], DISPLAY_MDA
	jne	PutActiveFirstExit
	jmp	short SwapEntries
MonoActive:
	cmp	byte ptr es:[di+infoDisplay], DISPLAY_MDA
	je	PutActiveFirstExit
SwapEntries:
	mov	ax, es:[di]
	xchg	es:[di+2], ax
	mov	es:[di], ax
PutActiveFirstExit:
	retf
PutActiveFirst endp

; Store adapter AL and display AH in the first empty entry. The name is ours.
AddAdapter proc far
	cmp	byte ptr es:[di+infoAdapter], ADAPTER_NONE
	jne	SecondEntry
	mov	es:[di], ax
	jmp	short AddAdapterExit
SecondEntry:
	mov	es:[di+2], ax
AddAdapterExit:
	retf
AddAdapter endp
	end
