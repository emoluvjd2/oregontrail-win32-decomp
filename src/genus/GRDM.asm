; The mouse and its cursor.
;
; Genus normally draws the cursor itself, so it also works in display modes that the mouse
; driver does not support. The driver reports each movement to MouseHandler, which
; interrupts the program. grSetMouseMode can leave the drawing to the driver instead.

	.model large, pascal
	include genus.inc
	extrn grSetEvent:far
	extrn gxDisplayVirtual:far
	extrn gxGetDispStruc:far
	extrn gxModeCheck:far
	extrn gxSetVirtualHeader:far
	extrn gxVirtualDisplay:far
	extrn gxVirtualVirtual:far
	.data
	extrn grEqMask:word
	extrn gxChipSet:word
	extrn gxDisp:word
	extrn gxKDisp:word
	extrn gxPage:word
	public grCurX
	public grCurY
	public grHotX
	public grHotY

; The position of the mouse, and the point of the cursor picture that marks it.
grCurX	dw	0
grCurY	dw	0
grHotX	dw	0
grHotY	dw	0

inHandler	dw	0			; 1 while MouseHandler runs
	dw	-1			; not used
showCount	dw	-1			; 0 when shown, below zero when hidden
tracking	dw	0			; 1 if the cursor follows the mouse
mousePresent	dw	0
hasVga	dw	0
cursorShape	dw	0
cursorColor	dw	15
builtDisplay	dw	-1			; the display the cursor pictures were made for
motionX	dw	0			; movement since grGetMouseMotion was last called
motionY	dw	0

; Where the cursor was last drawn, and its size less one.
drawnX	dw	0
drawnY	dw	0
cursorLastX	dw	15
cursorLastY	dw	15

; Used by MoveCursor. The box runs from the top left of the old and new cursors together
; to the bottom right. boxRight and boxBottom are where the last cursor starts, not ends.
oldOffsetX	dw	-1
oldOffsetY	dw	-1
newOffsetX	dw	-1
newOffsetY	dw	-1
distanceX	dw	-1
distanceY	dw	-1
boxLeft	dw	-1
boxTop	dw	-1
boxRight	dw	-1
boxBottom	dw	-1

; Each button has a count of presses and the position of the last one, then the same for
; releases. The order is left, middle, right. Nothing updates the middle button.
leftPresses	dw	0
leftPressX	dw	0
leftPressY	dw	0
middlePresses	dw	0, 0, 0
rightPresses	dw	0
rightPressX	dw	0
rightPressY	dw	0
leftReleases	dw	0
leftReleaseX	dw	0
leftReleaseY	dw	0
middleReleases	dw	0, 0, 0
rightReleases	dw	0
rightReleaseX	dw	0
rightReleaseY	dw	0
BUTTON_RECORD_SIZE	equ	6

spareX	dw	16			; only set, never read
spareY	dw	16

boundsLeft	dw	-1
boundsTop	dw	-1
boundsRight	dw	-1
boundsBottom	dw	-1

; The protected area is a part of the screen where the cursor must not be drawn. The hide
; area is larger by the size of the cursor, so the cursor misses the protected area
; whenever the mouse is outside the hide area.
protectOn	dw	0
cursorCovered	dw	0			; 1 if the mouse was in the hide area
hideLeft	dw	-1
hideTop	dw	-1
hideRight	dw	-1
hideBottom	dw	-1
protectLeft	dw	-1
protectTop	dw	-1
protectRight	dw	-1
protectBottom	dw	-1

mouseMode	dw	1			; 1: Genus draws the cursor, 0: the driver does

; Image headers and their pixels, with room for 8 bits per pixel. A cursor is drawn by
; keeping the pixels of clearImage with AND and adding shapeImage with OR. underImage holds
; what the cursor covers. workImage is where a new picture is put together.
clearImage	db	128 dup (0)
shapeImage	db	128 dup (0)
underImage	db	128 dup (0)
workImage	db	128 dup (0)
clearPixels	db	16*16 dup (0)
shapePixels	db	16*16 dup (0)
underPixels	db	16*16 dup (0)
workPixels	db	32*32 dup (0)

; The state of the video card while the cursor is drawn.
savedWriteMode	db	0
savedBitMask	db	0
savedReadPlane	db	0
savedRotate	db	0
savedColorCare	db	0
savedPlaneMask	db	0
savedEnableSet	db	0
savedBank	db	0
savedBank2	db	0
savedMiscOutput	db	0, 0
savedModeCheck	dw	0

; MouseHandler switches to its own stack, which ends at savedSP.
	db	513 dup (0)
savedSP	dw	0
savedSS	dw	0
eventBits	dw	0
eventButtons	dw	0

