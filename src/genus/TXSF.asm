; Choose the current font.

	.model large, pascal
	include genus.inc

	.data
	extrn txStatus:word

	.code
	public txGetFont
	public txSetFont

; Make a font current. Only its address is kept, so the font has to stay in memory.
; Returns -1001 if the address does not hold a font.
txSetFont proc far uses ds es si di, font:dword
	local	result:word
	LoadData
	lds	si, font
	cmp	word ptr [si+fontSignature], FONT_SIGNATURE
	je	StoreFont
	mov	result, -1001
	jmp	short SetFontExit
StoreFont:
	mov	ax, @data
	mov	es, ax
	mov	di, offset txStatus
	mov	ax, ds
	mov	es:[di+statFont+2], ax
	mov	es:[di+statFont], si
	mov	result, 0
SetFontExit:
	mov	ax, result
	ret
txSetFont endp

; Return the address of the current font, or -1001 if there is none.
txGetFont proc far uses ds es si di, fontPtr:dword
	local	result:word
	LoadData
	LoadData
	mov	si, offset txStatus
	les	di, dword ptr [si+statFont]
	cmp	word ptr es:[di+fontSignature], FONT_SIGNATURE
	je	ReturnFont
	mov	result, -1001
	jmp	short GetFontExit
ReturnFont:
	les	di, fontPtr
	mov	ax, [si+statFont]
	mov	es:[di], ax
	mov	ax, [si+statFont+2]
	mov	es:[di+2], ax
	mov	result, 0
GetFontExit:
	mov	ax, result
	ret
txGetFont endp
	end
