; Open files, either on their own or inside a library.
;
; A library type is 0 for separate files, 1 for a library file and 2 for a library
; attached to the end of a program. Each entry in a library takes 26 bytes.

	.model large, pascal
	include genusasm.inc
	include genus.inc
	option	proc:private
	.data

	extrn gxHBuff:word
; DOS writes the result of a file search here.
searchBuffer	db	128 dup (0)


	.code
	public gxCloseFile
	public gxCloseLib
	public gxCreateFile
	public gxDeleteFile
	public gxFindFile
	public gxOpenFile
	public gxOpenLib

; Open a library and read its header. The caller can supply a bigger buffer for the
; directory. Otherwise six entries are kept in the library header itself.
gxOpenLib proc far uses ds es si di, libraryType:word, nameSeg:word, nameOff:word, library:dword, directorySeg:word, directoryOff:word, directorySize:word
	local	result:word
	local	name_[128]:byte
	LoadData
	mov	ax, libraryType
	cmp	ax, 0
	je	SeparateFiles
	cmp	ax, 1
	je	CopyName
	cmp	ax, 2
	je	CopyName
	mov	result, -12
	jmp	Finish
SeparateFiles:
	les	di, library
	mov	ax, libraryType
	mov	es:[di], al
	jmp	Success
CopyName:
	push	ds
	cld
	push	dx
	mov	dx, nameSeg
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, nameOff
	mov	di, bp
	sub	di, 82h
	mov	nameSeg, es
	mov	nameOff, di
CopyNameByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyNameByte
	pop	ds
	push	dx
	mov	dx, ss
	mov	ds, dx
	pop	dx
	mov	si, bp
	sub	si, 82h
	les	di, library
	add	di, 1
	cld
	mov	cx, 41h
KeepNameByte:
	movsb
	cmp	byte ptr es:[di-1], 0
	je	OpenIt
	loop	KeepNameByte
OpenIt:
	mov	di, word ptr library
	mov	ax, libraryType
	mov	es:[di], al
	xor	ax, ax
	mov	es:[di+libStart+2], ax
	mov	es:[di+libStart], ax
	push	ds
	mov	ah, 30h
	int	21h
	xor	ah, ah
	cmp	al, 2
	jbe	OpenShared
	mov	ah, 40h
OpenShared:
	mov	dx, nameOff
	push	dx
	mov	dx, nameSeg
	mov	ds, dx
	pop	dx
	mov	al, 0
	or	al, ah
	mov	ah, 3Dh
	int	21h
	pop	ds
	mov	es:[di+libHandle], ax
	jae	ReadHeader
	mov	result, -1
	jmp	Finish
ReadHeader:
	LoadData
	mov	si, offset gxHBuff
	cmp	libraryType, 2
	jne	ReadLibraryHeader
	mov	bx, es:[di+libHandle]
	mov	cx, 0Eh
	mov	dx, si
	mov	ah, 3Fh
	int	21h
	jae	CheckProgram
	mov	result, -3
	jmp	Finish
CheckProgram:
	cmp	word ptr [si], 5A4Dh
	je	FindEnd
	mov	result, -12
	jmp	Finish
	; The DOS program header gives the length in 512-byte pages plus a remainder.
FindEnd:
	mov	ax, [si+4]
	cmp	word ptr [si+2], 0
	je	SkipProgram
	dec	ax
SkipProgram:
	mov	bx, 200h
	mul	bx
	add	ax, [si+2]
	adc	dx, 0
	mov	es:[di+libStart+2], dx
	mov	es:[di+libStart], ax
	mov	bx, es:[di+libHandle]
	mov	cx, dx
	mov	dx, ax
	mov	al, 0
	mov	ah, 42h
	int	21h
ReadLibraryHeader:
	mov	bx, es:[di+libHandle]
	mov	cx, 80h
	mov	dx, si
	mov	ah, 3Fh
	int	21h
	jae	CheckSignature
	mov	result, -3
	jmp	short Finish
CheckSignature:
	cmp	word ptr [si], 0CA01h
	je	StoreCount
	mov	result, -12
	jmp	short Finish
