/* Macintosh Control Manager callbacks for Page, Index and Picture.
   The names and capitalization survive after the return instructions. */
#include <Types.h>
#include <Quickdraw.h>
#include <Controls.h>
#include <Memory.h>
#include <OSUtils.h>
#include <Resources.h>

/* Unlike the game segments, the three custom controls carry MacsBug names. */
#pragma segment Controls

/* Control Manager message missing from MPW 3.1 Controls.h. */
#define calcCntlRgn 10
enum { kDisabled = 255 };

/* The Control Manager enters each resource at offset zero. MPW Link
   keeps the compiler's procedure order, so define the callbacks before
   their helpers. Both Page and Index need a local copy of GetColor. */
RGBColor *GetColor(AuxCtlPtr control, short part);
short Pt2Next(unsigned char *title, short *cursor);

enum { kLowerLeft = 1, kUpperRight = 2 };

/* Draw a page corner and return the selected side of its diagonal. */
pascal long PageCDEF(short variant, ControlHandle control, short message, long param)
{
    AuxCtlHandle auxHandle;
    AuxCtlPtr aux;
    Pattern gray;
    unsigned short *romVersion;
    RGBColor background;
    RGBColor foreground;
    PenState saved;
    RgnHandle triangle;
    Rect bounds;
    Point hit;
    ControlPtr ctl;
    Boolean color = false;
    long part = 0;
    short width, height;
    short diameter;

    GetPenState(&saved);
    PenNormal();
    HLock((Handle)control);
    ctl = *control;
    /* The page control retains the rounded tab setup used by IndexCDEF.
       Its diagonal drawing and hit test use the original rectangle. */
    diameter = ctl->contrlRect.bottom - ctl->contrlRect.top;
    bounds = ctl->contrlRect;
    bounds.right += bounds.right - bounds.left;

    switch (message) {
    case drawCntl:
        if (ctl->contrlVis) {
            /* Test the ROM revision in low memory before using Color QuickDraw. */
            romVersion = (unsigned short *)0x28E;
            if (*romVersion <= 0x3FFFU) {
                color = true;
                GetForeColor(&foreground);
                GetBackColor(&background);
                GetAuxCtl(control, &auxHandle);
                HLock((Handle)auxHandle);
                aux = *auxHandle;
            }
            if (color)
                RGBBackColor(GetColor(aux, cBodyColor));
            EraseRect(&ctl->contrlRect);
            if (color)
                RGBForeColor(GetColor(aux, cFrameColor));
            FrameRect(&ctl->contrlRect);
            MoveTo(ctl->contrlRect.right - 1, ctl->contrlRect.bottom - 1);
            LineTo(ctl->contrlRect.left + 1, ctl->contrlRect.top + 1);
            if (ctl->contrlHilite == kLowerLeft || ctl->contrlHilite == kUpperRight) {
                triangle = NewRgn();
                OpenRgn();
                if (ctl->contrlHilite == kLowerLeft) {
                    MoveTo(ctl->contrlRect.left + 1, ctl->contrlRect.top + 2);
                    LineTo(ctl->contrlRect.left + 1, ctl->contrlRect.bottom - 1);
                    LineTo(ctl->contrlRect.right - 1, ctl->contrlRect.bottom - 1);
                    LineTo(ctl->contrlRect.left + 1, ctl->contrlRect.top + 2);
                } else {
                    MoveTo(ctl->contrlRect.left + 1, ctl->contrlRect.top + 1);
                    LineTo(ctl->contrlRect.right - 1, ctl->contrlRect.top + 1);
                    LineTo(ctl->contrlRect.right - 1, ctl->contrlRect.bottom - 2);
                    LineTo(ctl->contrlRect.left + 1, ctl->contrlRect.top + 1);
                }
                CloseRgn(triangle);
                if (color) {
                    RGBForeColor(GetColor(aux, cTextColor));
                    PaintRgn(triangle);
                } else
                    InvertRgn(triangle);
                DisposeRgn(triangle);
            } else if (ctl->contrlHilite == kDisabled) {
                if (color) {
                    RGBForeColor(GetColor(aux, cTextColor));
                    RGBBackColor(GetColor(aux, cBodyColor));
                }
                /* Alternating pixels dim a disabled control. */
                ((long *)gray)[0] = 0xAA55AA55;
                ((long *)gray)[1] = 0xAA55AA55;
                PenPat(gray);
                PenMode(patBic);
                PaintRect(&ctl->contrlRect);
                PenNormal();
            }
            if (color) {
                HUnlock((Handle)auxHandle);
                RGBForeColor(&foreground);
                RGBBackColor(&background);
            }
        }
        break;

    case testCntl:
        hit = *(Point *)&param;
        if (ctl->contrlHilite != kDisabled && PtInRect(hit, &ctl->contrlRect)) {
            width = ctl->contrlRect.right - ctl->contrlRect.left;
            height = ctl->contrlRect.bottom - ctl->contrlRect.top;
            /* Split the rectangle on the same diagonal as the page fold. */
            if (hit.h - ctl->contrlRect.left + ctl->contrlRect.bottom - hit.v <
                (width + height) / 2)
                part = kLowerLeft;
            else
                part = kUpperRight;
        }
        break;

    case calcCRgns:
        /* The classic region message tags thumb requests with bit 31. */
        if ((param & 0x80000000) == 0x80000000)
            param &= 0x7FFFFFFF;
        /* fall through */
    case calcCntlRgn:
        RectRgn((RgnHandle)param, &ctl->contrlRect);
        break;
    }

    HUnlock((Handle)control);
    SetPenState(&saved);
    return part;
}