; The cursor shapes. Each has the column and row of its hot spot, then two pictures. A 1 in
; the first keeps the screen and a 0 makes it color 0. A 1 in the second adds the cursor color.
SHAPE_SIZE	equ	68
LAST_SHAPE	equ	9
cursorShapes	label word
	; 0: arrow
	dw	0, 0
	dw	0011111111111111b
	dw	0001111111111111b
	dw	0000111111111111b
	dw	0000011111111111b
	dw	0000001111111111b
	dw	0000000111111111b
	dw	0000000011111111b
	dw	0000000001111111b
	dw	0000000000111111b
	dw	0000000000011111b
	dw	0000000111111111b
	dw	0001000011111111b
	dw	0011000011111111b
	dw	0111100001111111b
	dw	1111100001111111b
	dw	1111110001111111b

	dw	0000000000000000b
	dw	0100000000000000b
	dw	0110000000000000b
	dw	0111000000000000b
	dw	0111100000000000b
	dw	0111110000000000b
	dw	0111111000000000b
	dw	0111111100000000b
	dw	0111111110000000b
	dw	0111110000000000b
	dw	0110110000000000b
	dw	0100011000000000b
	dw	0000011000000000b
	dw	0000001100000000b
	dw	0000001100000000b
	dw	0000000000000000b

	; 1: check mark
	dw	6, 15
	dw	1111111111111111b
	dw	1111111111111111b
	dw	1111111111111111b
	dw	1111111111111111b
	dw	1111111111111000b
	dw	1111111111110000b
	dw	1111111111100001b
	dw	1111111111000011b
	dw	1111111110000111b
	dw	1111111100001111b
	dw	0000111000011111b
	dw	0000010000111111b
	dw	1000000001111111b
	dw	1110000011111111b
	dw	1111000111111111b
	dw	1111101111111111b

	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000110b
	dw	0000000000001100b
	dw	0000000000011000b
	dw	0000000000110000b
	dw	0000000001100000b
	dw	0000000011000000b
	dw	0111000110000000b
	dw	0001101100000000b
	dw	0000111000000000b
	dw	0000010000000000b
	dw	0000000000000000b

	; 2: plus sign
	dw	8, 8
	dw	1111111111111111b
	dw	1111110001111111b
	dw	1111110001111111b
	dw	1111110001111111b
	dw	1111110001111111b
	dw	1111110001111111b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	1111110001111111b
	dw	1111110001111111b
	dw	1111110001111111b
	dw	1111110001111111b
	dw	1111110001111111b
	dw	1111111111111111b
	dw	1111111111111111b

	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000100000000b
	dw	0000000100000000b
	dw	0000000100000000b
	dw	0000000100000000b
	dw	0000000100000000b
	dw	0111111111111100b
	dw	0000000100000000b
	dw	0000000100000000b
	dw	0000000100000000b
	dw	0000000100000000b
	dw	0000000100000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b

	; 3: square
	dw	8, 8
	dw	1111111111111111b
	dw	1111111111111111b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0001111111111000b
	dw	0001111111111000b
	dw	0001111111111000b
	dw	0001111111111000b
	dw	0001111111111000b
	dw	0001111111111000b
	dw	0001111111111000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	1111111111111111b

	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0111111111111110b
	dw	0100000000000010b
	dw	0100000000000010b
	dw	0100000000000010b
	dw	0100000000000010b
	dw	0100000000000010b
	dw	0100000000000010b
	dw	0100000000000010b
	dw	0100000000000010b
	dw	0100000000000010b
	dw	0111111111111110b
	dw	0000000000000000b
	dw	0000000000000000b

	; 4: hand pointing right
	dw	16, 8
	dw	1111111111111111b
	dw	1111000111111111b
	dw	1110000011111111b
	dw	1100000011111111b
	dw	1000000111111111b
	dw	0000000000000001b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000001b
	dw	0000000000001111b
	dw	0000000000011111b
	dw	0000000000011111b
	dw	0000000000111111b
	dw	1000000000111111b
	dw	1100000000111111b

	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000111000000000b
	dw	0001001000000000b
	dw	0010010000000000b
	dw	0100110000000000b
	dw	0100111111111110b
	dw	0101000000000001b
	dw	0110111111111110b
	dw	0100100000100000b
	dw	0100111111100000b
	dw	0100100001000000b
	dw	0100111111000000b
	dw	0110100010000000b
	dw	0011111110000000b
	dw	0000000000000000b

	; 5: hand pointing up
	dw	8, 0
	dw	1111110001111111b
	dw	1111100000111111b
	dw	1111100000111111b
	dw	1111100000111111b
	dw	1111100000011111b
	dw	1111100000000111b
	dw	1111100000000000b
	dw	1111100000000000b
	dw	1100100000000000b
	dw	1000000000000000b
	dw	1000000000000000b
	dw	1000000000000000b
	dw	1100000000000000b
	dw	1110000000000000b
	dw	1111000000000001b
	dw	1111100000000011b

	dw	0000000100000000b
	dw	0000001010000000b
	dw	0000001010000000b
	dw	0000001010000000b
	dw	0000001010000000b
	dw	0000001011100000b
	dw	0000001010111000b
	dw	0000001010101110b
	dw	0000001010101010b
	dw	0011001010101010b
	dw	0010111010101010b
	dw	0010011010101010b
	dw	0001000000000010b
	dw	0000100000000110b
	dw	0000011111111100b
	dw	0000000000000000b

	; 6: open hand
	dw	8, 8
	dw	1111111000111111b
	dw	1111000000001111b
	dw	1111000000000111b
	dw	1111000000000011b
	dw	1111000000000001b
	dw	1111000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	1000000000000001b
	dw	1100000000000001b
	dw	1100000000000001b
	dw	1110000000000011b
	dw	1111000000000111b
	dw	1111100000001111b

	dw	0000000000000000b
	dw	0000000111000000b
	dw	0000011101110000b
	dw	0000010101010000b
	dw	0000010101011100b
	dw	0000010101010100b
	dw	0000010101010100b
	dw	0111010101010100b
	dw	0101010101010100b
	dw	0100111111111100b
	dw	0010100000000100b
	dw	0001000000000100b
	dw	0001100000001100b
	dw	0000110000011000b
	dw	0000011111110000b
	dw	0000000000000000b

	; 7: question mark in a disk
	dw	8, 8
	dw	1111111111111111b
	dw	1110000000001111b
	dw	1100000000000111b
	dw	1000000000000011b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	1000000000000011b
	dw	1100000000000111b
	dw	1110000000001111b

	dw	0000000000000000b
	dw	0000000000000000b
	dw	0001111111110000b
	dw	0011111111111000b
	dw	0111100000111100b
	dw	0111001110011100b
	dw	0111001110011100b
	dw	0111111100111100b
	dw	0111111001111100b
	dw	0111111001111100b
	dw	0111111111111100b
	dw	0111111001111100b
	dw	0111111001111100b
	dw	0011111111111000b
	dw	0001111111110000b
	dw	0000000000000000b

	; 8: hourglass
	dw	8, 8
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	1000000000000001b
	dw	0000000000000000b
	dw	0000000000000000b
	dw	0000000000000000b

	dw	0000000000000000b
	dw	0111111111111110b
	dw	0010000000000100b
	dw	0011100000011100b
	dw	0010111001110100b
	dw	0010011111100100b
	dw	0010001111000100b
	dw	0010000000000100b
	dw	0010000110000100b
	dw	0010001001000100b
	dw	0010010000100100b
	dw	0010100110010100b
	dw	0011001111001100b
	dw	0010011111100100b
	dw	0111111111111110b
	dw	0000000000000000b

	; 9: the slot for a shape of the caller's
	dw	8, 8
	dw	1000000000000011b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	0000000000000001b
	dw	1000000000000011b

	dw	0111111111111100b
	dw	1000000000000010b
	dw	1000100100010010b
	dw	1001000100010010b
	dw	1011100100111010b
	dw	1011101110111010b
	dw	1001001110010010b
	dw	1001001110010010b
	dw	1001001110111010b
	dw	1001001110010010b
	dw	1001001110010010b
	dw	1011101110111010b
	dw	1011101110111010b
	dw	1001001110010010b
	dw	1001001110010010b
	dw	0111111111111100b

; Values of gxChipSet.
TSENG3000	equ	1
PARADISE	equ	2
VIDEO7		equ	3
ATI		equ	4
TSENG4000	equ	5
TRIDENT		equ	6
VESA		equ	7

; Ports of the VGA sequencer and graphics controller. A register is selected by writing its
; number to the port, and its value is at the next port.
SEQUENCER	equ	3C4h
GRAPHICS_PORT	equ	3CEh

; What the mouse driver reports, and the same bits in an event.
MOUSE_MOVED	equ	1
LEFT_PRESSED	equ	2
LEFT_RELEASED	equ	4
RIGHT_PRESSED	equ	8
RIGHT_RELEASED	equ	10h
ALL_MOUSE	equ	1Fh

	.code
	public grDisplayMouse
	public grGetMouseBounds
	public grGetMouseButtons
	public grGetMouseMask
	public grGetMouseMotion
	public grGetMousePos
	public grGetMousePresses
	public grGetMouseProtect
	public grGetMouseReleases
	public grGetMouseStyle
	public grInitMouse
	public grProtectMouse
	public grSetMouseBounds
	public grSetMouseMask
	public grSetMouseMode
	public grSetMousePos
	public grSetMouseProtect
	public grSetMouseStyle
	public grStopMouse
	public grTrackMouse

mouseEvent	equ	<[bp-0Eh]>
mouseEventKey	equ	<[bp-0Ch]>
mouseEventState	equ	<[bp-0Ah]>
mouseEventButtons	equ	<[bp-9]>
mouseEventX	equ	<[bp-8]>
mouseEventY	equ	<[bp-6]>

; The mouse driver calls this when the mouse moves or a button changes. AX says what
; happened, BX has the buttons that are down, and SI and DI the movement. It counts presses,
; moves the cursor and puts the event in the queue. A call that arrives while this is still
; busy is ignored. The name is ours.
;
; Positions come from grCurX and grCurY. They do not change while the driver draws the
; cursor, so the positions kept with presses and releases are then out of date.
MouseHandler proc far
	push	ax
	LoadData
	pop	ax
	mov	eventBits, ax
	mov	eventButtons, bx
	mov	ax, 1
	xchg	inHandler, ax
	or	ax, ax
	je	HandlerFree
	jmp	HandlerExit
