; Check that a buffer holds a font file.

	.model large, pascal
	include genus.inc

	.code
	public txVerifyBuffer

; Font files have no signature, so check that the numbers in the header make sense. The
; characters must have a height and a width, and the ascent and descent must fit in the
; height. Returns 0, or -1000 if this is not a font.
txVerifyBuffer proc far uses ds es si di, header:dword
	local	result:word
	LoadData
	lds	si, header
	mov	ax, [si+fileHeight]
	or	ax, ax
	je	BadHeader
	cmp	ax, [si+fileAscent]
	jl	BadHeader
	cmp	word ptr [si+fileAscent], 0
	jl	BadHeader
	cmp	ax, [si+fileDescent]
	jl	BadHeader
	cmp	word ptr [si+fileDescent], 0
	jl	BadHeader
	mov	ax, [si+fileAscent]
	add	ax, [si+fileDescent]
	cmp	ax, [si+fileHeight]
	jg	BadHeader
	cmp	word ptr [si+fileMaxWidth], 0
	je	BadHeader
	mov	ax, [si+fileLastChar]
	cmp	ax, [si+fileFirstChar]
	jl	BadHeader
	cmp	ax, 100h
	jl	GoodHeader
BadHeader:
	mov	result, -1000
	jmp	short VerifyBufferExit
GoodHeader:
	mov	result, 0
VerifyBufferExit:
	mov	ax, result
	ret
txVerifyBuffer endp
	end
