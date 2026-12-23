; DOS CD hunting. Both entry points read one byte per sprite
; pixel, and accept screen coordinates relative to the redraw rectangle.
; The caller rejects fully off-screen sprites. A zero span is still possible.
;
; In the CD's other overlays Borland C sets BP before reserving local
; storage. Here BP points at the first local, below the return address.
; A single Turbo Assembler pass sizes the forward jumps in the same
; way as the CD, including the spare byte on a shortened jump.
;
; The C arguments follow the saved BP and far return address. The sprite
; code reserves the whole work area before setting BP. DS:SI starts at
; the animal and ES:DI at the destination GX image. Both become pointers
; to pixels after clipping.

; Use the same large-model C linkage as the game. TASM supplies the
; leading underscores on the two public names.
.model large, C

WorkSize        equ 28
FirstArg        equ WorkSize + 6
Canvas          equ dword ptr [bp+FirstArg]
Animal          equ dword ptr [bp+FirstArg+4]
ScreenX         equ word ptr [bp+FirstArg+8]
ScreenY         equ word ptr [bp+FirstArg+10]
CanvasHeight    equ word ptr [bp+FirstArg+12]
CanvasWidth     equ word ptr [bp+FirstArg+14]
KeyColor        equ [bp+FirstArg+16]

; Common working area. Offsets 4 through 7 are unused by both entry points.
OriginX         equ word ptr [bp]
OriginY         equ word ptr [bp+2]
SourceX         equ word ptr [bp+8]
SourceY         equ word ptr [bp+10]
Rows            equ word ptr [bp+12]
Columns         equ word ptr [bp+14]
Facing          equ word ptr [bp+16]
SourceStride    equ word ptr [bp+18]
PlaneStride     equ word ptr [bp+20]
PixelBit        equ [bp+22]
OtherBits       equ [bp+24]
EndColumn       equ word ptr [bp+26]

; HuntItem and GXImage field offsets from the large-model C declarations.
AnimalImage     equ 0
FrameHeight     equ 8
FrameWidth      equ 10
FrameIndex      equ 12
Direction       equ 28
BytesPerLine    equ 20
Pixels          equ 24
FacingLeft      equ 2

; Clip a destination coordinate at zero, then compute the opposite edge
; as an unsigned value. A partially clipped sprite can end at the boundary.
FirstVisible macro position, origin
    local visible
        mov ax,position
        cmp ax,0
        jns visible
        xor ax,ax
visible:
        mov origin,ax
endm

Extent macro dimension, position, maximum, origin, span, empty
    local fits
        mov ax,[si+dimension]
        add ax,position
        cmp ax,maximum
        jb  fits
        mov ax,maximum
fits:
        sub ax,origin
        mov span,ax
        cmp ax,0
        je  empty
endm

; Negative screen coordinates skip that many pixels in the source.
SkipPixels macro position, skip
    local positive
        mov ax,position
        cmp ax,0
        mov ax,0
        jns positive
        sub ax,position
positive:
        mov skip,ax
endm

; A mirrored frame starts at the last pixel of the selected frame.
; The empty rectangle branch needs a nearby exit for an 8086 short jump.
BeginSprite macro planar, finish
    local empty,forward,selected
        push bp
        sub sp,WorkSize
        mov bp,sp
        push di
        push si
        push ds
        push es
        lds si,Animal
        les di,Canvas
        mov ax,es:[di+BytesPerLine]
        mov PlaneStride,ax
        les di,es:[di+Pixels]
        FirstVisible ScreenX,OriginX
        FirstVisible ScreenY,OriginY
        Extent FrameWidth,ScreenX,CanvasWidth,OriginX,Columns,empty
        Extent FrameHeight,ScreenY,CanvasHeight,OriginY,Rows,empty
        SkipPixels ScreenX,SourceX
        SkipPixels ScreenY,SourceY

        mov cx,[si+Direction]
    if planar
        mov Facing,cx           ; CL is needed for the plane mask
    endif
        mov ax,[si+FrameIndex]
        cmp cx,FacingLeft
        jne forward
        inc ax
        mul word ptr [si+FrameWidth]
        sub ax,SourceX
        dec ax
        jmp selected