enum { kIndexWidth = 9, kIndexHeight = 35 };

/* Draw the vertical Index tab on the binding of the journal. */
pascal long IndexCDEF(short variant, ControlHandle control, short message, long param)
{
    AuxCtlHandle auxHandle;
    AuxCtlPtr aux;
    Pattern gray;
    unsigned short *romVersion;
    RGBColor background;
    RgnHandle oldClip;
    RGBColor foreground;
    PenState saved;
    RgnHandle clip;
    RgnHandle frame;
    Rect bounds;
    GrafPtr port;
    short height;
    Rect destination;
    unsigned short rows[kIndexHeight];
    BitMap label;
    ControlPtr ctl;
    short diameter;
    Boolean color = false;
    long part = 0;
    long savedA5;
    short width;

    GetPenState(&saved);
    PenNormal();
    HLock((Handle)control);
    ctl = *control;
    diameter = ctl->contrlRect.bottom - ctl->contrlRect.top;
    bounds = ctl->contrlRect;
    /* Draw the left half of a rounded rectangle, clipping at the spine. */
    bounds.right += bounds.right - bounds.left;

    switch (message) {
    case drawCntl:
        if (ctl->contrlVis) {
            /* The incoming A5 points at the caller's QuickDraw globals. */
            savedA5 = SetCurrentA5();
            port = **(GrafPtr **)savedA5;
            /* Test the ROM revision in low memory before using Color QuickDraw. */
            romVersion = (unsigned short *)0x28E;
            if (*romVersion <= 0x3FFFU) {
                color = true;
                GetForeColor(&foreground);
                GetBackColor(&background);
                GetAuxCtl(control, &auxHandle);
                HLock((Handle)auxHandle);
                aux = *auxHandle;
            }

            oldClip = NewRgn();
            GetClip(oldClip);
            clip = NewRgn();
            frame = NewRgn();
            OpenRgn();
            FrameRoundRect(&bounds, diameter, diameter);
            CloseRgn(frame);
            RectRgn(clip, &ctl->contrlRect);
            SectRgn(frame, clip, clip);
            SectRgn(oldClip, clip, clip);
            SetClip(clip);
            DisposeRgn(frame);
            DisposeRgn(clip);

            if (color) {
                if (ctl->contrlHilite == kDisabled || ctl->contrlHilite == 0)
                    RGBBackColor(GetColor(aux, cBodyColor));
                else
                    RGBBackColor(GetColor(aux, cTextColor));
            }
            EraseRoundRect(&bounds, diameter, diameter);

            /* Each row in the rotated "Index" label occupies one word. */
            rows[0] = 0x8080;
            rows[1] = 0xFF80;
            rows[2] = 0xFF80;
            rows[3] = 0x8080;
            rows[4] = 0x0000;
            rows[5] = 0x8400;
            rows[6] = 0xFC00;
            rows[7] = 0xFC00;
            rows[8] = 0x8400;
            rows[9] = 0x0400;
            rows[10] = 0xFC00;
            rows[11] = 0xF800;
            rows[12] = 0x8000;
            rows[13] = 0x7000;
            rows[14] = 0xFC00;
            rows[15] = 0x8400;
            rows[16] = 0x8400;
            rows[17] = 0x8480;
            rows[18] = 0xFF80;
            rows[19] = 0xFF80;
            rows[20] = 0x8000;
            rows[21] = 0x7000;
            rows[22] = 0xF800;
            rows[23] = 0xD400;
            rows[24] = 0x9400;
            rows[25] = 0x9C00;
            rows[26] = 0x5800;
            rows[27] = 0x0000;
            rows[28] = 0x8400;
            rows[29] = 0xCC00;
            rows[30] = 0x3C00;
            rows[31] = 0xBC00;
            rows[32] = 0xF800;
            rows[33] = 0xC400;
            rows[34] = 0x8400;

            label.baseAddr = (Ptr)rows;
            label.rowBytes = sizeof(short);
            label.bounds.left = 0;
            label.bounds.top = 0;
            label.bounds.right = kIndexWidth;
            label.bounds.bottom = kIndexHeight;
            width = ctl->contrlRect.right - ctl->contrlRect.left;
            height = ctl->contrlRect.bottom - ctl->contrlRect.top;
            destination.right = ctl->contrlRect.right - (width - kIndexWidth) / 4;
            destination.left = destination.right - kIndexWidth;
            destination.top = ctl->contrlRect.top + (height - kIndexHeight) / 2;
            destination.bottom = destination.top + kIndexHeight;
            if (color) {
                if (ctl->contrlHilite == kDisabled || ctl->contrlHilite == 0)
                    RGBForeColor(GetColor(aux, cTextColor));
                else
                    RGBForeColor(GetColor(aux, cBodyColor));
            }
            CopyBits(&label, &port->portBits, &label.bounds, &destination, srcCopy, 0);

            if (color)
                RGBForeColor(GetColor(aux, cFrameColor));
            FrameRoundRect(&bounds, diameter, diameter);
            MoveTo(ctl->contrlRect.right - 1, ctl->contrlRect.top);
            LineTo(ctl->contrlRect.right - 1, ctl->contrlRect.bottom);
            if (ctl->contrlHilite == kDisabled) {
                if (color) {
                    RGBForeColor(GetColor(aux, cTextColor));
                    RGBBackColor(GetColor(aux, cBodyColor));
                }
                InsetRect(&bounds, 1, 1);
                /* Alternating pixels dim a disabled control. */
                ((long *)gray)[0] = 0xAA55AA55;
                ((long *)gray)[1] = 0xAA55AA55;
                PenPat(gray);
                PenMode(patBic);
                PaintRect(&ctl->contrlRect);
                PenNormal();
                InsetRect(&bounds, -1, -1);
            } else if (color == false && ctl->contrlHilite != 0)
                InvertRoundRect(&bounds, diameter, diameter);
            SetClip(oldClip);
            DisposeRgn(oldClip);
            if (color) {
                HUnlock((Handle)auxHandle);
                RGBForeColor(&foreground);
                RGBBackColor(&background);
            }
        }
        break;

    case testCntl:
        if (ctl->contrlHilite != kDisabled && ptinrect((Point *)&param, &bounds) &&
            ptinrect((Point *)&param, &ctl->contrlRect))
            part = inButton;
        break;

    case calcCRgns:
        /* The classic region message tags thumb requests with bit 31. */
        if ((param & 0x80000000) == 0x80000000)
            param &= 0x7FFFFFFF;
        /* fall through */
    case calcCntlRgn:
        frame = NewRgn();
        OpenRgn();
        FrameRect(&ctl->contrlRect);
        CloseRgn(frame);
        OpenRgn();
        FrameRoundRect(&bounds, diameter, diameter);
        CloseRgn((RgnHandle)param);
        SectRgn(frame, (RgnHandle)param, (RgnHandle)param);
        DisposeRgn(frame);
        break;
    }

    HUnlock((Handle)control);
    SetPenState(&saved);
    return part;
}

