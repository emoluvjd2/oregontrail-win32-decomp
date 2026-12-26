; Check which displays this computer can use.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	extrn gxGetChipInfo:far
	extrn gxGetChipSet:far
	extrn gxGetModeStruc:far
	extrn gxMapToOEM:far
	extrn gxQueryChipSet:far
	extrn gxVideoInfo:far
	.data
	extrn gxHBuff:word
	extrn gxMcheck:word

	.code
	public gxMapDisplayType
	public gxVerifyDisplayType

; Return 0 if a display will work. The first two tables have one byte for each display
; and one bit for each video card or monitor, counted from the top bit. The third table
; does the same for chipsets, and starts at display 10.
gxVerifyDisplayType proc far uses ds es si di, display:word
	local	result:word
	local	otherInfo:word
	local	monitorType:byte
	local	cardType:byte
	local	bestDisplay:word
	local	chipInfo:dword
	local	card40:word
	local	card39:byte
	local	card38:byte
	local	card37:byte
	local	card36:byte
	local	card35:byte
	local	card34:byte
	local	card33:byte
	local	card32:byte
	local	card31:byte
	local	card30:byte
	local	card29:byte
	local	card28:byte
	local	card27:byte
	local	card26:byte
	local	card25:byte
	local	card24:byte
	local	card23:byte
	local	card22:byte
	local	card21:byte
	local	card20:byte
	local	card19:byte
	local	card18:byte
	local	card17:byte
	local	card16:byte
	local	card15:byte
	local	card14:byte
	local	card13:byte
	local	card12:byte
	local	card11:byte
	local	card10:byte
	local	card9:byte
	local	card8:byte
	local	card7:byte
	local	card6:byte
	local	card5:byte
	local	card4:byte
	local	card3:byte
	local	card2:byte
	local	card1:byte
	local	card0:byte
	local	monitor40:word
	local	monitor39:byte
	local	monitor38:byte
	local	monitor37:byte
	local	monitor36:byte
	local	monitor35:byte
	local	monitor34:byte
	local	monitor33:byte
	local	monitor32:byte
	local	monitor31:byte
	local	monitor30:byte
	local	monitor29:byte
	local	monitor28:byte
	local	monitor27:byte
	local	monitor26:byte
	local	monitor25:byte
	local	monitor24:byte
	local	monitor23:byte
	local	monitor22:byte
	local	monitor21:byte
	local	monitor20:byte
	local	monitor19:byte
	local	monitor18:byte
	local	monitor17:byte
	local	monitor16:byte
	local	monitor15:byte
	local	monitor14:byte
	local	monitor13:byte
	local	monitor12:byte
	local	monitor11:byte
	local	monitor10:byte
	local	monitor9:byte
	local	monitor8:byte
	local	monitor7:byte
	local	monitor6:byte
	local	monitor5:byte
	local	monitor4:byte
	local	monitor3:byte
	local	monitor2:byte
	local	monitor1:byte
	local	monitor0:byte
	local	chips40:word
	local	chips39:byte
	local	chips38:byte
	local	chips37:byte
	local	chips36:byte
	local	chips35:byte
	local	chips34:byte
	local	chips33:byte
	local	chips32:byte
	local	chips31:byte
	local	chips30:byte
	local	chips29:byte
	local	chips28:byte
	local	chips27:byte
	local	chips26:byte
	local	chips25:byte
	local	chips24:byte
	local	chips23:byte
	local	chips22:byte
	local	chips21:byte
	local	chips20:byte
	local	chips19:byte
	local	chips18:byte
	local	chips17:byte
	local	chips16:byte
	local	chips15:byte
	local	chips14:byte
	local	chips13:byte
	local	chips12:byte
	local	chips11:byte
	local	chips10:byte
	LoadData
	mov	card0, 78h
	mov	card1, 7Eh
	mov	card2, 28h
	mov	card3, 28h
	mov	card4, 28h
	mov	card5, 28h
	mov	card6, 18h
	mov	card7, 8
	mov	card8, 18h
	mov	card9, 7
	mov	card10, 8
	mov	card11, 8
	mov	card12, 8
	mov	card13, 8
	mov	card14, 8
	mov	card15, 8
	mov	card16, 8
	mov	card17, 8
	mov	card18, 8
	mov	card19, 8
	mov	card20, 8
	mov	card21, 8
	mov	card22, 8
	mov	card23, 8
	mov	card24, 8
	mov	card25, 8
	mov	card26, 8
	mov	card27, 8
	mov	card28, 8
	mov	card29, 8
	mov	card30, 8
	mov	card31, 8
	mov	card32, 8
	mov	card33, 8
	mov	card34, 8
	mov	card35, 8
	mov	card36, 8
	mov	card37, 8
	mov	card38, 8
	mov	card39, 8
	mov	byte ptr card40, 8
	mov	monitor0, 78h
	mov	monitor1, 78h
	mov	monitor2, 38h
	mov	monitor3, 38h
	mov	monitor4, 98h
	mov	monitor5, 38h
	mov	monitor6, 18h
	mov	monitor7, 18h
	mov	monitor8, 18h
	mov	monitor9, 0A0h
	mov	monitor10, 18h
	mov	monitor11, 18h
	mov	monitor12, 18h
	mov	monitor13, 18h
	mov	monitor14, 18h
	mov	monitor15, 98h
	mov	monitor16, 18h
	mov	monitor17, 18h
	mov	monitor18, 18h
	mov	monitor19, 18h
	mov	monitor20, 18h
	mov	monitor21, 18h
	mov	monitor22, 18h
	mov	monitor23, 18h
	mov	monitor24, 18h
	mov	monitor25, 18h
	mov	monitor26, 18h
	mov	monitor27, 18h
	mov	monitor28, 18h
	mov	monitor29, 18h
	mov	monitor30, 18h
	mov	monitor31, 18h
	mov	monitor32, 18h
	mov	monitor33, 18h
	mov	monitor34, 18h
	mov	monitor35, 18h
	mov	monitor36, 18h
	mov	monitor37, 18h
	mov	monitor38, 18h
	mov	monitor39, 18h
	mov	byte ptr monitor40, 18h
	mov	chips10, 88h
	mov	chips11, 88h
	mov	chips12, 88h
	mov	chips13, 88h
	mov	chips14, 40h
	mov	chips15, 40h
	mov	chips16, 40h
	mov	chips17, 40h
	mov	chips18, 20h
	mov	chips19, 20h
	mov	chips20, 20h
	mov	chips21, 20h
	mov	chips22, 10h
	mov	chips23, 10h
	mov	chips24, 10h
	mov	chips25, 10h
	mov	chips26, 8
	mov	chips27, 40h
	mov	chips28, 40h
	mov	chips29, 20h
	mov	chips30, 10h
	mov	chips31, 4
	mov	chips32, 4
	mov	chips33, 4
	mov	chips34, 4
	mov	chips35, 4
	mov	chips36, 0FCh
	mov	chips37, 0FCh
	mov	chips38, 0FCh
	mov	chips39, 0FCh
	mov	byte ptr chips40, 0FCh
	mov	si, display
	cmp	si, 28h
	jbe	AskVideoInfo
	jmp	DoesNotWork