HandlerFree:
	mov	ax, ss
	mov	savedSS, ax
	mov	savedSP, sp
	mov	ax, ds
	mov	ss, ax
	; The interrupted program may have little stack left.
	mov	sp, offset savedSP
	mov	ax, eventBits
	test	ax, ALL_MOUSE-MOUSE_MOVED
	je	CheckMovement
	mov	cx, grCurX
	mov	dx, grCurY
	test	ax, RIGHT_RELEASED
	je	CheckRightPress
	inc	rightReleases
	mov	rightReleaseX, cx
	mov	rightReleaseY, dx
CheckRightPress:
	test	ax, RIGHT_PRESSED
	je	CheckLeftRelease
	inc	rightPresses
	mov	rightPressX, cx
	mov	rightPressY, dx
CheckLeftRelease:
	test	ax, LEFT_RELEASED
	je	CheckLeftPress
	inc	leftReleases
	mov	leftReleaseX, cx
	mov	leftReleaseY, dx
CheckLeftPress:
	test	ax, LEFT_PRESSED
	je	CheckMovement
	inc	leftPresses
	mov	leftPressX, cx
	mov	leftPressY, dx
CheckMovement:
	test	ax, MOUSE_MOVED
	je	QueueEvent
	; Reading the driver's movement counters resets them, so SI and DI start from zero on
	; the next call.
	mov	ax, 0Bh
	int	33h
	add	motionX, si
	add	motionY, di
	add	si, grCurX
	add	di, grCurY
	cmp	mouseMode, 0
	je	QueueEvent
	call	SetPosition
	cmp	tracking, 1
	jne	QueueEvent
	call	MoveCursor
QueueEvent:
	mov	ax, eventBits
	and	ax, ALL_MOUSE
	and	ax, grEqMask
	je	HandlerDone
	; Build the event on the stack.
	push	bp
	mov	bp, sp
	sub	sp, EVENT_SIZE
	mov	mouseEvent, ax
	mov	ax, eventButtons
	; The high byte of this store falls in the X field, which is filled in next.
	mov	mouseEventButtons, ax
	lea	ax, mouseEventX
	push	ss
	push	ax
	lea	ax, mouseEventY
	push	ss
	push	ax
	call	grGetMousePos
	mov	ax, 40h
	mov	es, ax
	mov	al, es:[17h]
	mov	mouseEventState, al
	xor	ax, ax
	mov	mouseEventKey, ax
	push	ss
	mov	ax, bp
	sub	ax, EVENT_SIZE
	push	ax
	call	grSetEvent
	mov	sp, bp
	pop	bp
HandlerDone:
	mov	inHandler, 0
	mov	ax, savedSS
	mov	ss, ax
	mov	sp, savedSP
HandlerExit:
	retf
MouseHandler endp

; Make the cursor pictures for the current display from the chosen shape and color. The
; shapes have one bit per pixel. The name is ours.
BuildCursor proc far uses ds es si di
	local	result:word
	local	colorBits:word
	LoadData
	mov	ax, 0
	push	ax
	push	ds
	mov	ax, offset shapeImage
	push	ax
	push	ds
	mov	ax, offset shapePixels
	push	ax
	mov	ax, gxDisp
	push	ax
	mov	ax, 10h
	push	ax
	push	ax
	call	gxSetVirtualHeader
	mov	ax, 0
	push	ax
	push	ds
	mov	ax, offset clearImage
	push	ax
	push	ds
	mov	ax, offset clearPixels
	push	ax
	mov	ax, gxDisp
	push	ax
	mov	ax, 10h
	push	ax
	push	ax
	call	gxSetVirtualHeader
	mov	ax, 0
	push	ax
	push	ds
	mov	ax, offset underImage
	push	ax
	push	ds
	mov	ax, offset underPixels
	push	ax
	mov	ax, gxDisp
	push	ax
	mov	ax, 10h
	push	ax
	push	ax
	call	gxSetVirtualHeader
	mov	ax, 0
	push	ax
	push	ds
	mov	ax, offset workImage
	push	ax
	push	ds
	mov	ax, offset workPixels
	push	ax
	mov	ax, gxDisp
	push	ax
	mov	ax, 20h
	push	ax
	push	ax
	call	gxSetVirtualHeader
	mov	si, offset shapeImage
	mov	al, [si+imgPlanes]
	mov	bl, [si+imgBitsPerPixel]
	mul	bl
	push	ax
	mov	si, offset cursorShapes
	mov	ax, cursorShape
	mov	bx, SHAPE_SIZE
	mul	bx
	add	si, ax
	mov	ax, [si]
	mov	grHotX, ax
	mov	ax, [si+2]
	mov	grHotY, ax
	add	si, 4
	mov	ax, @data
	mov	es, ax
	mov	di, offset clearPixels
	pop	ax
	cmp	ax, 1
	jbe	OneBitCursor
	cmp	ax, 2
	jbe	TwoBitCursor
	cmp	ax, 4
	jne	GoToByteCursor
	jmp	PlanarCursor
GoToByteCursor:
	jmp	ByteCursor
	; One bit per pixel. A row is a word in the table, and swapping its bytes puts the
	; leftmost pixel first in memory.
OneBitCursor:
	cld
	mov	cx, 10h
OneBitClear:
	mov	ax, [si]
	xchg	ah, al
	stosw
	inc	si
	inc	si
	loop	OneBitClear
	mov	ax, @data
	mov	es, ax
	mov	di, offset shapePixels
	cld
	mov	cx, 10h
OneBitShape:
	mov	ax, [si]
	xchg	ah, al
	stosw
	inc	si
	inc	si
	loop	OneBitShape
	jmp	CursorBuilt
	; Two bits per pixel. Each bit becomes two.
TwoBitCursor:
	cld
	mov	dx, 10h
TwoBitClearRow:
	push	dx
	mov	bx, [si]
	mov	cx, 10h
	xor	dx, dx
	xor	ax, ax
TwoBitClearPixel:
	shl	dx, 1
	rcl	ax, 1
	shl	dx, 1
	rcl	ax, 1
	rol	bx, 1
	jae	TwoBitClearNext
	or	dx, 3
TwoBitClearNext:
	loop	TwoBitClearPixel
	xchg	ah, al
	stosw
	mov	ax, dx
	xchg	ah, al
	stosw
	inc	si
	inc	si
	pop	dx
	dec	dx
	jne	TwoBitClearRow
	mov	ax, @data
	mov	es, ax
	mov	di, offset shapePixels
	cld
	mov	dx, 10h
	mov	ax, cursorColor
	and	ax, 3
	mov	colorBits, ax
TwoBitShapeRow:
	push	dx
	mov	bx, [si]
	mov	cx, 10h
	xor	dx, dx
	xor	ax, ax
TwoBitShapePixel:
	shl	dx, 1
	rcl	ax, 1
	shl	dx, 1
	rcl	ax, 1
	rol	bx, 1
	jae	TwoBitShapeNext
	or	dx, colorBits
TwoBitShapeNext:
	loop	TwoBitShapePixel
	xchg	ah, al
	stosw
	mov	ax, dx
	xchg	ah, al
	stosw
	inc	si
	inc	si
	pop	dx
	dec	dx
	jne	TwoBitShapeRow
	jmp	CursorBuilt
	; Four planes. Each row is stored once per plane, and the shape goes only in the planes
	; of its color.
PlanarCursor:
	cld
	mov	dx, 10h
