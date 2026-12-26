; The queue of mouse and keyboard events.
;
; The mouse handler in grDM adds mouse events. Keystrokes are moved here from the BIOS
; keyboard buffer on each timer tick, 18.2 times a second. The queue is a ring of 14-byte
; events. grEqMask selects the kinds of events to collect. The fields are in genus.inc.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn grGetMouseButtons:far
	.data
	extrn grCurX:word
	extrn grCurY:word
	extrn grEqMask:word

BUILT_IN_EVENTS	equ	25
KEYBOARD_EVENTS	equ	8000h

; The queue. queueLast is the last position where a whole event fits.
queueStart	dw	offset builtInQueue
queueSegment	dw	@data
queueLast	dw	offset builtInLast
queueRead	dw	offset builtInQueue
queueWrite	dw	offset builtInQueue
queueCapacity	dw	BUILT_IN_EVENTS
queueCount	dw	0
queueLost	dw	0
builtInQueue	db	(BUILT_IN_EVENTS-1)*EVENT_SIZE dup (0)
builtInLast	db	EVENT_SIZE dup (0)

; The BIOS keeps its variables in segment 40h. The keyboard buffer is a ring of words.
BIOS_DATA	equ	40h
biosShift	equ	17h
biosKeyRead	equ	1Ah
biosKeyWrite	equ	1Ch
biosTicks	equ	6Ch
biosKeyStart	equ	80h
biosKeyEnd	equ	82h

	.code
	public grClearEvents
	public grGetEvent
	public grGetEventMask
	public grGetEventStatus
	public grPeekEvent
	public grSetEvent
	public grSetEventBuffer
	public grSetEventMask
	public grWaitEvent

; Choose which events to collect. Changing the keyboard flag, 8000h, installs or removes
; TimerTick on interrupt 1Ch, which the BIOS calls on every timer tick. A program has to turn
; keyboard events off before it ends, or the interrupt would still point here.
grSetEventMask proc far uses ds es si di, newMask:word
	local	result:word
	LoadData
	mov	ax, newMask
	mov	bx, ax
	xor	bx, grEqMask
	and	bx, KEYBOARD_EVENTS
	je	StoreMask
	test	ax, KEYBOARD_EVENTS
	je	RestoreTimer
	mov	al, 1Ch
	mov	ah, 35h
	int	21h
	mov	cs:oldTimerOffset, bx
	mov	cs:oldTimerSegment, es
	push	ds
	mov	al, 1Ch
	mov	dx, cs
	mov	ds, dx
	mov	dx, offset TimerTick
	mov	ah, 25h
	int	21h
	pop	ds
	jmp	short StoreMask
RestoreTimer:
	push	ds
	mov	al, 1Ch
	mov	ds, cs:oldTimerSegment
	mov	dx, cs:oldTimerOffset
	mov	ah, 25h
	int	21h
	pop	ds
StoreMask:
	mov	ax, newMask
	mov	grEqMask, ax
	mov	result, 0
	mov	ax, result
	ret
grSetEventMask endp

; Return the mask of events being collected.
grGetEventMask proc far uses ds es si di, maskOut:dword
	local	result:word
	LoadData
	mov	ax, grEqMask
	lds	si, maskOut
	mov	[si], ax
	mov	result, 0
	mov	ax, result
	ret
grGetEventMask endp

; Return the number of waiting events and the number lost because the queue was full.
; Reading the lost count resets it.
grGetEventStatus proc far uses ds es si di, pendingOut:dword, lostOut:dword
	local	result:word
	LoadData
	pushf
	cli
	mov	ax, queueCount
	mov	bx, queueLost
	mov	queueLost, 0
	lds	si, pendingOut
	mov	[si], ax
	lds	si, lostOut
	mov	[si], bx
	popf
	mov	result, 0
	mov	ax, result
	ret
grGetEventStatus endp

