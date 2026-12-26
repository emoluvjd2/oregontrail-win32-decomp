; Shared definitions for the Genus modules.
; Offsets follow the image and font headers described in genus.h.

imgSignature	equ	0
imgVersion	equ	2
imgMode		equ	4
imgLeft		equ	6
imgTop		equ	8
imgRight	equ	0Ah
imgBottom	equ	0Ch
imgDisplayWidth	equ	0Eh
imgDisplayHeight equ	10h
imgPlanes	equ	12h
imgBitsPerPixel	equ	13h
imgStride	equ	14h
imgMemoryType	equ	16h
imgPixels	equ	18h
imgPaletteType	equ	1Ch
imgPalette	equ	1Eh
imgHandle	equ	22h
imgPageCount	equ	24h
imgNextPage	equ	26h
imgFirstSlot	equ	28h
imgSlotCount	equ	2Ah
imgWidth	equ	2Ch
imgHeight	equ	2Eh
imgRowBytes	equ	30h
imgEdgeMask	equ	32h
imgInverseMask	equ	33h
imgPlaneRows	equ	34h
imgSwapName	equ	36h
imgColorFormat	equ	74h

; One modeRecords entry in gxSD.
dispNumber	equ	0
dispBIOSMode	equ	16h
dispBits	equ	17h
dispWidth	equ	18h
dispHeight	equ	1Ah
dispRowBytes	equ	1Ch
dispPlanes	equ	1Eh
dispPages	equ	1Fh
dispSegment	equ	20h
dispPageSize	equ	22h
dispPaletteType	equ	24h
dispPixelAddr	equ	26h
dispPutImage	equ	2Ah
dispGetImage	equ	2Ch
dispFromVirtual	equ	2Eh
dispToVirtual	equ	30h
DISPLAY_SIZE	equ	36h

; An open library, and one entry in its directory.
libType		equ	0
libName		equ	1
libHandle	equ	42h
libCount	equ	44h
libStart	equ	46h
libFirst	equ	4Ah
libCurrent	equ	4Ch
libCapacity	equ	4Eh
libDirectory	equ	50h
libSearch	equ	54h
libPattern	equ	56h
libBuffer	equ	64h
entryType	equ	0
entryName	equ	1
entryOffset	equ	0Eh
entrySize	equ	12h
entryDate	equ	16h
entryTime	equ	18h

IMAGE_SIGNATURE	equ	0CA00h
FONT_SIGNATURE	equ	0CA10h

fontSignature	equ	0
fontType	equ	2
fontFirstChar	equ	4
fontLastChar	equ	6
fontHeight	equ	8
fontSheetWidth	equ	0Ah
fontAscent	equ	0Ch
fontDescent	equ	0Eh
fontAlignment	equ	10h
fontInk		equ	12h
fontPaper	equ	14h
fontDirection	equ	16h
fontFace	equ	18h
fontOperation	equ	1Ah
fontUnderline	equ	1Ch
fontFixedSpacing equ	1Eh
fontLetterSpacing equ	20h
fontMaxWidth	equ	22h
fontImage	equ	24h
fontOffsets	equ	0A4h
fontWidths	equ	0A8h

; The txStatus block in txSD. statTarget is 1 while text goes to an offscreen image.
statFont	equ	0
statTarget	equ	4
statImage	equ	6
statKind	equ	0Ah
statPage	equ	0Ch
statClip	equ	10h
statLeft	equ	12h
statTop		equ	14h
statRight	equ	16h
statBottom	equ	18h
statOriginX	equ	1Eh
statOriginY	equ	20h
statViewRight	equ	22h
statViewBottom	equ	24h

FACE_BOLD	equ	1
FACE_UNDERLINE	equ	4
FACE_FIXED	equ	10h
FACE_CLEAR	equ	20h

; DS holds the program's data group while a Genus routine runs.
LoadData macro
	mov	ax, @data
	mov	ds, ax
	endm