enum { faceWidth = 42, faceHeight = 46, monoIconSize = 128 };

/* Each 42-pixel row has six blank bits at the right to align the next row. */
const unsigned short buttonDown[faceHeight][3] = {
    CD_BITMAP(buttonDown)
};

const unsigned short buttonUp[faceHeight][3] = {
    CD_BITMAP(buttonUp)
};



/* Draw and track the Picture button with a multiline title over an icon. */
pascal long IconPushButton(short variant, ControlHandle handle, short message, long parameter)
{
    ControlPtr control;
    short height, lines, length, y;
    short last;
    FontInfo font;
    Rect text;
    BitMap button, icon;
    Rect iconRect, face;
    long result = 0;
    RgnHandle clip, visible;
    PenState pen;
    GrafPtr port;

    /* The outer message test also guards the later region message.
       This leaves only the original calcCRgns path to the shared code. */
    if (message <= dispCntl) {
        GetPort(&port);
        GetPenState(&pen);
        PenNormal();
        HLock((Handle)handle);
        control = *handle;
        switch (message) {
        case drawCntl:
            if (control->contrlVis) {
                /* Clip the artwork and title to the whole control. */
                clip = NewRgn();
                GetClip(clip);
                visible = NewRgn();
                RectRgn(visible, &control->contrlRect);
                SectRgn(clip, visible, visible);
                SetClip(visible);
                DisposeRgn(visible);

                face = control->contrlRect;
                if (face.right - face.left > faceWidth)
                    face.right = face.left + faceWidth;
                face.top = (face.bottom + face.top - faceHeight) / 2;
                face.bottom = face.top + faceHeight;
                if (!parameter)
                    EraseRect(&control->contrlRect);
                if (control->contrlTitle[0]) {
                    /* The three saved text attributes share the stack slots
                       of the icon rectangle used after the title. */
                    iconRect.left = port->txFont;
                    iconRect.bottom = port->txFace;
                    iconRect.right = port->txSize;

                    if (variant < useWFont) {
                        TextFont(20);
                        TextFace(bold);
                        TextSize(14);
                    }
                    text = control->contrlRect;
                    text.left += 47;
                    if (text.left < text.right) {
                        /* Count the lines first. Pt2Next scans backward, so
                           draw the final line first and move upward. */
                        lines = 0;
                        last = control->contrlTitle[0];
                        do {
                            lines++;
                            Pt2Next(control->contrlTitle, &last);
                        } while (last >= 0);
                        GetFontInfo(&font);
                        height = font.ascent + font.descent + font.leading;
                        y = (text.bottom - text.top - lines * height) / 2;
                        y = text.bottom - y - font.leading - font.descent;
                        last = control->contrlTitle[0];
                        do {
                            MoveTo(text.left, y);
                            length = Pt2Next(control->contrlTitle, &last);
                            DrawText(control->contrlTitle, last + 2, length);
                            y -= height;
                        } while (last >= 0);
                        if (control->contrlHilite == kDisabled) {
                            /* Alternating dark pixels fade a disabled label. */
                            unsigned long gray[2];
                            gray[0] = 0xaa55aa55;
                            gray[1] = 0xaa55aa55;
                            PenPat((unsigned char *)gray);
                            PenMode(patBic);
                            PaintRect(&text);
                            PenNormal();
                        }
                    }
                    TextFont(iconRect.left);
                    TextFace(iconRect.bottom);
                    TextSize(iconRect.right);
                }
                /* Pressing the face shifts the icon four pixels right. */
                if (control->contrlHilite != 0 && control->contrlHilite != kDisabled) {
                    button.baseAddr = (Ptr)buttonDown;
                    iconRect.left = face.left + 8;
                } else {
                    button.baseAddr = (Ptr)buttonUp;
                    iconRect.left = face.left + 4;
                }
                button.rowBytes = 6;
                button.bounds.top = 0;
                button.bounds.left = 0;
                button.bounds.bottom = faceHeight;
                button.bounds.right = faceWidth;
                CopyBits(&button, &port->portBits, &button.bounds, &face, srcCopy, 0);
                if (control->contrlHilite != kDisabled && control->contrlData) {
                    iconRect.top = face.top + 7;
                    iconRect.bottom = iconRect.top + 32;
                    iconRect.right = iconRect.left + 32;
                    if (GetHandleSize(control->contrlData) == monoIconSize) {
                        HLock(control->contrlData);
                        icon.baseAddr = *control->contrlData;
                        icon.rowBytes = 4;
                        icon.bounds.top = 0;
                        icon.bounds.left = 0;
                        icon.bounds.bottom = 32;
                        icon.bounds.right = 32;
                        CopyBits(&icon, &port->portBits, &icon.bounds, &iconRect, srcOr, 0);
                        HUnlock(control->contrlData);
                    } else
                        PlotCIcon(&iconRect, (CIconHandle)control->contrlData);
                }
                SetClip(clip);
                DisposeRgn(clip);
            }
            break;
        case testCntl:
            if (control->contrlHilite != kDisabled && ptinrect((Point *)&parameter, &control->contrlRect))
                result = inButton;
            break;
        case calcCRgns:
            if ((parameter & 0x80000000L) != 0x80000000L)
                break;
            parameter &= 0x0fffffff;
        case calcCntlRgn:
            HidePen();
            OpenRgn();
            FrameRect(&control->contrlRect);
            CloseRgn((RgnHandle)parameter);
            ShowPen();
            break;
        case initCntl:
            /* Prefer the color icon. A monochrome ICON needs exactly
               32 rows of four bytes, without an icon mask. */
            if (control->contrlRfCon) {
                control->contrlData = (Handle)GetCIcon(control->contrlRfCon);
                if (!control->contrlData) {
                    control->contrlData = GetResource('ICON', control->contrlRfCon);
                    DetachResource(control->contrlData);
                    HNoPurge(control->contrlData);
                    SetHandleSize(control->contrlData, monoIconSize);
                }
            }
            break;
        case dispCntl:
            if (control->contrlData) {
                if (GetHandleSize(control->contrlData) == monoIconSize)
                    DisposHandle(control->contrlData);
                else
                    DisposCIcon((CIconHandle)control->contrlData);
            }
            break;
        }
        HUnlock((Handle)handle);
        SetPenState(&pen);
    }
    return result;
}

/* The Page and Index controls search backwards for a pen or background
   color. ctSize is the last valid index. Use entry zero as the fallback. */
RGBColor *GetColor(AuxCtlPtr control, short part)
{
    CCTabPtr colors = *control->acCTable;
    short count = colors->ctSize + 1;
    ColorSpec *color = &colors->ctTable[count];

    while (count--) {
        --color;
        if (color->value == part)
            return &color->rgb;
    }
    return &colors->ctTable[0].rgb;
}

/* Walk a Picture button's Pascal title from the end, one line per call.
   The cursor skips the carriage return, reaching -1 after the first line. */
short Pt2Next(unsigned char *title, short *cursor)
{
    enum { carriageReturn = 13 };
    short length = 0;
    short position = *cursor;

    title += position;
    while (position && *title-- != carriageReturn) {
        length++;
        position--;
    }
    position--;
    *cursor = position;
    return length;
}
