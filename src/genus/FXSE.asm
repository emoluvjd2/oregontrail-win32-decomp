; Settings for GX Effects.

	.model large, pascal
	include genus.inc
	.data
	public fxEffect
	public fxHGrain
	public fxVGrain
	public fxSGrain
	public fxDelay
	public fxTile
	public fxKColor
	public fxVDInit
	public fxPIInit
	public fxIVInit

	db	' GX Effects  2.03'

; Current settings. The default effect is the wipe.
fxEffect	dw	11
fxHGrain	dw	8
fxVGrain	dw	8
fxSGrain	dw	1
fxDelay		dd	0
fxTile		dw	0
fxKColor	dw	0

; Set after a module has filled in its jump table.
fxVDInit	db	0
fxPIInit	db	0
fxIVInit	db	0

; Effect number and name, 24 bytes each.
effects label byte
	db	0, 'Blind Effect        '
	db	0, 0, 0
	db	1, 'Crush Effect        '
	db	0, 0, 0
	db	2, 'Diagonal Effect     '
	db	0, 0, 0
	db	3, 'Drip Effect         '
	db	0, 0, 0
	db	4, 'Explode Effect      '
	db	0, 0, 0
	db	5, 'Random Effect       '
	db	0, 0, 0
	db	6, 'Sand Effect         '
	db	0, 0, 0
	db	7, 'Slide Effect        '
	db	0, 0, 0
	db	8, 'Spiral Effect       '
	db	0, 0, 0
	db	9, 'Split Effect        '
	db	0, 0, 0
	db	10, 'Weave Effect        '
	db	0, 0, 0
	db	11, 'Wipe Effect         '
	db	0, 0, 0

; Sound devices. The speaker uses port 61h and the Sound Blaster 220h.
sounds label byte
	dw	0, 61h, 0, 1
	db	42 dup (0)
	dw	1, 220h
	db	46 dup (0)


	.code
	public fxGetDelay
	public fxGetEffect
	public fxGetEffectStruc
	public fxGetGrain
	public fxGetSoundStruc
	public fxGetTile
	public fxGetVersion
	public fxSetDelay
	public fxSetEffect
	public fxSetGrain
	public fxSetTile

; Report version 2.03.
fxGetVersion proc far uses ds es si di, major:dword, minor:dword
	local	result:word
	LoadData
	les	di, major
	mov	word ptr es:[di], 2
	les	di, minor
	mov	word ptr es:[di], 3
	mov	result, 0
	mov	ax, result
	ret
fxGetVersion endp

; Return the address of an effect record in DX:AX. Carry marks an error.
fxGetEffectStruc proc far uses ds es si di, effect:word
	local	result:word
	LoadData
	mov	ax, effect
	cmp	ax, 0
	jl	BadEffect
	cmp	ax, 0Bh
	jle	FindEffect
BadEffect:
	mov	result, -2000
	cwd
	stc
	jmp	short GetEffectStrucExit
FindEffect:
	mov	ax, @data
	mov	es, ax
	mov	di, offset effects
	mov	ax, 18h
	mov	bx, effect
	mul	bx
	add	di, ax
	cmp	es:[di], bl
	je	EffectFound
	mov	result, -999
	cwd
	stc
	jmp	short GetEffectStrucExit
EffectFound:
	mov	dx, es
	mov	ax, di
	mov	result, ax
	clc
GetEffectStrucExit:
	mov	ax, result
	ret
fxGetEffectStruc endp

; Return the address of a sound record in DX:AX. Carry marks an error.
fxGetSoundStruc proc far uses ds es si di, device:word
	local	result:word
	LoadData
	mov	ax, device
	cmp	ax, 0
	jl	BadDevice
	cmp	ax, 1
	jle	FindDevice
BadDevice:
	mov	result, -2012
	cwd
	stc
	jmp	short GetSoundStrucExit
FindDevice:
	mov	ax, @data
	mov	es, ax
	mov	di, offset sounds
	mov	ax, 32h
	mov	bx, device
	mul	bx
	add	di, ax
	cmp	es:[di], bx
	je	DeviceFound
	mov	result, -999
	cwd
	stc
	jmp	short GetSoundStrucExit
DeviceFound:
	mov	dx, es
	mov	ax, di
	mov	result, ax
	clc
GetSoundStrucExit:
	mov	ax, result
	ret
fxGetSoundStruc endp

; Choose effect 0 to 11.
fxSetEffect proc far uses ds es si di, effect:word
	local	result:word
	LoadData
	mov	result, -2000
	mov	ax, effect
	cmp	ax, 0
	jl	SetEffectExit
	cmp	ax, 0Bh
	jg	SetEffectExit
	mov	word ptr fxEffect, ax
	mov	result, 0
SetEffectExit:
	mov	ax, result
	ret
fxSetEffect endp

fxGetEffect proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, word ptr fxEffect
	mov	result, ax
	mov	ax, result
	ret
fxGetEffect endp

; Set the block size and sound step. Each runs from 1 to 1024.
fxSetGrain proc far uses ds es si di, horizontal:word, vertical:word, soundGrain:word
	local	result:word
	LoadData
	mov	result, -2001
	mov	ax, horizontal
	cmp	ax, 1
	jl	SetGrainExit
	cmp	ax, 400h
	jg	SetGrainExit
	mov	bx, vertical
	cmp	bx, 1
	jl	SetGrainExit
	cmp	bx, 400h
	jg	SetGrainExit
	mov	cx, soundGrain
	cmp	cx, 1
	jl	SetGrainExit
	cmp	cx, 400h
	jg	SetGrainExit
	mov	word ptr fxHGrain, ax
	mov	word ptr fxVGrain, bx
	mov	word ptr fxSGrain, cx
	mov	result, 0
SetGrainExit:
	mov	ax, result
	ret
fxSetGrain endp

fxGetGrain proc far uses ds es si di, horizontal:dword, vertical:dword, soundGrain:dword
	local	result:word
	LoadData
	les	di, horizontal
	mov	ax, word ptr fxHGrain
	stosw
	les	di, vertical
	mov	ax, word ptr fxVGrain
	stosw
	les	di, soundGrain
	mov	ax, word ptr fxSGrain
	stosw
	mov	result, 0
	mov	ax, result
	ret
fxGetGrain endp

; Set the pause between steps, up to 5000 milliseconds.
fxSetDelay proc far uses ds es si di, delayHigh:word, delayLow:word
	local	result:word
	LoadData
	mov	result, -2002
	mov	ax, delayLow
	mov	dx, delayHigh
	or	dx, dx
	jne	SetDelayExit
	cmp	ax, 1388h
	jg	SetDelayExit
	mov	word ptr fxDelay, ax
	mov	word ptr fxDelay+2, dx
	mov	result, 0
SetDelayExit:
	mov	ax, result
	ret
fxSetDelay endp

fxGetDelay proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, word ptr fxDelay
	mov	dx, word ptr fxDelay+2
	mov	result, ax
	mov	ax, result
	ret
fxGetDelay endp

; Turn tiling on or off. Any value except zero means on.
fxSetTile proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	ax, enabled
	cmp	ax, 0
	je	StoreTile
	mov	ax, 1
StoreTile:
	mov	word ptr fxTile, ax
	mov	result, 0
	mov	ax, result
	ret
fxSetTile endp

fxGetTile proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, word ptr fxTile
	mov	result, ax
	mov	ax, result
	ret
fxGetTile endp
	end