StoreCount:
	mov	ax, [si+5Eh]
	mov	es:[di+libCount], ax
	mov	word ptr es:[di+libCapacity], 6
	mov	ax, es
	mov	es:[di+libDirectory+2], ax
	mov	ax, di
	add	ax, 64h
	mov	es:[di+libDirectory], ax
	mov	ax, directorySize
	or	ax, ax
	je	LoadDirectory
	xor	dx, dx
	mov	bx, 1Ah
	div	bx
	mov	es:[di+libCapacity], ax
	mov	ax, directorySeg
	mov	es:[di+libDirectory+2], ax
	mov	ax, directoryOff
	mov	es:[di+libDirectory], ax
LoadDirectory:
	mov	word ptr es:[di+libFirst], -1
	mov	word ptr es:[di+libCurrent], -1
	push	es
	push	di
	xor	ax, ax
	push	ax
	call	ReadDirectory
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxOpenLib endp

gxCloseLib proc far uses ds es si di, library:dword
	local	result:word
	LoadData
	les	di, library
	cmp	byte ptr es:[di+libType], 0
	je	Success
	cmp	byte ptr es:[di+libType], 1
	je	CloseIt
	cmp	byte ptr es:[di+libType], 2
	je	CloseIt
	mov	result, -12
	jmp	short Finish
CloseIt:
	mov	bx, es:[di+libHandle]
	mov	ah, 3Eh
	int	21h
	jae	Success
	mov	result, -33
	jmp	short Finish
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxCloseLib endp

; Read the part of the directory that holds an entry. The name is ours.
ReadDirectory proc far uses ds es si di, library:dword, entry_:word
	local	result:word
	local	firstEntry:word
	LoadData
	les	di, library
	cmp	byte ptr es:[di+libType], 1
	je	CheckLoaded
	cmp	byte ptr es:[di+libType], 2
	je	CheckLoaded
	mov	result, -12
	jmp	Finish
CheckLoaded:
	mov	ax, entry_
	cmp	ax, es:[di+libFirst]
	jne	CheckEntry
	jmp	short Success
CheckEntry:
	cmp	ax, es:[di+libCount]
	jbe	LastWindow
	mov	result, -999
	jmp	short Finish
LastWindow:
	mov	bx, es:[di+libCount]
	sub	bx, es:[di+libCapacity]
	jns	LimitFirst
	xor	bx, bx
LimitFirst:
	cmp	ax, bx
	jb	SeekEntry
	mov	ax, bx
SeekEntry:
	mov	firstEntry, ax
	mov	bx, 1Ah
	mul	bx
	add	ax, es:[di+libStart]
	adc	dx, es:[di+libStart+2]
	add	ax, 80h
	adc	dx, 0
	mov	bx, es:[di+libHandle]
	mov	cx, dx
	mov	dx, ax
	mov	al, 0
	mov	ah, 42h
	int	21h
	mov	ax, es:[di+libCapacity]
	cmp	ax, es:[di+libCount]
	jb	ReadEntries
	mov	ax, es:[di+libCount]
ReadEntries:
	mov	bx, 1Ah
	mul	bx
	lds	si, dword ptr es:[di+libDirectory]
	mov	bx, es:[di+libHandle]
	mov	cx, ax
	mov	dx, si
	mov	ah, 3Fh
	int	21h
	jae	EntriesRead
	mov	result, -3
	jmp	short Finish
EntriesRead:
	mov	ax, firstEntry
	mov	es:[di+libFirst], ax
	mov	ax, entry_
	mov	es:[di+libCurrent], ax
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
ReadDirectory endp

; Find a file by name. The function is -1 for an exact name, 0 for the first match
; of a pattern and 1 for the next match.
gxFindFile proc far uses ds es si di, library:dword, name_:dword, entry_:dword, function_:word
	local	result:word
	local	oldSearchBuffer[6]:byte
	local	paddedName[14]:byte
	local	localSearch[128]:byte
	local	nameCopy[128]:byte
	LoadData
	lds	si, library
	cmp	byte ptr [si], 0
	je	SearchDisk
	cmp	byte ptr [si], 1
	je	GoToLibrary
	cmp	byte ptr [si], 2
	je	GoToLibrary
	mov	result, -12
	jmp	Finish
GoToLibrary:
	jmp	SearchLibrary