PlanarClearRow:
	mov	cx, 4
	mov	ax, [si]
	xchg	ah, al
	rep stosw
	inc	si
	inc	si
	dec	dx
	jne	PlanarClearRow
	mov	ax, @data
	mov	es, ax
	mov	di, offset shapePixels
	cld
	mov	dx, 10h
PlanarShapeRow:
	mov	cx, 4
	mov	bx, cursorColor
PlanarShapePlane:
	mov	ax, [si]
	xchg	ah, al
	ror	bl, 1
	jb	PlanarShapeStore
	xor	ax, ax
PlanarShapeStore:
	mov	es:[di], ax
	inc	di
	inc	di
	loop	PlanarShapePlane
	inc	si
	inc	si
	dec	dx
	jne	PlanarShapeRow
	jmp	short CursorBuilt
	; One byte per pixel.
ByteCursor:
	cld
	mov	dx, 10h
ByteClearRow:
	mov	cx, 10h
	mov	ax, [si]
ByteClearPixel:
	rol	ax, 1
	jae	ByteClearZero
	mov	byte ptr es:[di], 0FFh
	jmp	short ByteClearNext
ByteClearZero:
	mov	byte ptr es:[di], 0
ByteClearNext:
	inc	di
	loop	ByteClearPixel
	inc	si
	inc	si
	dec	dx
	jne	ByteClearRow
	mov	ax, @data
	mov	es, ax
	mov	di, offset shapePixels
	cld
	mov	dx, 10h
	mov	bx, cursorColor
ByteShapeRow:
	mov	cx, 10h
	mov	ax, [si]
ByteShapePixel:
	rol	ax, 1
	jae	ByteShapeZero
	mov	es:[di], bl
	jmp	short ByteShapeNext
ByteShapeZero:
	mov	byte ptr es:[di], 0
ByteShapeNext:
	inc	di
	loop	ByteShapePixel
	inc	si
	inc	si
	dec	dx
	jne	ByteShapeRow
CursorBuilt:
	mov	ax, gxDisp
	mov	builtDisplay, ax
	mov	result, 0
	mov	ax, result
	ret
BuildCursor endp

; Save the 16 by 16 pixels at column SI, row DI, then draw the cursor there. It is put
; together in memory first so it does not flicker. The name is ours.
DrawCursor proc near
	mov	ax, si
	mov	bx, di
	push	ax
	push	bx
	add	ax, cursorLastX
	add	bx, cursorLastY
	push	ax
	push	bx
	push	gxPage
	push	ds
	mov	ax, offset underImage
	push	ax
	xor	ax, ax
	push	ax
	push	ax
	call	gxDisplayVirtual
	push	ds
	mov	ax, offset underImage
	push	ax
	xor	bx, bx
	push	bx
	push	bx
	mov	ax, cursorLastX
	push	ax
	mov	ax, cursorLastY
	push	ax
	push	ds
	mov	ax, offset workImage
	push	ax
	push	bx
	push	bx
	push	bx
	call	gxVirtualVirtual
	push	ds
	mov	ax, offset clearImage
	push	ax
	xor	bx, bx
	push	bx
	push	bx
	mov	ax, cursorLastX
	push	ax
	mov	ax, cursorLastY
	push	ax
	push	ds
	mov	ax, offset workImage
	push	ax
	push	bx
	push	bx
	mov	ax, 1
	push	ax
	call	gxVirtualVirtual
	push	ds
	mov	ax, offset shapeImage
	push	ax
	xor	bx, bx
	push	bx
	push	bx
	mov	ax, cursorLastX
	push	ax
	mov	ax, cursorLastY
	push	ax
	push	ds
	mov	ax, offset workImage
	push	ax
	push	bx
	push	bx
	mov	ax, 2
	push	ax
	call	gxVirtualVirtual
	push	ds
	mov	ax, offset workImage
	push	ax
	xor	bx, bx
	push	bx
	push	bx
	mov	ax, si
	mov	bx, di
	push	ax
	push	bx
	add	ax, cursorLastX
	add	bx, cursorLastY
	push	ax
	push	bx
	push	gxPage
	call	gxVirtualDisplay
	mov	drawnX, si
	mov	drawnY, di
	ret
DrawCursor endp

; Put back the pixels under the cursor. The name is ours.
EraseCursor proc near
	push	ds
	mov	ax, offset underImage
	push	ax
	xor	ax, ax
	push	ax
	push	ax
	mov	ax, drawnX
	mov	bx, drawnY
	push	ax
	push	bx
	add	ax, cursorLastX
	add	bx, cursorLastY
	push	ax
	push	bx
	push	gxPage
	call	gxVirtualDisplay
	ret
EraseCursor endp

; Move the mouse to column SI, row DI, or to the nearest point within the bounds. Returns 1
; in AX if the cursor has to stay hidden there. The name is ours.
SetPosition proc near
	cmp	si, boundsLeft
	jge	ClampRight
	mov	si, boundsLeft
	jmp	short ClampTop
ClampRight:
	cmp	si, boundsRight
	jle	ClampTop
	mov	si, boundsRight
ClampTop:
	cmp	di, boundsTop
	jge	ClampBottom
	mov	di, boundsTop
	jmp	short StorePosition
ClampBottom:
	cmp	di, boundsBottom
	jle	StorePosition
	mov	di, boundsBottom
StorePosition:
	pushf
	cli
	mov	grCurX, si
	mov	grCurY, di
	popf
	call	InHideArea
	ret
SetPosition endp

; Redraw the cursor for the mouse at column SI, row DI. AX is the result of SetPosition or
; InHideArea. If the old and new cursor overlap, both changes are made in memory and copied
; to the screen at once. If the cursor is hidden, only AX is stored. The name is ours.
MoveCursor proc near
	sub	si, grHotX
	sub	di, grHotY
	cmp	showCount, 0
	je	CursorIsShown
	mov	cursorCovered, ax
	jmp	MoveCursorExit
CursorIsShown:
	push	ax
	xor	ax, ax
	push	ax
	call	gxModeCheck
	mov	savedModeCheck, ax
	test	byte ptr hasVga, 0FFh
	je	CompareCovered
	call	SaveVga
CompareCovered:
	pop	ax
	mov	bx, ax
	xchg	cursorCovered, bx
	or	ax, bx
	je	CompareColumns
	jmp	RedrawSeparately
CompareColumns:
	cmp	drawnX, si
	jg	MovedLeft
	mov	ax, si
	sub	ax, drawnX
	mov	distanceX, ax
	cmp	ax, cursorLastX
	jle	RightOverlaps
	jmp	RedrawSeparately
RightOverlaps:
	mov	newOffsetX, ax
	xor	ax, ax
	mov	oldOffsetX, ax
	mov	ax, drawnX
	mov	boxLeft, ax
	mov	boxRight, si
	jmp	short CompareRows
MovedLeft:
	mov	ax, drawnX
	sub	ax, si
	mov	distanceX, ax
	cmp	ax, cursorLastX
	jle	LeftOverlaps
	jmp	RedrawSeparately
LeftOverlaps:
	mov	oldOffsetX, ax
	xor	ax, ax
	mov	newOffsetX, ax
	mov	ax, drawnX
	mov	boxRight, ax
	mov	boxLeft, si
CompareRows:
	cmp	drawnY, di
	jg	MovedUp
	mov	ax, di
	sub	ax, drawnY
	mov	distanceY, ax
	cmp	ax, cursorLastY
	jle	DownOverlaps
	jmp	RedrawSeparately
DownOverlaps:
	mov	newOffsetY, ax
	xor	ax, ax
	mov	oldOffsetY, ax
	mov	ax, drawnY
	mov	boxTop, ax
	mov	boxBottom, di
	jmp	short RedrawTogether
