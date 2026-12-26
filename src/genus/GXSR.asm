; Random numbers.
;
; Each number comes from the one before it: multiply by 0CDADAh, add 0CFEEDh and keep
; the low 32 bits. The next step reads the two halves of the result in the opposite
; order.

	.model large, pascal
	include genus.inc
	.data
; The current state. The seed goes in the high half.
randomHigh	dw	23
randomLow	dw	0

	.code
	public gxGetRandom
	public gxSetRandom

; Start a new sequence. The same seed always gives the same numbers. Returns 0.
gxSetRandom proc far uses ds es si di, seed:word
	local	result:word
	LoadData
	mov	ax, seed
	mov	randomHigh, ax
	mov	randomLow, 0
	mov	result, 0
	mov	ax, result
	ret
gxSetRandom endp

; Return a random number from 0 to "limit". The divisor is 32767, which is also the
; largest number before scaling, so "limit" itself can come up.
gxGetRandom proc far uses ds es si di, limit:word
	local	result:word
	LoadData
	push	bx
	push	cx
	push	dx
	; Multiply 32 bits by 32 bits, 16 at a time. The top half of the result is dropped.
	mov	ax, 0Ch
	mov	bx, randomLow
	mul	bx
	mov	cx, ax
	mov	ax, 0DADAh
	mul	randomHigh
	add	cx, ax
	mov	ax, 0DADAh
	mul	bx
	add	dx, cx
	add	ax, 0FEEDh
	adc	dx, 0Ch
	mov	randomHigh, ax
	mov	randomLow, dx
	; Scale the top 15 bits down to the range the caller asked for.
	mov	ax, dx
	and	ah, 7Fh
	xor	dx, dx
	mov	bx, limit
	mul	bx
	mov	bx, 7FFFh
	div	bx
	mov	result, ax
	pop	dx
	pop	cx
	pop	bx
	mov	ax, result
	ret
gxGetRandom endp
	end