SearchDisk:
	mov	ah, 2Fh
	int	21h
	mov	ax, es
	mov	word ptr oldSearchBuffer+2, ax
	mov	word ptr oldSearchBuffer, bx
	push	ds
	mov	ax, ss
	mov	ds, ax
	lea	dx, localSearch
	mov	ah, 1Ah
	int	21h
	pop	ds
	cmp	function_, -1
	je	FirstOnDisk
	push	ds
	LoadData
	mov	dx, offset searchBuffer
	mov	ah, 1Ah
	int	21h
	pop	ds
	cmp	function_, 1
	je	NextOnDisk
FirstOnDisk:
	LoadData
	push	ds
	cld
	push	dx
	mov	dx, word ptr name_+2
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, word ptr name_
	mov	di, bp
	sub	di, 116h
	mov	word ptr name_+2, es
	mov	word ptr name_, di
CopyDiskName:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyDiskName
	pop	ds
	xor	cx, cx
	push	dx
	mov	dx, ss
	mov	ds, dx
	pop	dx
	mov	dx, bp
	sub	dx, 116h
	mov	ah, 4Eh
	int	21h
	jae	FoundOnDisk
	mov	result, -14
	jmp	short RestoreSearch
NextOnDisk:
	mov	ah, 4Fh
	int	21h
	jae	FoundOnDisk
	mov	result, -14
	jmp	short RestoreSearch
FoundOnDisk:
	mov	ah, 2Fh
	int	21h
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, bx
	les	di, entry_
	mov	byte ptr es:[di], 0
	xor	ax, ax
	mov	es:[di+entryOffset], ax
	mov	es:[di+entryOffset+2], ax
	mov	ax, [si+1Ah]
	mov	es:[di+entrySize], ax
	mov	ax, [si+1Ch]
	mov	es:[di+entrySize+2], ax
	mov	ax, [si+18h]
	mov	es:[di+entryDate], ax
	mov	ax, [si+16h]
	mov	es:[di+entryTime], ax
	add	si, 1Eh
	add	di, 1
	mov	cx, 0Ch
PadNameByte:
	cmp	byte ptr [si], 0
	je	PadExtension
	cmp	byte ptr [si], 2Eh
	jne	CopyFoundByte
PadToDot:
	cmp	cx, 4
	je	CopyFoundByte
	mov	byte ptr es:[di], 20h
	inc	di
	loop	PadToDot
CopyFoundByte:
	movsb
	loop	PadNameByte
	jmp	short EndName
PadExtension:
	mov	byte ptr es:[di], 20h
	inc	di
	loop	PadExtension
EndName:
	mov	byte ptr es:[di-4], 2Eh
	mov	byte ptr es:[di], 0
	mov	result, 0
RestoreSearch:
	lds	dx, dword ptr oldSearchBuffer
	mov	ah, 1Ah
	int	21h
	jmp	Finish
SearchLibrary:
	push	ds
	cld
	push	dx
	mov	dx, word ptr name_+2
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, word ptr name_
	mov	di, bp
	sub	di, 116h
	mov	word ptr name_+2, es
	mov	word ptr name_, di
CopyLibraryName:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyLibraryName
	pop	ds
	push	dx
	mov	dx, ss
	mov	ds, dx
	pop	dx
	mov	si, bp
	sub	si, 116h
	les	di, library
	add	di, 56h
	cmp	function_, -1
	jne	PatternReady
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	lea	di, paddedName
PatternReady:
	mov	ax, es
	mov	word ptr name_+2, ax
	mov	word ptr name_, di
	cmp	function_, 1
	je	ChooseStart
	push	si
UppercaseByte:
	mov	al, [si]
	or	al, al
	je	ExpandPattern
	cmp	al, 7Ah
	ja	StoreUppercase
	cmp	al, 61h
	jb	StoreUppercase
	and	al, 0DFh
StoreUppercase:
	mov	[si], al
	inc	si
	jmp	short UppercaseByte
ExpandPattern:
	pop	si
	xor	bx, bx
	mov	cx, 8
ExpandByte:
	mov	al, [si]
	or	al, al
	je	PatternSpace
	cmp	al, 2Eh
	je	PatternSpace
	cmp	al, 2Ah
	jne	PatternLetter
	mov	byte ptr es:[bx+di], 3Fh
	jmp	short NextPatternByte
PatternSpace:
	mov	byte ptr es:[bx+di], 20h
	jmp	short NextPatternByte