; Use a buffer of the caller's for the queue. A null address or a size of zero goes back to
; the built-in queue. Returns -4023 while events are being collected and -2 if the buffer
; is too small for one event. Any waiting events are dropped.
grSetEventBuffer proc far uses ds es si di, bufferSegment:word, bufferOffset:word, bufferSize:word
	local	result:word
	LoadData
	test	grEqMask, -1
	je	CheckBuffer
	mov	result, -4023
	jmp	short SetEventBufferExit
CheckBuffer:
	mov	ax, bufferSize
	or	ax, ax
	je	UseBuiltIn
	mov	bx, bufferSegment
	or	bx, bufferOffset
	je	UseBuiltIn
	xor	dx, dx
	mov	cx, EVENT_SIZE
	div	cx
	or	ax, ax
	jne	UseCallerBuffer
	mov	result, -2
	jmp	short SetEventBufferExit
UseCallerBuffer:
	mov	queueCapacity, ax
	mov	dx, bufferSegment
	mov	ax, bufferOffset
	mov	bx, ax
	add	bx, bufferSize
	sub	bx, EVENT_SIZE
	mov	queueLast, bx
	jmp	short ResetQueue
UseBuiltIn:
	mov	dx, ds
	mov	ax, offset builtInQueue
	mov	queueLast, offset builtInLast
	mov	queueCapacity, BUILT_IN_EVENTS
ResetQueue:
	mov	queueStart, ax
	mov	queueSegment, dx
	mov	queueRead, ax
	mov	queueWrite, ax
	xor	ax, ax
	mov	queueCount, ax
	mov	queueLost, ax
	mov	result, 0
SetEventBufferExit:
	mov	ax, result
	ret
grSetEventBuffer endp

; Remove the oldest event and copy it to the caller. Returns -4020 if there is none.
grGetEvent proc far uses ds es si di, eventOut:dword
	local	result:word
	LoadData
	test	queueCount, -1
	jne	CopyEvent
	mov	result, -4020
	jmp	short GetEventExit
CopyEvent:
	push	ds
	mov	si, queueRead
	mov	ds, queueSegment
	les	di, eventOut
	mov	cx, EVENT_SIZE/2
	cld
	rep movsw
	pop	ds
	mov	si, queueRead
	add	si, EVENT_SIZE
	cmp	si, queueLast
	jbe	AdvanceRead
	mov	si, queueStart
AdvanceRead:
	mov	queueRead, si
	dec	queueCount
	mov	result, 0
GetEventExit:
	mov	ax, result
	ret
grGetEvent endp

; Add an event to the queue. The time, in BIOS timer ticks since midnight, is written into
; the caller's copy first. Returns -4021 and counts the event as lost if the queue is full.
grSetEvent proc far uses ds es si di, event:dword
	local	result:word
	LoadData
	pushf
	cli
	mov	cx, queueCount
	cmp	cx, queueCapacity
	jb	StampEvent
	popf
	mov	result, -4021
	inc	queueLost
	jmp	short SetEventExit
StampEvent:
	mov	ax, BIOS_DATA
	mov	es, ax
	mov	bx, es:[biosTicks]
	mov	ax, es:[biosTicks+2]
	mov	si, queueWrite
	mov	di, si
	add	si, EVENT_SIZE
	cmp	si, queueLast
	jbe	AdvanceWrite
	mov	si, queueStart
AdvanceWrite:
	mov	queueWrite, si
	inc	queueCount
	popf
	push	ds
	mov	es, queueSegment
	lds	si, event
	mov	[si+eventTime], bx
	mov	[si+eventTime+2], ax
	mov	cx, EVENT_SIZE/2
	cld
	rep movsw
	pop	ds
	mov	result, 0
SetEventExit:
	mov	ax, result
	ret
grSetEvent endp

; Wait for an event and return it. The interrupt handlers fill the queue meanwhile, so with
; no events selected this never returns.
grWaitEvent proc far uses ds es si di, eventSegment:word, eventOffset:word
	local	result:word
	LoadData