MovedUp:
	mov	ax, drawnY
	sub	ax, di
	mov	distanceY, ax
	cmp	ax, cursorLastY
	jle	UpOverlaps
	jmp	RedrawSeparately
UpOverlaps:
	mov	oldOffsetY, ax
	xor	ax, ax
	mov	newOffsetY, ax
	mov	ax, drawnY
	mov	boxBottom, ax
	mov	boxTop, di
	; Read the box, put the old background back, save the new one and draw the cursor there.
RedrawTogether:
	xor	bx, bx
	push	boxLeft
	push	boxTop
	mov	ax, boxRight
	add	ax, cursorLastX
	push	ax
	mov	ax, boxBottom
	add	ax, cursorLastY
	push	ax
	push	gxPage
	push	ds
	mov	ax, offset workImage
	push	ax
	push	bx
	push	bx
	call	gxDisplayVirtual
	xor	bx, bx
	push	ds
	mov	ax, offset underImage
	push	ax
	push	bx
	push	bx
	push	cursorLastX
	push	cursorLastY
	push	ds
	mov	ax, offset workImage
	push	ax
	push	oldOffsetX
	push	oldOffsetY
	push	bx
	call	gxVirtualVirtual
	push	ds
	mov	ax, offset workImage
	push	ax
	mov	ax, newOffsetX
	mov	bx, newOffsetY
	push	ax
	push	bx
	add	ax, cursorLastX
	add	bx, cursorLastY
	push	ax
	push	bx
	xor	bx, bx
	push	ds
	mov	ax, offset underImage
	push	ax
	push	bx
	push	bx
	push	bx
	call	gxVirtualVirtual
	xor	bx, bx
	push	ds
	mov	ax, offset clearImage
	push	ax
	push	bx
	push	bx
	push	cursorLastX
	push	cursorLastY
	push	ds
	mov	ax, offset workImage
	push	ax
	push	newOffsetX
	push	newOffsetY
	mov	ax, 1
	push	ax
	call	gxVirtualVirtual
	xor	bx, bx
	push	ds
	mov	ax, offset shapeImage
	push	ax
	push	bx
	push	bx
	push	cursorLastX
	push	cursorLastY
	push	ds
	mov	ax, offset workImage
	push	ax
	push	newOffsetX
	push	newOffsetY
	mov	ax, 2
	push	ax
	call	gxVirtualVirtual
	xor	bx, bx
	push	ds
	mov	ax, offset workImage
	push	ax
	push	bx
	push	bx
	push	boxLeft
	push	boxTop
	mov	ax, boxRight
	add	ax, cursorLastX
	push	ax
	mov	ax, boxBottom
	add	ax, cursorLastY
	push	ax
	push	gxPage
	call	gxVirtualDisplay
	mov	drawnX, si
	mov	drawnY, di
	jmp	short RestoreCard
	; BX is 1 if the old cursor was not drawn because of the protected area.
RedrawSeparately:
	or	bx, bx
	jne	DrawNew
	call	EraseCursor
DrawNew:
	test	byte ptr cursorCovered, 0FFh
	jne	RestoreCard
	call	DrawCursor
RestoreCard:
	push	savedModeCheck
	call	gxModeCheck
	test	byte ptr hasVga, 0FFh
	je	MoveCursorExit
	call	RestoreVga
MoveCursorExit:
	ret
MoveCursor endp

; Clear the counts, allow the whole screen and hide the cursor. Genus puts it in the middle
; of the display. With the driver it goes to column 320, row 100. The name is ours.
ResetMouse proc near
	xor	ax, ax
	mov	inHandler, 0
	mov	builtDisplay, -1
	mov	showCount, -1
	mov	leftPresses, ax
	mov	middlePresses, ax
	mov	rightPresses, ax
	mov	leftReleases, ax
	mov	middleReleases, ax
	mov	rightReleases, ax
	mov	motionX, ax
	mov	motionY, ax
	mov	cursorLastX, 0Fh
	mov	cursorLastY, 0Fh
	mov	cursorCovered, ax
	mov	protectOn, ax
	mov	si, offset shapeImage
	mov	boundsLeft, ax
	mov	boundsTop, ax
	mov	ax, [si+imgDisplayWidth]
	dec	ax
	mov	boundsRight, ax
	mov	ax, [si+imgDisplayHeight]
	dec	ax
	mov	boundsBottom, ax
	cmp	mouseMode, 0
	jne	UseDisplayCenter
	mov	ax, 140h
	push	ax
	mov	ax, 64h
	push	ax
	jmp	short PlaceMouse
UseDisplayCenter:
	mov	ax, [si+imgDisplayWidth]
	shr	ax, 1
	push	ax
	mov	ax, [si+imgDisplayHeight]
	shr	ax, 1
	push	ax
PlaceMouse:
	call	grSetMousePos
	ret
ResetMouse endp

; Start the mouse. Returns 0, or -4002 if there is no driver or -4003 if there is no mouse.
; The cursor is set up in all cases and stays hidden until grDisplayMouse(1).
grInitMouse proc far uses ds es si di
	local	result:word
	LoadData
	call	CheckVga
	mov	hasVga, ax
	mov	al, 33h
	mov	ah, 35h
	int	21h
	mov	ax, es
	or	ax, bx
	je	NoDriver
	cmp	byte ptr es:[bx], 0CFh
	jne	ResetDriver
	; Interrupt 33h points nowhere, or to a routine that returns at once.
NoDriver:
	mov	result, -4002
	mov	mousePresent, 0
	jmp	short SetUpCursor
ResetDriver:
	mov	ax, 0
	int	33h
	or	ax, ax
	jne	MouseFound
	mov	result, -4003
	mov	mousePresent, 0
	jmp	short SetUpCursor
MouseFound:
	mov	result, 0
	mov	mousePresent, 1
SetUpCursor:
	mov	mouseMode, 1
	mov	tracking, 0
	mov	ax, 0
	push	ax
	mov	ax, 0Fh
	push	ax
	call	grSetMouseStyle
	call	ResetMouse
	cmp	mousePresent, 1
	jne	InitMouseExit
	push	dx
	mov	dx, cs
	mov	es, dx
	pop	dx
	mov	ax, 20h
	int	33h
	mov	ax, 0Ch
	mov	cx, ALL_MOUSE
	mov	dx, offset MouseHandler
	int	33h
InitMouseExit:
	mov	ax, result
	ret
grInitMouse endp

; Reset the mouse driver, which also stops its calls to MouseHandler.
grStopMouse proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, 0
	int	33h
	mov	result, 0
	mov	ax, result
	ret
grStopMouse endp

; Make the cursor follow the mouse (1) or stay where it is (any other value). Returns -4002
; if there is no mouse.
grTrackMouse proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	cmp	mousePresent, 1
	je	ChangeTracking
	mov	result, -4002
	jmp	short TrackMouseExit
ChangeTracking:
	mov	ax, enabled
	cmp	ax, 1
	jne	StopTracking
	mov	ax, 0
	push	ax
	call	grDisplayMouse
	mov	tracking, 1
	mov	ax, 1
	push	ax
	call	grDisplayMouse
	jmp	short TrackingDone
StopTracking:
	mov	tracking, 0
TrackingDone:
	mov	result, 0
TrackMouseExit:
	mov	ax, result
	ret
grTrackMouse endp

; Show (1) or hide (any other value) the cursor. Hides are counted, and the cursor
; returns after the same number of shows. Extra shows do nothing. A program hides the cursor while it draws.
grDisplayMouse proc far uses ds es si di, visible:word
	local	result:word
	LoadData
	cmp	mouseMode, 0
	jne	UseOwnCursor
	cmp	visible, 1
	jne	HideDriverCursor
	mov	ax, 1
	int	33h
	jmp	short DisplayMouseDone