PatternLetter:
	mov	es:[bx+di], al
	inc	si
NextPatternByte:
	inc	bx
	loop	ExpandByte
	cmp	bx, 0Ch
	jae	ChooseStart
	mov	byte ptr es:[bx+di], 2Eh
	inc	bx
SkipToDot:
	cmp	byte ptr [si], 0
	je	ExpandExtension
	cmp	byte ptr [si], 2Eh
	je	SkipDot
	inc	si
	jmp	short SkipToDot
SkipDot:
	inc	si
ExpandExtension:
	mov	cx, 3
	jmp	short ExpandByte
ChooseStart:
	lds	si, library
	les	di, dword ptr [si+libDirectory]
	cmp	function_, 1
	jne	FromFirst
	mov	ax, [si+libSearch]
	mov	[si+libCurrent], ax
	jmp	short NextLibraryEntry
FromFirst:
	mov	word ptr [si+libCurrent], 0
	cmp	word ptr [si+libCount], 0
	je	NoMatch
	cmp	word ptr [si+libFirst], 0
	je	CompareEntry
LoadEntries:
	mov	ax, word ptr library+2
	push	ax
	mov	ax, word ptr library
	push	ax
	mov	ax, [si+libCurrent]
	push	ax
	call	ReadDirectory
	cmp	ax, 0
	je	CompareEntry
	mov	result, ax
	jmp	Finish
CompareEntry:
	les	di, dword ptr [si+libDirectory]
	mov	ax, [si+libCurrent]
	sub	ax, [si+libFirst]
	mov	bx, 1Ah
	mul	bx
	add	di, ax
	lds	si, name_
	mov	cx, 0Ch
	xor	bx, bx
CompareLetter:
	mov	al, [bx+si]
	mov	ah, es:[bx+di+1]
	inc	bx
	cmp	al, 3Fh
	jne	LetterCompared
	mov	al, ah
LetterCompared:
	cmpb	al, ah
	loope	CompareLetter
	je	FoundInLibrary
NextLibraryEntry:
	lds	si, library
	inc	word ptr [si+libCurrent]
	mov	ax, [si+libCurrent]
	cmp	ax, [si+libCount]
	jb	CheckBuffered
NoMatch:
	mov	result, -14
	jmp	short Finish
CheckBuffered:
	mov	ax, [si+libCurrent]
	sub	ax, [si+libFirst]
	cmp	ax, [si+libCapacity]
	jb	CompareEntry
	jmp	short LoadEntries
FoundInLibrary:
	push	dx
	mov	dx, es
	mov	ds, dx
	pop	dx
	mov	si, di
	les	di, entry_
	cld
	mov	cx, 1Ah
	rep movsb
	lds	si, library
	les	di, entry_
	mov	dx, [si+libStart+2]
	mov	ax, [si+libStart]
	add	es:[di+entryOffset], ax
	adc	es:[di+entryOffset+2], dx
	cmp	function_, -1
	je	Success
	mov	ax, [si+libCurrent]
	mov	[si+libSearch], ax
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxFindFile endp

; Open a file, or move to its start inside the library. Returns the handle.
gxOpenFile proc far uses ds es si di, library:dword, nameSeg:word, nameOff:word, entry_:dword
	local	result:word
	local	name_[130]:byte
	LoadData
	mov	ax, word ptr library+2
	push	ax
	mov	ax, word ptr library
	push	ax
	mov	ax, nameSeg
	push	ax
	mov	ax, nameOff
	push	ax
	mov	ax, word ptr entry_+2
	push	ax
	mov	ax, word ptr entry_
	push	ax
	mov	ax, -1
	push	ax
	call	gxFindFile
	cmp	ax, 0
	je	CheckLibrary
	mov	result, ax
	jmp	Finish
CheckLibrary:
	lds	si, library
	cmp	byte ptr [si], 0
	je	CopyFileName
	cmp	byte ptr [si], 1
	je	SeekInLibrary
	cmp	byte ptr [si], 2
	je	SeekInLibrary
	mov	result, -12
	jmp	short Finish
CopyFileName:
	push	ds
	cld
	push	dx
	mov	dx, nameSeg
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, nameOff
	mov	di, bp
	sub	di, 84h
	mov	nameSeg, es
	mov	nameOff, di
CopyFileNameByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyFileNameByte
	pop	ds
	push	ds
	mov	ah, 30h
	int	21h
	xor	ah, ah
	cmp	al, 2
	jbe	OpenFileShared
	mov	ah, 40h
OpenFileShared:
	mov	dx, nameOff
	push	dx
	mov	dx, nameSeg
	mov	ds, dx
	pop	dx
	mov	al, 0
	or	al, ah
	mov	ah, 3Dh
	int	21h
	pop	ds
	jae	KeepHandle
	mov	result, -1
	jmp	short Finish
KeepHandle:
	lds	si, library
	mov	[si+libHandle], ax
	mov	result, ax
	jmp	short Finish
SeekInLibrary:
	mov	ax, [si+libHandle]
	mov	result, ax
	les	di, entry_
	mov	bx, ax
	mov	cx, es:[di+entryOffset+2]
	mov	dx, es:[di+entryOffset]
	mov	al, 0
	mov	ah, 42h
	int	21h
Finish:
	mov	ax, result
	ret
gxOpenFile endp

; Close a file. A file inside a library stays open with the library.
gxCloseFile proc far uses ds es si di, library:dword
	local	result:word
	LoadData
	lds	si, library
	cmp	byte ptr [si], 0
	je	CloseHandle_
	cmp	byte ptr [si], 1
	je	Success
	cmp	byte ptr [si], 2
	je	Success
	mov	result, -12
	jmp	short Finish
CloseHandle_:
	mov	bx, [si+libHandle]
	mov	ah, 3Eh
	int	21h
	jae	Success
	mov	result, -33
	jmp	short Finish
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxCloseFile endp

; Create a file. This is not possible inside a library.
gxCreateFile proc far uses ds es si di, library:dword, nameSeg:word, nameOff:word
	local	result:word
	local	name_[130]:byte
	LoadData
	lds	si, library
	cmp	byte ptr [si], 0
	je	CopyNewName
	cmp	byte ptr [si], 1
	je	CannotCreate
	cmp	byte ptr [si], 2
	je	CannotCreate
	mov	result, -12
	jmp	short Finish
CopyNewName:
	push	ds
	cld
	push	dx
	mov	dx, nameSeg
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, nameOff
	mov	di, bp
	sub	di, 84h
	mov	nameSeg, es
	mov	nameOff, di
CopyNewByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyNewByte
	pop	ds
	push	ds
	mov	cx, 0
	mov	dx, nameOff
	push	dx
	mov	dx, nameSeg
	mov	ds, dx
	pop	dx
	mov	ah, 3Ch
	int	21h
	pop	ds
	jae	KeepNewHandle
	mov	result, -1
	jmp	short Finish
CannotCreate:
	mov	result, -1
	jmp	short Finish
KeepNewHandle:
	lds	si, library
	mov	[si+libHandle], ax
	mov	result, ax
Finish:
	mov	ax, result
	ret
gxCreateFile endp

; Delete a file. This is not possible inside a library.
gxDeleteFile proc far uses ds es si di, library:dword, nameSeg:word, nameOff:word
	local	result:word
	local	nameAsPassed[124]:byte
	local	name_:dword
	LoadData
	lds	si, library
	cmp	byte ptr [si], 0
	je	CopyOldName
	cmp	byte ptr [si], 1
	je	CannotDelete
	cmp	byte ptr [si], 2
	je	CannotDelete
	mov	result, -12
	jmp	short Finish
CopyOldName:
	push	ds
	cld
	push	dx
	mov	dx, nameSeg
	mov	ds, dx
	pop	dx
	push	dx
	mov	dx, ss
	mov	es, dx
	pop	dx
	mov	si, nameOff
	mov	di, bp
	sub	di, 82h
	mov	nameSeg, es
	mov	nameOff, di
CopyOldByte:
	movsb
	cmp	byte ptr [si-1], 0
	jne	CopyOldByte
	pop	ds
	lea	dx, nameAsPassed
	push	ds
	mov	ax, ss
	mov	ds, ax
	mov	ah, 41h
	int	21h
	pop	ds
	jae	Success
	mov	result, -4
	jmp	short Finish
CannotDelete:
	mov	result, -4
	jmp	short Finish
Success:
	mov	result, 0
Finish:
	mov	ax, result
	ret
gxDeleteFile endp
	end
