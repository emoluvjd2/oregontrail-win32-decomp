; 32-bit multiplication and division for the 8086.
;
; DX:AX holds the long operand. The other operand is in BX, or in CX:BX for
; the long division. Each routine keeps the registers it does not return.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private

	.code
	public gxDivDwToDw
	public gxIdivDdToDd
	public gxImulDwToD
	public gxMulDwToD

; Unsigned DX:AX times BX. The product replaces DX:AX.
gxMulDwToD proc far
	push	bp
	mov	bp, sp
	push	cx
	xchg	ax, cx
	xchg	ax, dx
	mul	bx
	xchg	ax, cx
	mul	bx
	add	dx, cx
	pop	cx
	mov	sp, bp
	pop	bp
	retf
gxMulDwToD endp

; The same product with BX signed.
gxImulDwToD proc far
	push	bp
	mov	bp, sp
	push	cx
	xchg	ax, cx
	xchg	ax, dx
	mul	bx
	xchg	ax, cx
	or	bx, bx
	jns	AddLow
	sub	cx, ax
AddLow:
	mul	bx
	add	dx, cx
	pop	cx
	mov	sp, bp
	pop	bp
	retf
gxImulDwToD endp

; Unsigned DX:AX divided by BX. The quotient replaces DX:AX and the remainder
; goes in BX. Dividing by zero returns the operands unchanged.
gxDivDwToDw proc far
	push	bp
	mov	bp, sp
	or	bx, bx
	je	DivideExit
	push	cx
	xor	cx, cx
	cmp	dx, bx
	jb	DivideLow
	xchg	ax, cx
	xchg	ax, dx
	div	bx
	xchg	ax, cx
DivideLow:
	div	bx
	mov	bx, dx
	mov	dx, cx
	pop	cx
DivideExit:
	mov	sp, bp
	pop	bp
	retf
gxDivDwToDw endp

; Signed DX:AX divided by CX:BX. The quotient replaces DX:AX and the remainder
; goes in CX:BX. BX keeps the two signs on the stack until the end.
gxIdivDdToDd proc far
	push	bp
	mov	bp, sp
	push	si
	push	di
	mov	di, ax
	mov	al, dh
	mov	ah, ch
	xor	ah, dh
	push	ax
	mov	ax, di
	or	dx, dx
	jns	DividendPositive
	neg	dx
	neg	ax
	sbb	dx, 0
DividendPositive:
	or	cx, cx
	jns	DivisorPositive
	neg	cx
	neg	bx
	sbb	cx, 0
DivisorPositive:
	or	cx, cx
	je	ShortDivisor
	push	bx
	push	cx
	push	ax
	xchg	ax, dx
	xor	dx, dx
	div	cx
	mov	di, ax
	mov	si, dx
	mul	bx
	mov	cx, si
	pop	bx
	sub	bx, ax
	sbb	cx, dx
	xor	dx, dx
	mov	ax, di
	pop	di
	pop	si
	; The estimate can be too large. Give back one divisor at a time.
CorrectQuotient:
	or	cx, cx
	jns	ApplySigns
	add	bx, si
	adc	cx, di
	sub	ax, 1
	sbb	dx, 0
	jmp	short CorrectQuotient
ShortDivisor:
	or	bx, bx
	je	ApplySigns
	xor	cx, cx
	cmp	dx, bx
	jb	ShortDivideLow
	xchg	ax, cx
	xchg	ax, dx
	div	bx
	xchg	ax, cx
ShortDivideLow:
	div	bx
	xchg	dx, cx
	xor	bx, bx
	xchg	cx, bx
ApplySigns:
	mov	di, bx
	pop	bx
	shl	bh, 1
	jae	RemainderSign
	neg	dx
	neg	ax
	sbb	dx, 0
RemainderSign:
	shl	bl, 1
	mov	bx, di
	jae	SignedExit
	neg	cx
	neg	bx
	sbb	cx, 0
SignedExit:
	pop	di
	pop	si
	mov	sp, bp
	pop	bp
	retf
gxIdivDdToDd endp
	end