HideDriverCursor:
	mov	ax, 2
	int	33h
	jmp	short DisplayMouseDone
UseOwnCursor:
	cmp	visible, 1
	je	ShowOwnCursor
	mov	ax, showCount
	mov	bx, ax
	dec	bx
	mov	showCount, bx
	or	ax, cursorCovered
	jne	DisplayMouseDone
	call	EraseCursor
	jmp	short DisplayMouseDone
ShowOwnCursor:
	cmp	showCount, 0
	je	DisplayMouseDone
	mov	si, grCurX
	mov	di, grCurY
	call	InHideArea
	mov	bx, showCount
	inc	bx
	push	bx
	or	bx, ax
	xchg	cursorCovered, ax
	or	bx, ax
	jne	StoreShowCount
	mov	ax, gxDisp
	cmp	ax, builtDisplay
	je	DrawAtMouse
	call	BuildCursor
DrawAtMouse:
	sub	si, grHotX
	sub	di, grHotY
	call	DrawCursor
StoreShowCount:
	pop	bx
	mov	showCount, bx
DisplayMouseDone:
	mov	result, 0
	mov	ax, result
	ret
grDisplayMouse endp

; Return the movement since the last call, in the units of the mouse rather than pixels, and
; start again from zero.
grGetMouseMotion proc far uses ds es si di, xOut:dword, yOut:dword
	local	result:word
	LoadData
	pushf
	cli
	mov	cx, motionX
	mov	dx, motionY
	xor	ax, ax
	mov	motionX, ax
	mov	motionY, ax
	popf
	les	di, xOut
	mov	es:[di], cx
	les	di, yOut
	mov	es:[di], dx
	mov	result, 0
	mov	ax, result
	ret
grGetMouseMotion endp

; Return the buttons that are down: 1 left, 2 right, 4 middle.
grGetMouseButtons proc far uses ds es si di
	local	result:word
	LoadData
	mov	ax, 3
	int	33h
	mov	result, bx
	mov	ax, result
	ret
grGetMouseButtons endp

; Return how often a button was pressed since the last call and where it was last pressed,
; then reset the count. The button is 1 for left, 4 for middle and anything else for right.
; The middle button always gives zero.
grGetMousePresses proc far uses ds es si di, button:word, countOut:dword, xOut:dword, yOut:dword
	local	result:word
	LoadData
	pushf
	cli
	mov	si, offset leftPresses
	mov	ax, button
	cmp	ax, 1
	je	CopyPresses
	add	si, BUTTON_RECORD_SIZE
	cmp	ax, 4
	je	CopyPresses
	add	si, BUTTON_RECORD_SIZE
CopyPresses:
	cld
	push	si
	les	di, countOut
	movsw
	les	di, xOut
	movsw
	les	di, yOut
	movsw
	pop	si
	mov	word ptr [si], 0
	popf
	mov	result, 0
	mov	ax, result
	ret
grGetMousePresses endp

; The same as grGetMousePresses, for releases.
grGetMouseReleases proc far uses ds es si di, button:word, countOut:dword, xOut:dword, yOut:dword
	local	result:word
	LoadData
	pushf
	cli
	mov	si, offset leftReleases
	mov	ax, button
	cmp	ax, 1
	je	CopyReleases
	add	si, BUTTON_RECORD_SIZE
	cmp	ax, 4
	je	CopyReleases
	add	si, BUTTON_RECORD_SIZE
CopyReleases:
	cld
	push	si
	les	di, countOut
	movsw
	les	di, xOut
	movsw
	les	di, yOut
	movsw
	pop	si
	mov	word ptr [si], 0
	popf
	mov	result, 0
	mov	ax, result
	ret
grGetMouseReleases endp

; Store two numbers that nothing in this module reads. No other routine here calls this. The
; name is ours.
SetSpareNumbers proc far uses ds es si di, newX:word, newY:word
	local	result:word
	LoadData
	pushf
	cli
	mov	ax, newX
	mov	spareX, ax
	mov	ax, newY
	mov	spareY, ax
	popf
	mov	result, 0
	mov	ax, result
	ret
SetSpareNumbers endp

; Return the area the mouse is kept in.
grGetMouseBounds proc far uses ds es si di, leftOut:dword, topOut:dword, rightOut:dword, bottomOut:dword
	local	result:word
	LoadData
	les	di, leftOut
	mov	ax, boundsLeft
	mov	es:[di], ax
	les	di, topOut
	mov	ax, boundsTop
	mov	es:[di], ax
	les	di, rightOut
	mov	ax, boundsRight
	mov	es:[di], ax
	les	di, bottomOut
	mov	ax, boundsBottom
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetMouseBounds endp

; Set the area the mouse is kept in. If Genus draws the cursor, a mouse outside the new area
; stays there until it moves.
grSetMouseBounds proc far uses ds es si di, left:word, top:word, right:word, bottom:word
	local	result:word
	LoadData
	mov	ax, 0
	push	ax
	call	grDisplayMouse
	mov	cx, left
	mov	boundsLeft, cx
	mov	ax, top
	mov	boundsTop, ax
	mov	dx, right
	mov	boundsRight, dx
	mov	ax, bottom
	mov	boundsBottom, ax
	cmp	mouseMode, 1
	je	ShowAgain
	mov	ax, 7
	int	33h
	mov	ax, 8
	mov	cx, top
	mov	dx, bottom
	int	33h
ShowAgain:
	mov	ax, 1
	push	ax
	call	grDisplayMouse
	mov	result, 0
	mov	ax, result
	ret
grSetMouseBounds endp

; Return the position of the mouse in pixels.
grGetMousePos proc far uses ds es si di, xOut:dword, yOut:dword
	local	result:word
	LoadData
	cmp	mouseMode, 0
	jne	ReadOwnPosition
	mov	ax, 3
	int	33h
	jmp	short StoreMousePos
ReadOwnPosition:
	pushf
	cli
	mov	cx, grCurX
	mov	dx, grCurY
	popf
StoreMousePos:
	les	di, xOut
	mov	es:[di], cx
	les	di, yOut
	mov	es:[di], dx
	mov	result, 0
	mov	ax, result
	ret
grGetMousePos endp

; Move the mouse to a position in pixels.
grSetMousePos proc far uses ds es si di, x:word, y:word
	local	result:word
	LoadData
	cmp	mouseMode, 1
	je	MoveOwnCursor
	mov	ax, 4
	mov	cx, x
	mov	dx, y
	int	33h
	jmp	short SetMousePosDone
MoveOwnCursor:
	mov	si, x
	mov	di, y
	call	SetPosition
	pushf
	cli
	cmp	showCount, 0
	jne	EnableInterrupts
	call	MoveCursor
EnableInterrupts:
	popf
SetMousePosDone:
	mov	result, 0
	mov	ax, result
	ret
grSetMousePos endp

; Return the number and color of the cursor shape.
grGetMouseStyle proc far uses ds es si di, shapeOut:dword, colorOut:dword
	local	result:word
	LoadData
	les	di, shapeOut
	mov	ax, cursorShape
	mov	es:[di], ax
	les	di, colorOut
	mov	ax, cursorColor
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetMouseStyle endp