; The drawing routine for a display is reached by a jump, not a call, so it
; uses the variables of the routine that jumped to it and returns for it.
LeaveDriver macro argbytes
	pop	di
	pop	si
	pop	es
	pop	ds
	mov	sp, bp
	pop	bp
	retf	argbytes
	endm

; Turbo Assembler shortens a far jump inside the module and the linker would
; have done it anyway. Keep the long form, which the linker then replaces.
FarJump macro target
	ifdef	@Version
	jmp	far ptr target
	else
	nosmart
	jmp	far ptr target
	smart
	endif
	endm

; The grStatus block in grSV. grGetState and grSetState copy all 58h bytes.
grsTarget	equ	0
grsKind		equ	2
grsImage	equ	4
grsPage		equ	8
grsPageStart	equ	0Ah
grsColor	equ	0Ch
grsBackColor	equ	0Eh
grsFirstPixel	equ	10h		; 1 if a line draws the point it starts from
grsX		equ	12h
grsY		equ	14h
grsOperation	equ	16h
grsClipping	equ	18h		; 1 if drawing is clipped
grsClipLeft	equ	1Ah
grsClipTop	equ	1Ch
grsClipRight	equ	1Eh
grsClipBottom	equ	20h
grsFillPattern	equ	22h
grsFillColor	equ	24h
grsFillTransparent equ	26h		; 1 leaves the gaps in a pattern alone
grsLinePattern	equ	28h
grsLineWidth	equ	2Ah
grsOriginX	equ	2Ch
grsOriginY	equ	2Eh
grsScreenX	equ	30h
grsScreenY	equ	32h
grsViewLeft	equ	34h
grsViewTop	equ	36h
grsViewRight	equ	38h
grsViewBottom	equ	3Ah
grsWorld	equ	3Ch
grsWorldLeft	equ	3Eh
grsWorldTop	equ	40h
grsWorldRight	equ	42h
grsWorldBottom	equ	44h
grsScaleX	equ	46h
grsScaleY	equ	4Ah
grsWorldFlip	equ	4Eh
GR_STATE_SIZE	equ	58h
GR_WORLD_SCALE	equ	2710h

; An input event, seven words long. See struct Input in genus.h.
eventMask	equ	0
eventKey	equ	2
eventState	equ	4
eventX		equ	6
eventY		equ	8
eventTime	equ	0Ah
EVENT_SIZE	equ	0Eh

; The 128-byte header of a PCX file. See struct PcxHeader in genus.h.
pcxManufacturer	equ	0
pcxVersion	equ	1
pcxEncoding	equ	2
pcxBitsPerPixel	equ	3
pcxLeft		equ	4
pcxTop		equ	6
pcxRight	equ	8
pcxBottom	equ	0Ah
pcxHorizontalDpi equ	0Ch
pcxVerticalDpi	equ	0Eh
pcxPalette	equ	10h
pcxPlanes	equ	41h
pcxBytesPerLine	equ	42h
pcxPaletteType	equ	44h
pcxScreenWidth	equ	46h
pcxScreenHeight	equ	48h
PCX_HEADER_SIZE	equ	80h

; One record in grDisps or grVirts. The two routines are far pointers.
devNumber	equ	0
devAspect	equ	1
devRowBytes	equ	2
devDrawLine	equ	4
devClearArea	equ	0Ah
DEVICE_SIZE	equ	0Eh

; An image with a transparent color. See struct FXImage in genus.h.
fxiSignature	equ	0
fxiKeyColor	equ	2
fxiSource	equ	4
fxiMask		equ	8
fxiShared	equ	8Ch		; 1 if the mask uses the pixels of the source
FXI_SIZE	equ	8Eh
FXI_SIGNATURE	equ	0CA20h

; The header at the start of a font file.
fileFirstChar	equ	24h
fileLastChar	equ	26h
fileAscent	equ	2Ah
fileDescent	equ	2Eh
fileMaxWidth	equ	34h
fileOffsets	equ	48h
fileHeight	equ	52h
