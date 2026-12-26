; Version number and shared data of the PCX Toolkit.

	.model large, pascal
	include genus.inc
	.data
	db " PCX Programmer's Toolkit  5.01"

; Flags for modules that fill in a table on first use. pcxBufferDisplay sets the first.
	public pcxBdInit
pcxBdInit label word
	db 0
	public pcxDbInit
pcxDbInit label word
	db 0

	.code
	public pcxGetVersion

; Store the version, 5 and 1. Always returns zero.
pcxGetVersion proc far uses ds es si di, majorPtr:dword, minorPtr:dword
	local	result:word
	LoadData
	les	di, majorPtr
	mov	word ptr es:[di], 5
	les	di, minorPtr
	mov	word ptr es:[di], 1
	mov	result, 0
	mov	ax, result
	ret
pcxGetVersion endp
	end