; Choose a cursor shape (0 to 9) and its color. Returns -4004 for a bad number. Shape 0 is
; the arrow, 8 the hourglass and 9 the one meant for the caller to replace.
grSetMouseStyle proc far uses ds es si di, shape:word, color:word
	local	result:word
	LoadData
	mov	ax, shape
	cmp	ax, 0
	jl	BadStyle
	cmp	ax, LAST_SHAPE
	jle	ChangeStyle
BadStyle:
	mov	result, -4004
	jmp	short SetMouseStyleExit
ChangeStyle:
	mov	ax, 0
	push	ax
	call	grDisplayMouse
	mov	ax, shape
	mov	cursorShape, ax
	mov	ax, color
	mov	cursorColor, ax
	call	BuildCursor
	call	FindHideArea
	mov	ax, 1
	push	ax
	call	grDisplayMouse
	mov	result, 0
SetMouseStyleExit:
	mov	ax, result
	ret
grSetMouseStyle endp

; Copy a cursor shape: its hot spot, the 16 rows added in color and the 16 rows that keep
; the screen. Returns -4004 for a bad number.
grGetMouseMask proc far uses ds es si di, shape:word, hotXOut:dword, hotYOut:dword, shapeOut:dword, clearOut:dword
	local	result:word
	LoadData
	mov	ax, shape
	cmp	ax, 0
	jl	BadGetMask
	cmp	ax, LAST_SHAPE
	jle	CopyMaskOut
BadGetMask:
	mov	result, -4004
	jmp	short GetMouseMaskExit
CopyMaskOut:
	mov	bx, SHAPE_SIZE
	mul	bx
	mov	si, offset cursorShapes
	add	si, ax
	cld
	les	di, hotXOut
	movsw
	les	di, hotYOut
	movsw
	les	di, clearOut
	mov	cx, 10h
	rep movsw
	les	di, shapeOut
	mov	cx, 10h
	rep movsw
	mov	result, 0
GetMouseMaskExit:
	mov	ax, result
	ret
grGetMouseMask endp

; Replace a cursor shape. The parameters are the same as for grGetMouseMask. The change
; shows after grSetMouseStyle. Any of the ten shapes can be replaced.
grSetMouseMask proc far uses ds es si di, shape:word, hotX:word, hotY:word, shapeRows:dword, clearRows:dword
	local	result:word
	LoadData
	mov	ax, shape
	cmp	ax, 0
	jl	BadSetMask
	cmp	ax, LAST_SHAPE
	jle	CopyMaskIn
BadSetMask:
	mov	result, -4004
	jmp	short SetMouseMaskExit
CopyMaskIn:
	mov	bx, SHAPE_SIZE
	mul	bx
	mov	di, offset cursorShapes
	add	di, ax
	mov	ax, @data
	mov	es, ax
	cld
	mov	ax, hotX
	mov	es:[di], ax
	mov	ax, hotY
	mov	es:[di+2], ax
	add	di, 4
	lds	si, clearRows
	mov	cx, 10h
	rep movsw
	lds	si, shapeRows
	mov	cx, 10h
	rep movsw
	mov	result, 0
SetMouseMaskExit:
	mov	ax, result
	ret
grSetMouseMask endp

; Choose who draws the cursor: the mouse driver (0) or Genus (any other value). Without a
; mouse it is always Genus. Returns the previous mode. The bounds and counts are reset and
; the cursor is hidden.
grSetMouseMode proc far uses ds es si di, newMode:word
	local	result:word
	LoadData
	mov	ax, mouseMode
	mov	result, ax
	mov	ax, newMode
	cmp	ax, 0
	jne	ForceOwnCursor
	cmp	mousePresent, 1
	je	StoreMouseMode
ForceOwnCursor:
	mov	ax, 1
StoreMouseMode:
	mov	mouseMode, ax
	call	ResetMouse
	mov	ax, result
	ret
grSetMouseMode endp

; Return the protected area.
grGetMouseProtect proc far uses ds es si di, leftOut:dword, topOut:dword, rightOut:dword, bottomOut:dword
	local	result:word
	LoadData
	les	di, leftOut
	mov	ax, protectLeft
	mov	es:[di], ax
	les	di, topOut
	mov	ax, protectTop
	mov	es:[di], ax
	les	di, rightOut
	mov	ax, protectRight
	mov	es:[di], ax
	les	di, bottomOut
	mov	ax, protectBottom
	mov	es:[di], ax
	mov	result, 0
	mov	ax, result
	ret
grGetMouseProtect endp

; Set the area of the screen where the cursor may not be drawn. The corners can be given in
; any order. grProtectMouse turns the protection on.
grSetMouseProtect proc far uses ds es si di, left:word, top:word, right:word, bottom:word
	local	result:word
	LoadData
	mov	ax, bottom
	cmp	ax, top
	jge	OrderProtectColumns
	xchg	top, ax
	mov	bottom, ax
OrderProtectColumns:
	mov	ax, right
	cmp	ax, left
	jge	StoreProtect
	xchg	left, ax
	mov	right, ax
StoreProtect:
	mov	ax, left
	mov	protectLeft, ax
	mov	ax, top
	mov	protectTop, ax
	mov	ax, right
	mov	protectRight, ax
	mov	ax, bottom
	mov	protectBottom, ax
	call	FindHideArea
	test	byte ptr protectOn, 0FFh
	je	SetProtectDone
	pushf
	cli
	mov	si, grCurX
	mov	di, grCurY
	call	InHideArea
	call	MoveCursor
	popf
SetProtectDone:
	mov	result, 0
	mov	ax, result
	ret
grSetMouseProtect endp

; Turn the protected area on (1) or off (any other value). Returns the previous setting. A
; program can then draw in the area without hiding the cursor everywhere.
grProtectMouse proc far uses ds es si di, enabled:word
	local	result:word
	LoadData
	mov	ax, protectOn
	mov	result, ax
	pushf
	cli
	mov	si, grCurX
	mov	di, grCurY
	mov	ax, enabled
	cmp	ax, 1
	jne	StopProtecting
	mov	protectOn, ax
	call	InHideArea
	jmp	short UpdateCursor
StopProtecting:
	mov	protectOn, 0
	xor	ax, ax
UpdateCursor:
	call	MoveCursor
	popf
	mov	ax, result
	ret
grProtectMouse endp

; Enlarge the protected area by the size of the cursor. The left and right are also widened
; to whole bytes of screen memory. The name is ours.
FindHideArea proc near
	push	gxDisp
	call	gxGetDispStruc
	jb	FindHideAreaExit
	mov	bx, ax
	mov	cx, [bx+dispWidth]
	push	word ptr [bx+dispHeight]
	mov	bl, [bx+dispBits]
	xor	bh, bh
	mov	ax, protectLeft
	sub	ax, cursorLastX
	dec	ax
	add	ax, grHotX
	inc	ax
	jge	AlignHideLeft
	xor	ax, ax
AlignHideLeft:
	mul	bx
	and	ax, -8
	xor	dx, dx
	div	bx
	mov	hideLeft, ax
	mov	ax, protectTop
	sub	ax, cursorLastY
	dec	ax
	add	ax, grHotY
	inc	ax
	jge	StoreHideTop
	xor	ax, ax
StoreHideTop:
	mov	hideTop, ax
	mov	ax, protectRight
	add	ax, grHotX
	cmp	ax, cx
	jb	AlignHideRight
	mov	ax, cx
	dec	ax
AlignHideRight:
	mul	bx
	add	ax, 8
	and	ax, -8
	xor	dx, dx
	div	bx
	dec	ax
	mov	hideRight, ax
	mov	ax, protectBottom
	add	ax, grHotY
	pop	cx
	cmp	ax, cx
	jb	StoreHideBottom
	mov	ax, cx
	dec	ax
