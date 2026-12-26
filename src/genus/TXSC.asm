; Change the settings of the current font.
;
; Every routine here returns an error from txGetFont if no font has been chosen. The settings
; are kept in the font itself, so each font remembers its own.

	.model large, pascal
	include genus.inc
	extrn txGetFont:far

	.code
	public txSetAlign
	public txSetColor
	public txSetFace
	public txSetInter
	public txSetOp
	public txSetSpace
	public txSetUnder

; Set the colors of the characters and of the background behind them.
txSetColor proc far uses ds es si di, ink:word, paper:word
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	StoreColors
	mov	result, ax
	jmp	short SetColorExit
StoreColors:
	les	di, font
	mov	ax, ink
	mov	es:[di+fontInk], ax
	mov	ax, paper
	mov	es:[di+fontPaper], ax
	mov	result, 0
SetColorExit:
	mov	ax, result
	ret
txSetColor endp

; Set the anchor point. Horizontal is 1 for left, 2 for center and 4 for right. Vertical is
; 1 for bottom, 2 for the baseline, 4 for center and 8 for top.
txSetAlign proc far uses ds es si di, horizontal:word, vertical:word
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	StoreAlignment
	mov	result, ax
	jmp	short SetAlignExit
StoreAlignment:
	les	di, font
	mov	ax, horizontal
	mov	bx, vertical
	xchg	ah, al
	or	ax, bx
	mov	es:[di+fontAlignment], ax
	mov	result, 0
SetAlignExit:
	mov	ax, result
	ret
txSetAlign endp

; Set the style. The FACE_ values in genus.inc can be combined.
txSetFace proc far uses ds es si di, face:word
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	StoreFace
	mov	result, ax
	jmp	short SetFaceExit
StoreFace:
	les	di, font
	mov	ax, face
	mov	es:[di+fontFace], ax
	mov	result, 0
SetFaceExit:
	mov	ax, result
	ret
txSetFace endp

; Set the width given to every character when the style includes FACE_FIXED.
txSetSpace proc far uses ds es si di, fixedSpacing:word
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	StoreFixedSpacing
	mov	result, ax
	jmp	short SetSpaceExit
StoreFixedSpacing:
	les	di, font
	mov	ax, fixedSpacing
	mov	es:[di+fontFixedSpacing], ax
	mov	result, 0
SetSpaceExit:
	mov	ax, result
	ret
txSetSpace endp

; Set the extra space between characters.
txSetInter proc far uses ds es si di, letterSpacing:word
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	StoreLetterSpacing
	mov	result, ax
	jmp	short SetInterExit
StoreLetterSpacing:
	les	di, font
	mov	ax, letterSpacing
	mov	es:[di+fontLetterSpacing], ax
	mov	result, 0
SetInterExit:
	mov	ax, result
	ret
txSetInter endp

; Set the distance of the underline below the baseline, in pixels.
txSetUnder proc far uses ds es si di, underlineOffset:word
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	StoreUnderline
	mov	result, ax
	jmp	short SetUnderExit
StoreUnderline:
	les	di, font
	mov	ax, underlineOffset
	mov	es:[di+fontUnderline], ax
	mov	result, 0
SetUnderExit:
	mov	ax, result
	ret
txSetUnder endp

; Set how text combines with what is there: 0 replaces, 1 is AND, 2 is OR and 3 is XOR.
txSetOp proc far uses ds es si di, operation:word
	local	result:word
	local	font:dword
	LoadData
	push	ss
	lea	ax, font
	push	ax
	call	txGetFont
	or	ax, ax
	je	StoreOperation
	mov	result, ax
	jmp	short SetOpExit
StoreOperation:
	les	di, font
	mov	ax, operation
	mov	es:[di+fontOperation], ax
	mov	result, 0
SetOpExit:
	mov	ax, result
	ret
txSetOp endp
	end