WaitForEvent:
	test	queueCount, -1
	je	WaitForEvent
	push	eventSegment
	push	eventOffset
	call	grGetEvent
	mov	result, ax
	mov	ax, result
	ret
grWaitEvent endp

; Copy an event without removing it. Position 0 is the oldest. Returns -4022 if there are
; not that many events.
grPeekEvent proc far uses ds es si di, eventOut:dword, position:word
	local	result:word
	LoadData
	mov	cx, position
	cmp	cx, queueCount
	jb	FindEvent
	mov	result, -4022
	jmp	short PeekEventExit
FindEvent:
	les	di, eventOut
	mov	dx, queueLast
	mov	ax, queueStart
	mov	si, queueRead
	mov	ds, queueSegment
	or	cx, cx
	je	CopyPeek
SkipEvent:
	add	si, EVENT_SIZE
	cmp	si, dx
	jbe	SkipNext
	mov	si, ax
SkipNext:
	loop	SkipEvent
CopyPeek:
	mov	cx, EVENT_SIZE/2
	cld
	rep movsw
	mov	result, 0
PeekEventExit:
	mov	ax, result
	ret
grPeekEvent endp

; Drop all waiting events. The lost count is kept.
grClearEvents proc far uses ds es si di
	local	result:word
	LoadData
	xor	ax, ax
	; Stop the mouse handler from adding events while the queue is emptied.
	xchg	grEqMask, ax
	mov	bx, queueStart
	mov	queueCount, 0
	mov	queueRead, bx
	mov	queueWrite, bx
	mov	grEqMask, ax
	mov	result, 0
	mov	ax, result
	ret
grClearEvents endp

; Called on every timer tick. Move up to two keystrokes from the BIOS keyboard buffer to
; the event queue, then go on to the previous handler. The name is ours.
keyEvent	equ	<[bp-0Eh]>
keyEventKey	equ	<[bp-0Ch]>
keyEventState	equ	<[bp-0Ah]>
keyEventButtons	equ	<[bp-9]>
keyEventX	equ	<[bp-8]>
keyEventY	equ	<[bp-6]>

TimerTick proc near
	push	ax
	push	bx
	push	cx
	push	di
	push	si
	push	ds
	push	es
	mov	cx, 2
NextKey::
	mov	ax, BIOS_DATA
	mov	es, ax
	mov	di, es:[biosKeyRead]
	cmp	di, es:[biosKeyWrite]
	je	TimerTickExit
	LoadData
	mov	si, di
	inc	si
	inc	si
	cmp	si, es:[biosKeyEnd]
	jb	TakeKey
	mov	si, es:[biosKeyStart]
TakeKey:
	mov	es:[biosKeyRead], si
	; Build the event on the stack.
	push	bp
	mov	bp, sp
	sub	sp, EVENT_SIZE
	mov	word ptr keyEvent, KEYBOARD_EVENTS
	call	grGetMouseButtons
	; The high byte of this store falls in the X field, which is filled in next.
	mov	keyEventButtons, ax
	mov	ax, grCurX
	mov	keyEventX, ax
	mov	ax, grCurY
	mov	keyEventY, ax
	mov	al, es:[biosShift]
	mov	keyEventState, al
	mov	ax, es:[di]
	mov	keyEventKey, ax
	push	cx
	push	ss
	mov	ax, bp
	longax	sub, EVENT_SIZE
	push	ax
	call	grSetEvent
	pop	cx
	mov	sp, bp
	pop	bp
	loop	NextKey
TimerTickExit::
	pop	es
	pop	ds
	pop	si
	pop	di
	pop	cx
	pop	bx
	pop	ax
	jmp	dword ptr cs:oldTimerOffset
	iret

; The previous handler. These are in the code segment because DS
; belongs to the interrupted program at that point.
oldTimerOffset	dw	0
oldTimerSegment	dw	0
TimerTick endp
	end