AskVideoInfo:
	push	ss
	lea	ax, cardType
	push	ax
	call	gxVideoInfo
	or	ax, ax
	je	CheckOtherInfo
	mov	result, ax
	jmp	Finish
CheckOtherInfo:
	cmp	si, 4
	je	NeedZero
	cmp	si, 0Fh
	jne	CheckCard
	; Displays 4 and 15 also need the third value from gxVideoInfo to be zero.
NeedZero:
	cmp	byte ptr otherInfo, 0
	je	CheckCard
	jmp	DoesNotWork
CheckCard:
	cmp	cardType, 80h
	jb	TestCard
	sub	cardType, 7Ah
TestCard:
	mov	cl, cardType
	mov	al, card0[si]
	clc
	shl	al, cl
	jb	TestMonitor
	jmp	DoesNotWork
TestMonitor:
	mov	cl, monitorType
	mov	al, monitor0[si]
	clc
	shl	al, cl
	jb	CheckStandard
	jmp	DoesNotWork
CheckStandard:
	cmp	si, 0Ah
	jae	CheckChipset
	jmp	Works
CheckChipset:
	call	gxGetChipSet
	cmp	ax, 7
	jne	NeedChipset
	cmp	si, 24h
	jae	AskVesa
	jmp	DoesNotWork
