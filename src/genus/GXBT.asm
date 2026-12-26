; Timing and delays.
;
; The BIOS counts 18.2 ticks a second. For finer steps we also read timer chip
; channel 0, which counts down once every 838 nanoseconds.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxDivDwToDw:far
	extrn gxMulDwToD:far
	.data
	extrn gx1000th:word
	extrn gxKcheck:word
	extrn gxTmode:word
	extrn gxTticks:word

	.code
	public gxBeginTimer
	public gxDelay
	public gxElapsedTime
	public gxGetTime
	public gxKeyCheck

; Count down from the given number. The name is ours.
DelayLoop proc far uses ds es si di, loops:word
	local	result:word
	LoadData
	mov	ax, loops
Again:
	nop
	nop
	nop
	nop
	nop
	nop
	nop
	nop
	dec	ax
	jne	Again
	mov	result, 0
	mov	ax, result
	ret
DelayLoop endp

; Start timing. Mode 0 measures how many loops this computer runs in a millisecond.
; Any other mode uses the timer chip.
gxBeginTimer proc far uses ds es si di, timerMode:word
	local	result:word
	LoadData
	pushf
	push	dx
	mov	dx, 40h
	mov	es, dx
	pop	dx
	mov	di, 6Ch
	cli
	mov	dx, es:[di+2]
	mov	bx, es:[di]
	sti
	mov	word ptr gxTticks+2, dx
	mov	gxTticks, bx
	cmp	timerMode, 0
	jne	UseChip
	add	bx, 12h
	adc	dx, 0
	mov	si, 200h
	xor	cx, cx
Calibrate:
	push	si
	call	DelayLoop
	inc	cx
	jne	CheckSecond
	mov	result, -999
	jmp	short BeginExit
	; Run for 18 ticks, or about one second.
CheckSecond:
	cmp	dx, es:[di+2]
	ja	Calibrate
	cmp	bx, es:[di]
	ja	Calibrate
	mov	ax, si
	mul	cx
	mov	cx, 3E8h
	div	cx
	mov	gx1000th, ax
	mov	gxTmode, 0
	jmp	short Success
UseChip:
	cli
	mov	al, 34h
	out	43h, al
	xor	al, al
	out	40h, al
	out	40h, al
	sti
	mov	gxTmode, 1
Success:
	mov	result, 0
BeginExit:
	popf
	mov	ax, result
	ret
gxBeginTimer endp

; Return the milliseconds since the timer was started in DX:AX.
gxGetTime proc far uses ds es si di
	local	result:word
	local	chipCount:word
	LoadData
	pushf
	cmp	gxTmode, -1
	jne	ReadTicks
	cli
	mov	al, 34h
	out	43h, al
	xor	al, al
	out	40h, al
	out	40h, al
	sti
	mov	gxTmode, 1
ReadTicks:
	push	dx
	mov	dx, 40h
	mov	es, dx
	pop	dx
	mov	di, 6Ch
	cli
	mov	dx, es:[di+2]
	mov	ax, es:[di]
	sti
	cmp	gxTmode, 0
	jne	ReadChip
	mov	chipCount, 0
	jmp	short CheckMidnight
ReadChip:
	push	ax
	xor	al, al
	out	43h, al
	in	al, 40h
	xchg	ah, al
	in	al, 40h
	xchg	ah, al
	not	ax
	mov	chipCount, ax
	pop	ax
	cmp	ax, es:[di]
	je	CheckMidnight
	cmp	chipCount, 8000h
	ja	CheckMidnight
	cli
	mov	ax, es:[di]
	mov	dx, es:[di+2]
	sti
CheckMidnight:
	cmp	word ptr gxTticks+2, dx
	ja	AddDay
	jb	Convert
	cmp	gxTticks, ax
	jbe	Convert
	; The count restarts at midnight. A day has 1,573,040 ticks.
AddDay:
	add	ax, 0B0h
	adc	dx, 18h
	; A tick is 54.9 milliseconds.
Convert:
	sub	ax, gxTticks
	sbb	dx, word ptr gxTticks+2
	mov	bx, 225h
	call	gxMulDwToD
	mov	bx, 0Ah
	call	gxDivDwToDw
	push	dx
	push	ax
	mov	ax, 346h
	mul	chipCount
	mov	bx, 3E8h
	call	gxDivDwToDw
	mov	bx, 3E8h
	call	gxDivDwToDw
	pop	bx
	add	ax, bx
	pop	bx
	adc	dx, bx
	mov	result, ax
	popf
	mov	ax, result
	ret
gxGetTime endp

; Return the milliseconds since an earlier gxGetTime result.
gxElapsedTime proc far uses ds es si di, startHigh:word, startLow:word
	local	result:word
	LoadData
	call	gxGetTime
	cmp	startHigh, dx
	ja	AddDay
	jb	Subtract
	cmp	startLow, ax
	jbe	Subtract
	; A day has 86,400,000 milliseconds.
AddDay:
	add	ax, 5C00h
	adc	dx, 526h
Subtract:
	sub	ax, startLow
	sbb	dx, startHigh
	mov	result, ax
	mov	ax, result
	ret
gxElapsedTime endp

; Wait for a number of milliseconds. Escape ends the wait if key checks are on.
gxDelay proc far uses ds es si di, timeHigh:word, timeLow:word
	local	result:word
	local	startHigh:word
	local	startLow:word
	LoadData
	push	bx
	push	cx
	push	dx
	call	gxGetTime
	mov	startHigh, dx
	mov	startLow, ax
	mov	si, gx1000th
	mov	di, gxTmode
Wait_:
	cmp	gxKcheck, 0
	je	CheckTime
	push	bp
	mov	ah, 1
	int	16h
	pop	bp
	je	CheckTime
	push	bp
	mov	ah, 0
	int	16h
	pop	bp
	cmp	al, 1Bh
	je	Escaped
CheckTime:
	cmp	di, 0
	jne	CheckClock
	sub	timeLow, 1
	sbb	timeHigh, 0
	jl	TimeUp
	push	si
	call	DelayLoop
	jmp	short Wait_
CheckClock:
	push	startHigh
	push	startLow
	call	gxElapsedTime
	cmp	dx, timeHigh
	ja	TimeUp
	jb	Wait_
	cmp	ax, timeLow
	jb	Wait_
TimeUp:
	mov	result, 0
	clc
	jmp	short DelayExit
Escaped:
	mov	result, -20
	stc
DelayExit:
	pop	dx
	pop	cx
	pop	bx
	mov	ax, result
	ret
gxDelay endp

; Turn the Escape check on or off. Returns the old setting.
gxKeyCheck proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	ax, gxKcheck
	mov	result, ax
	mov	ax, enabled
	cmp	ax, 0
	je	StoreSetting
	mov	ax, 1
StoreSetting:
	mov	gxKcheck, ax
	mov	ax, result
	ret
gxKeyCheck endp
	end