empty:
        jmp finish
forward:
        mul word ptr [si+FrameWidth]
        add ax,SourceX
selected:
        mov SourceX,ax
        lds si,[si+AnimalImage]
        mov ax,[si+BytesPerLine]
        mov SourceStride,ax
        mul SourceY
        add ax,SourceX
        lds si,[si+Pixels]
        add si,ax

        ; DX counts output rows. MUL also writes DX. The caller supplies
        ; a single-segment image, so the high half of the offset is zero.
        xor dx,dx
    if planar
        mov ax,PlaneStride
        shl ax,1
        shl ax,1
        mul OriginY
    else
        mov ax,OriginY
        mul PlaneStride
    endif
        add di,ax
endm

EndSprite macro
        pop es
        pop ds
        pop si
        pop di
        add sp,WorkSize
        pop bp
        ret
endm

; In 256 colors the game compares the whole transparency word with a
; zero-extended pixel. See sprite.c for both paths written in C.
; BX counts down from the right edge. A mirrored row advances SI forward
; while writing the destination from right to left.
; The CD has an empty overlay just before the sprites. Naming the code
; segment leaves the model's default code segment unused.
.code HuntSprites
public CopyHunt256, CopyHunt16
CopyHunt256 proc far
        BeginSprite 0,done256
        add di,OriginX
        xor ax,ax
row256:
        mov bx,Columns
        dec bx
        cmp cx,FacingLeft
        jne normal256
        sub si,bx
mirror256:
        mov al,[si]
        cmp ax,word ptr KeyColor
        je  nextMirror
        mov es:[bx+di],al
nextMirror:
        inc si
        dec bx
        jns mirror256
        dec si
        add si,SourceStride
        add di,PlaneStride
        inc dx
        cmp dx,Rows
        jb  row256
        jmp done256
normal256:
        mov al,[bx+si]
        cmp ax,word ptr KeyColor
        je  nextNormal
        mov es:[bx+di],al
nextNormal:
        dec bx
        jns normal256
        add si,SourceStride
        add di,PlaneStride
        inc dx
        cmp dx,Rows
        jb  row256
done256:
        EndSprite
CopyHunt256 endp

; Each destination byte represents eight columns. Take one bit of the
; color in AL for the selected column and preserve its seven neighbors.
PutPlane macro
    local store
        mov cl,es:[bx+di]
        and cl,byte ptr OtherBits
        shr al,1
        jnc store
        or  cl,byte ptr PixelBit
store:
        mov es:[bx+di],cl
endm

; The low byte alone determines transparency in 16 colors. ES:DI points
; to the first of four consecutive planes in the current scan line.
PlanarRow macro stepSource
    local pixel,nextPixel
        push si
pixel:
        mov al,[si]
        cmp al,byte ptr KeyColor
        je  nextPixel
        push bx
        mov cx,7
        and bx,7
        sub cx,bx
        mov bx,1
        shl bx,cl
        mov word ptr PixelBit,bx
        xor bx,-1
        mov word ptr OtherBits,bx
        pop bx

        ; Divide the destination column by eight to obtain the byte.
        push bx
        shr bx,1
        shr bx,1
        shr bx,1
        PutPlane
    rept 3
        add bx,PlaneStride
        PutPlane
    endm
        pop bx
nextPixel:
        stepSource si
        inc bx
        cmp bx,EndColumn
        jb  pixel
        pop si
        add si,SourceStride
    rept 4
        add di,PlaneStride
    endm
        inc dx
        cmp dx,Rows
endm

CopyHunt16 proc far
        BeginSprite 1,done16
        mov bx,OriginX
        add bx,Columns
        mov EndColumn,bx
row16:
        mov bx,OriginX
        mov ax,Facing
        cmp ax,FacingLeft
        je  mirror16
        jmp normal16
mirror16:
        PlanarRow dec
        jb  anotherRow
        jmp done16
anotherRow:
        jmp row16
normal16:
        PlanarRow inc
        jae done16
        jmp anotherRow
done16:
        EndSprite
CopyHunt16 endp
end