AskVesa:
	push	si
	call	gxGetModeStruc
	jae	GetModeInfo
	mov	result, ax
	jmp	Finish
GetModeInfo:
	mov	es, dx
	mov	di, ax
	mov	cx, es:[di+4]
	mov	ax, @data
	mov	es, ax
	mov	di, offset gxHBuff
	mov	ah, 4Fh
	mov	al, 1
	int	10h
	cmp	ax, 4Fh
	je	TestVesa
	mov	result, -40
	jmp	short Finish
TestVesa:
	test	word ptr es:[di], 1
	jne	Works
	jmp	short DoesNotWork
NeedChipset:
	cmp	ax, 0
	jg	GetChipInfo
	call	gxQueryChipSet
	cmp	ax, 0
	jg	GetChipInfo
	jmp	short DoesNotWork
GetChipInfo:
	push	ax
	push	ss
	lea	ax, chipInfo
	push	ax
	call	gxGetChipInfo
	or	ax, ax
	je	TestChipset
	mov	result, ax
	jmp	short Finish
	; The table starts at display 10, so this address is ten bytes before chips10.
TestChipset:
	mov	cx, word ptr chipInfo
	mov	al, [bp+si-8Ah]
	clc
	shl	al, cl
	jb	CheckMemory
	jmp	short DoesNotWork
CheckMemory:
	cmp	si, 24h
	jb	CompareBest
	push	si
	push	word ptr chipInfo
	call	gxMapToOEM
	mov	si, ax
	or	si, si
	jge	CompareBest
	mov	result, ax
	jmp	short Finish
CompareBest:
	cmp	si, bestDisplay
	ja	DoesNotWork
Works:
	mov	result, 0
	jmp	short Finish
DoesNotWork:
	mov	result, -6
Finish:
	mov	ax, result
	ret
gxVerifyDisplayType endp

; Find the best display with the given number of planes and bits per pixel. With mode
; checks off, return a standard one without testing it. Each list runs from the smallest
; to the largest resolution and is searched from the end.
gxMapDisplayType proc far uses ds es si di, planes:word, bitsPerPixel:word
	local	result:word
	local	twoColor4:word
	local	twoColor3:byte
	local	twoColor2:byte
	local	twoColor1:byte
	local	twoColor0:byte
	local	sixteenColor7[3]:byte
	local	sixteenColor6:byte
	local	sixteenColor5:byte
	local	sixteenColor4:byte
	local	sixteenColor3:byte
	local	sixteenColor2:byte
	local	sixteenColor1:byte
	local	sixteenColor0:byte
	local	fullColor18:word
	local	fullColor17:byte
	local	fullColor16:byte
	local	fullColor15:byte
	local	fullColor14:byte
	local	fullColor13:byte
	local	fullColor12:byte
	local	fullColor11:byte
	local	fullColor10:byte
	local	fullColor9:byte
	local	fullColor8:byte
	local	fullColor7:byte
	local	fullColor6:byte
	local	fullColor5:byte
	local	fullColor4:byte
	local	fullColor3:byte
	local	fullColor2:byte
	local	fullColor1:byte
	local	fullColor0:byte
	LoadData
	cmp	gxMcheck, 1
	je	MakeLists
	cmp	planes, 1
	je	PlainOnePlane
	cmp	planes, 3
	je	PlainPlanes
	cmp	planes, 4
	je	PlainPlanes
	jmp	NoDisplay