StoreHideBottom:
	mov	hideBottom, ax
FindHideAreaExit:
	ret
FindHideArea endp

; Save the registers that drawing the cursor changes. The mouse can move while the program
; is in the middle of drawing, and its registers have to survive that. gxKDisp 2 to 9, 11 and
; 14 are taken to use the standard VGA registers. The others need the bank, the part of video
; memory that is visible at A000h, which every maker selects differently. The name is ours.
SaveVga proc near
	mov	ax, gxKDisp
	cmp	ax, 0Eh
	je	SaveRegisters
	cmp	ax, 0Bh
	je	SaveRegisters
	cmp	ax, 9
	ja	SaveCardBank
	cmp	ax, 2
	jae	SaveRegisters
	jmp	SaveVgaExit
SaveRegisters:
	mov	al, 5
	mov	dx, GRAPHICS_PORT
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedWriteMode, al
	dec	dx
	mov	al, 1
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedEnableSet, al
	dec	dx
	mov	al, 8
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedBitMask, al
	dec	dx
	mov	al, 4
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedReadPlane, al
	dec	dx
	mov	al, 3
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedRotate, al
	dec	dx
	mov	al, 7
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedColorCare, al
	dec	dx
	mov	al, 1
	mov	ah, 0
	out	dx, ax
	mov	al, 2
	mov	dx, SEQUENCER
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedPlaneMask, al
	jmp	SaveVgaExit
SaveCardBank:
	mov	ax, gxChipSet
	cmp	ax, TSENG3000
	jne	SaveParadise
	mov	dx, 3CDh
	in	al, dx
	mov	savedBank, al
	jmp	SaveVgaExit
SaveParadise:
	cmp	ax, PARADISE
	jne	SaveVideo7
	mov	al, 9
	mov	dx, GRAPHICS_PORT
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedBank, al
	jmp	short SaveVgaExit
SaveVideo7:
	cmp	ax, VIDEO7
	jne	SaveAti
	mov	al, 0F9h
	mov	dx, SEQUENCER
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedBank, al
	dec	dx
	mov	al, 0F6h
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedBank2, al
	mov	dx, 3CCh
	in	al, dx
	mov	savedMiscOutput, al
	jmp	short SaveVgaExit
SaveAti:
	cmp	ax, ATI
	jne	SaveTseng4000
	mov	al, 0B2h
	mov	dx, 1CEh
	out	dx, al
	inc	dx
	in	al, dx
	mov	savedBank, al
	jmp	short SaveVgaExit
SaveTseng4000:
	cmp	ax, TSENG4000
	jne	SaveTrident
	mov	dx, 3CDh
	in	al, dx
	mov	savedBank, al
	jmp	short SaveVgaExit
SaveTrident:
	cmp	ax, TRIDENT
	jne	SaveVesa
	mov	al, 0Eh
	mov	dx, SEQUENCER
	out	dx, al
	inc	dx
	in	al, dx
	; A Trident card returns this bit of the bank reversed.
	xor	al, 2
	mov	savedBank, al
	jmp	short SaveVgaExit
SaveVesa:
	cmp	ax, VESA
	jne	SaveVgaExit
	mov	bx, 100h
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	mov	savedBank, dl
	mov	bx, 101h
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	mov	savedBank2, dl
SaveVgaExit:
	ret
SaveVga endp

; Restore what SaveVga saved. The name is ours.
RestoreVga proc near
	mov	ax, gxKDisp
	cmp	ax, 0Eh
	je	RestoreRegisters
	cmp	ax, 0Bh
	je	RestoreRegisters
	cmp	ax, 9
	ja	RestoreCardBank
	cmp	ax, 2
	jae	RestoreRegisters
	jmp	RestoreVgaExit
RestoreRegisters:
	mov	al, 5
	mov	ah, savedWriteMode
	mov	dx, GRAPHICS_PORT
	out	dx, ax
	mov	al, 1
	mov	ah, savedEnableSet
	out	dx, ax
	mov	al, 8
	mov	ah, savedBitMask
	out	dx, ax
	mov	al, 4
	mov	ah, savedReadPlane
	out	dx, ax
	mov	al, 3
	mov	ah, savedRotate
	out	dx, ax
	mov	al, 7
	mov	ah, savedColorCare
	out	dx, ax
	mov	al, 2
	mov	ah, savedPlaneMask
	mov	dx, SEQUENCER
	out	dx, ax
	jmp	RestoreVgaExit
RestoreCardBank:
	mov	ax, gxChipSet
	cmp	ax, TSENG3000
	jne	RestoreParadise
	mov	al, savedBank
	mov	dx, 3CDh
	out	dx, al
	jmp	RestoreVgaExit
RestoreParadise:
	cmp	ax, PARADISE
	jne	RestoreVideo7
	mov	al, 9
	mov	ah, savedBank
	mov	dx, GRAPHICS_PORT
	out	dx, ax
	jmp	short RestoreVgaExit
RestoreVideo7:
	cmp	ax, VIDEO7
	jne	RestoreAti
	mov	al, 0F9h
	mov	ah, savedBank
	mov	dx, SEQUENCER
	out	dx, ax
	mov	al, 0F6h
	mov	ah, savedBank2
	out	dx, ax
	mov	al, savedMiscOutput
	mov	dx, 3C2h
	out	dx, al
	jmp	short RestoreVgaExit
RestoreAti:
	cmp	ax, ATI
	jne	RestoreTseng4000
	mov	al, 0B2h
	mov	ah, savedBank
	mov	dx, 1CEh
	out	dx, ax
	jmp	short RestoreVgaExit
RestoreTseng4000:
	cmp	ax, TSENG4000
	jne	RestoreTrident
	mov	al, savedBank
	mov	dx, 3CDh
	out	dx, al
	jmp	short RestoreVgaExit
RestoreTrident:
	cmp	ax, TRIDENT
	jne	RestoreVesa
	mov	al, 0Eh
	mov	ah, savedBank
	mov	dx, SEQUENCER
	out	dx, ax
	jmp	short RestoreVgaExit
RestoreVesa:
	cmp	ax, VESA
	jne	RestoreVgaExit
	xor	dh, dh
	xor	bx, bx
	mov	dl, savedBank
	mov	ah, 4Fh
	mov	al, 5
	int	10h
	mov	bx, 1
	mov	dl, savedBank2
	mov	ah, 4Fh
	mov	al, 5
	int	10h
RestoreVgaExit:
	ret
RestoreVga endp

; Return 1 in AX if the BIOS reports a VGA as the active or the second display, otherwise 0.
; Older cards do not let programs read their registers. The name is ours.
CheckVga proc near
	mov	ax, 1A00h
	int	10h
	cmp	al, 1Ah
	jne	NoVga
	cmp	bl, 7
	je	VgaFound
	cmp	bl, 8
	je	VgaFound
	cmp	bh, 7
	je	VgaFound
	cmp	bh, 8
	je	VgaFound
NoVga:
	xor	ax, ax
	jmp	short CheckVgaExit
VgaFound:
	mov	ax, 1
CheckVgaExit:
	ret
CheckVga endp

; Return 1 in AX if protection is on and column SI, row DI is in the hide area, otherwise 0.
; The name is ours.
InHideArea proc near
	xor	ax, ax
	cmp	si, hideLeft
	jl	ApplyProtect
	cmp	di, hideTop
	jl	ApplyProtect
	cmp	si, hideRight
	jg	ApplyProtect
	cmp	di, hideBottom
	jg	ApplyProtect
	inc	ax
ApplyProtect:
	and	ax, protectOn
	ret
InHideArea endp
	end
