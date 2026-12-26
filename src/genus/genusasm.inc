; Reserve locals with SUB, as MASM 6.0 did. MASM 6.1 emits ADD with a negative size.
GenusEnter macro procname, flags, argbytes, localbytes, reglist, userparms
	if argbytes or localbytes
	push	bp
	mov	bp, sp
	endif
	if localbytes
	sub	sp, localbytes
	endif
	for r, reglist
	push	r
	endm
	exitm	<localbytes>
	endm
	option	prologue:GenusEnter

; MASM 6.11 picks opcode 38h for a compare of two byte registers. Genus's
; assembler picked 3Ah. Take the operand byte from SUB, which differs only
; in the opcode.
cmpb macro left, right
	sub	left, right
	org	$-2
	db	3Ah
	org	$+1
	endm

; MASM 6.11 shortens an operation on AX when the number fits in a byte. Genus's
; assembler kept the full word here.
longax macro operation, value
	operation	ax, 7FFFh
	org	$-2
	dw	value
	endm