PlainOnePlane:
	cmp	bitsPerPixel, 1
	je	PlainTwoColor
	cmp	bitsPerPixel, 2
	je	PlainFourColor
	cmp	bitsPerPixel, 4
	je	Plain16Color
	cmp	bitsPerPixel, 8
	je	Plain256Color
	jmp	NoDisplay
PlainTwoColor:
	mov	di, 6
	jmp	FoundDisplay
PlainFourColor:
	mov	di, 0
	jmp	FoundDisplay
Plain256Color:
	mov	di, 8
	jmp	FoundDisplay
PlainPlanes:
	cmp	bitsPerPixel, 1
	je	Plain16Color
	jmp	NoDisplay
Plain16Color:
	mov	di, 7
	jmp	FoundDisplay
MakeLists:
	mov	twoColor0, 1
	mov	twoColor1, 4
	mov	twoColor2, 6
	mov	twoColor3, 9
	mov	byte ptr twoColor4, 0Fh
	mov	sixteenColor0, 5
	mov	sixteenColor1, 7
	mov	sixteenColor2, 0Ah
	mov	sixteenColor3, 0Eh
	mov	sixteenColor4, 12h
	mov	sixteenColor5, 16h
	mov	sixteenColor6, 1Fh
	mov	sixteenColor7, 26h
	mov	fullColor0, 8
	mov	fullColor1, 0Bh
	mov	fullColor2, 0Dh
	mov	fullColor3, 1Ah
	mov	fullColor4, 10h
	mov	fullColor5, 1Bh
	mov	fullColor6, 1Ch
	mov	fullColor7, 13h
	mov	fullColor8, 15h
	mov	fullColor9, 1Dh
	mov	fullColor10, 17h
	mov	fullColor11, 19h
	mov	fullColor12, 1Eh
	mov	fullColor13, 20h
	mov	fullColor14, 22h
	mov	fullColor15, 23h
	mov	fullColor16, 24h
	mov	fullColor17, 27h
	mov	byte ptr fullColor18, 28h
	cmp	planes, 1
	je	OnePlane
	cmp	planes, 3
	je	SeveralPlanes
	cmp	planes, 4
	je	SeveralPlanes
	jmp	short NoDisplay
OnePlane:
	cmp	bitsPerPixel, 1
	je	TestTwoColor
	cmp	bitsPerPixel, 2
	je	TestFourColor
	cmp	bitsPerPixel, 4
	je	Test16Color
	cmp	bitsPerPixel, 8
	je	Test256Color
	jmp	short NoDisplay
TestTwoColor:
	mov	si, 4
TryTwoColor:
	mov	al, twoColor0[si]
	xor	ah, ah
	mov	di, ax
	push	di
	call	gxVerifyDisplayType
	or	ax, ax
	je	FoundDisplay
	dec	si
	jge	TryTwoColor
	jmp	short NoDisplay
TestFourColor:
	mov	di, 0
	push	di
	call	gxVerifyDisplayType
	or	ax, ax
	je	FoundDisplay
	jmp	short NoDisplay
Test256Color:
	mov	si, 12h
Try256Color:
	mov	al, fullColor0[si]
	xor	ah, ah
	mov	di, ax
	push	di
	call	gxVerifyDisplayType
	or	ax, ax
	je	FoundDisplay
	dec	si
	jge	Try256Color
	jmp	short NoDisplay
SeveralPlanes:
	cmp	bitsPerPixel, 1
	je	Test16Color
	jmp	short NoDisplay
Test16Color:
	mov	si, 7
Try16Color:
	mov	al, sixteenColor0[si]
	xor	ah, ah
	mov	di, ax
	push	di
	call	gxVerifyDisplayType
	or	ax, ax
	je	FoundDisplay
	dec	si
	jge	Try16Color
NoDisplay:
	mov	result, -6
	jmp	short Finish
FoundDisplay:
	mov	result, di
Finish:
	mov	ax, result
	ret
gxMapDisplayType endp
	end
