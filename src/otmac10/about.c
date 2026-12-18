/* Macintosh diskette About panel, system information and owner name.
   DLOG 2001 holds both the About panel and the first-run form. */
#include <Dialogs.h>
#include <Events.h>
#include <Files.h>
#include <Memory.h>
#include <OSUtils.h>
#include <Resources.h>
#include <SegLoad.h>
#include <TextEdit.h>
#include <ToolUtils.h>

#pragma segment About

enum { enterKey = 3, backspaceKey = 8, tabKey = 9, returnKey = 13,
       escapeKey = 27, leftKey = 28, rightKey = 29, upKey = 30,
       downKey = 31, deleteKey = 127 };
enum { aboutDialog = 2001, colorPicture = 10256,
       machineNames = 2000, processorNames = 2001,
       creditsNames = 2003, systemLabels = 2004, applicationStrings = 3000 };
enum { registrationID = 4, personalizedCopy = 0xe3, anonymousCopy = 0x2f };

/* MECC 4 holds three Pascal strings and a format tag on diskette. */
typedef struct {
    Str31 owner, organization, extra;
    long edition;
} Registration;

/* Low-memory globals for the current app, click interval and heap. */
#define CurApName ((unsigned char *)0x0910)
#define DblTime (*(long *)0x02f0)
#define ApplLimit (*(Ptr *)0x0130)
#define ApplZone (*(Ptr *)0x02aa)

unsigned char registrationCaption[16] = DISK_MESSAGE(registrationCaption);
unsigned char getUserError[14] = "\pGetUserInfo";
unsigned char releaseUserError[32] = DISK_MESSAGE(releaseUserError);
char getVersionError[14] = "GetVersNumber";
char releaseVersionError[34] = DISK_MESSAGE(releaseVersionError);
unsigned char changeKeyError[34] = DISK_MESSAGE(changeKeyError);
unsigned char updateKeyError[32] = DISK_MESSAGE(updateKeyError);

Str255 applicationName;
short showOwner, applicationVolume, applicationFile;
short applicationLocked, diskLocked, pendingRegistration;
short showSystemInfo;
Rect creditArea;
Boolean colorDisplay;
SysEnvRec systemInfo;

void CenterDialog(DialogPtr dialog);
void CenterDialogBounds(Rect *bounds);
void FrameButton(ControlHandle button);
void ShowWarning(Str255 text);
void ReportError(short error, const unsigned char *routine);
void FormatAmount(long value, Str255 text);
short TextFits(char c, short paste, short width, TEHandle edit);
pascal void NumToString(long number, Str255 text);
pascal void CopyString(const unsigned char *source, unsigned char *destination);
pascal void AppendString(const unsigned char *suffix, Str255 text);
pascal void TrimSpaces(Str255 text);
void EncodeAboutString(Str255 text);
void DrawCredits(void);
void DrawSystemInfo(void);
void DrawCreditPanel(DialogPtr dialog);
void DrawAboutDialog(DialogPtr dialog);
void GetVersNumber(Str255 text);
void GetUserInfo(Str255 owner, Str255 organization, Str255 extra);
pascal Boolean FilterAboutDialog(DialogPtr dialog, EventRecord *event, short *item);
pascal Boolean FilterUnlockDialog(DialogPtr dialog, EventRecord *event, short *item);
pascal Boolean FilterNameField(DialogPtr dialog, EventRecord *event, short *item);
void UnlockDialog(void);
void PersonalizeDialog(void);
void CancelStartup(void);
Boolean ValidateResponse(const unsigned char *challenge, const unsigned char *entered);
void FormatHex(long value, Str255 text);
static void RegistrationResponse(const unsigned char *challenge, Str255 text);

/* The picture and registration link share the same double-click
   clock. A second click within DblTime acts on the current item. */
void AboutDialog(short modifiers)
{
#pragma unused(modifiers)
    DialogPtr dialog;
    GrafPtr saved;
    Rect bounds;
    short kind;
    Handle handle;
    ControlHandle control;
    short item;
    Str255 owner, organization, extra, version;
    PicHandle picture;
    long now;
    short i;
    long lastClick, doubleTime;

    showSystemInfo = 0;
    GetPort(&saved);
    dialog = GetNewDialog(aboutDialog, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        for (i = 15; i <= 20; ++i)
            HideDItem(dialog, i);
        GetVersNumber(version);
        GetDItem(dialog, 2, &kind, &handle, &bounds);
        SetIText(handle, version);
        if (pendingRegistration) {
            GetDItem(dialog, 12, &kind, &handle, &bounds);
            /* Item 12 identifies the owner. Item 13 opens the name dialog. */
            GetIndString(owner, applicationStrings, 27);
            SetIText(handle, owner);
            GetUserInfo(owner, organization, extra);
            GetDItem(dialog, 3, &kind, &handle, &bounds);
            SetIText(handle, owner);
            GetDItem(dialog, 4, &kind, &handle, &bounds);
            SetIText(handle, organization);
            GetDItem(dialog, 5, &kind, &handle, &bounds);
            SetIText(handle, extra);
            ShowDItem(dialog, 13);
        } else {
            if (showOwner) {
                GetUserInfo(owner, organization, extra);
                GetDItem(dialog, 3, &kind, &handle, &bounds);
                SetIText(handle, owner);
                GetDItem(dialog, 4, &kind, &handle, &bounds);
                SetIText(handle, organization);
                GetDItem(dialog, 5, &kind, &handle, &bounds);
                SetIText(handle, extra);
            } else {
                HideDItem(dialog, 3);
                HideDItem(dialog, 4);
                HideDItem(dialog, 5);
                HideDItem(dialog, 12);
            }
            HideDItem(dialog, 13);
        }
        if (colorDisplay) {
            picture = GetPicture(colorPicture);
            GetDItem(dialog, 9, &kind, &handle, &bounds);
            ReleaseResource(handle);
            DisposHandle(handle);
            SetDItem(dialog, 9, kind, (Handle)picture, &bounds);
        }
        lastClick = 0;
        doubleTime = DblTime;
        do {
            ModalDialog(FilterAboutDialog, &item);
            GetDItem(dialog, item, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            switch (item) {
            case 1:
                break;
            case 9:
                if (lastClick) {
                    now = TickCount();
                    if (lastClick + doubleTime > now) {
                        showSystemInfo = !showSystemInfo;
                        DrawCreditPanel(dialog);
                        lastClick = 0;
                    } else
                        lastClick = TickCount();
                } else
                    lastClick = TickCount();
                break;
            case 13:
                if (lastClick) {
                    now = TickCount();
                    if (lastClick + doubleTime > now) {
                        if (diskLocked || applicationLocked) {
                            GetIndString(owner, applicationStrings, 28);
                            ShowWarning(owner);
                        } else
                            UnlockDialog();
                        if (pendingRegistration == 0) {
                            HideDItem(dialog, 13);
                            GetDItem(dialog, 12, &kind, &handle, &bounds);
                            SetIText(handle, registrationCaption);
                            GetUserInfo(owner, organization, extra);
                            GetDItem(dialog, 3, &kind, &handle, &bounds);
                            SetIText(handle, owner);
                            GetDItem(dialog, 4, &kind, &handle, &bounds);
                            SetIText(handle, organization);
                            GetDItem(dialog, 5, &kind, &handle, &bounds);
                            SetIText(handle, extra);
                        }
                        DrawAboutDialog(dialog);
                        lastClick = 0;
                    } else
                        lastClick = TickCount();
                } else
                    lastClick = TickCount();
                break;
            }
        } while (item != 1);
    }
    SetPort(saved);
    DisposDialog(dialog);
}

/* Treat Return and Enter as a click on OK. Repaint the custom
   credit area when the Dialog Manager asks for an update. */
pascal Boolean FilterAboutDialog(DialogPtr dialog, EventRecord *event, short *item)
{
    Rect bounds;
    short kind;
    Handle control;
    ControlHandle button;
    Boolean handled = false;
    signed char key;

    if (event->what == keyDown) {
        key = event->message & charCodeMask;
        if (key == returnKey || key == enterKey) {
            *item = 1;
            GetDItem(dialog, 1, &kind, &control, &bounds);
            button = (ControlHandle)control;
            HiliteControl(button, inButton);
            handled = true;
        }
    } else if (event->what == updateEvt) {
        BeginUpdate(dialog);
        DrawAboutDialog(dialog);
        EndUpdate(dialog);
    }

    return handled;
}

/* Search only the application file. The registration record contains
   three encoded strings with 32 bytes reserved for each. */
void GetUserInfo(Str255 owner, Str255 organization, Str255 extra)
{
    Registration **user;
    short saved, error;

    saved = CurResFile();
    UseResFile(applicationFile);
    user = (Registration **)Get1Resource('MECC', registrationID);
    if (!user) {
        ReportError(ResError(), getUserError);
        return;
    }
    EncodeAboutString((**user).owner);
    EncodeAboutString((**user).organization);
    EncodeAboutString((**user).extra);
    CopyString((**user).owner, owner);
    CopyString((**user).organization, organization);
    CopyString((**user).extra, extra);
    ReleaseResource((Handle)user);
    error = ResError();
    if (error != 0)
        ReportError(error, releaseUserError);
    DisposHandle((Handle)user);
    UseResFile(saved);
}

/* Frame the default button and paint the custom panel before
   the Dialog Manager draws the standard controls. */
void DrawAboutDialog(DialogPtr dialog)
{
    Rect bounds;
    short kind;
    Handle control;

    GetDItem(dialog, 1, &kind, &control, &bounds);
    FrameButton((ControlHandle)control);
    DrawCreditPanel(dialog);
    DrawDialog(dialog);
}

/* Both views draw in item 6 with a local origin and clip. */
void DrawCreditPanel(DialogPtr dialog)
{
    Rect bounds, area;
    short kind;
    Handle handle;
    Str255 text;
    short width;
    RgnHandle saved;

    GetIndString(text, applicationStrings, showSystemInfo + 25);
    GetDItem(dialog, 8, &kind, &handle, &bounds);
    EraseRect(&bounds);
    width = StringWidth(text);
    bounds.right = bounds.left + width + 4;
    SetDItem(dialog, 8, kind, handle, &bounds);
    GetDItem(dialog, 7, &kind, &handle, &bounds);
    PenPat(&qd.gray);
    FrameRect(&bounds);
    PenNormal();
    GetDItem(dialog, 8, &kind, &handle, &bounds);
    SetIText(handle, text);

    saved = NewRgn();
    GetClip(saved);
    GetDItem(dialog, 6, &kind, &handle, &bounds);
    SetOrigin(-bounds.left, -bounds.top);
    area.left = area.top = 0;
    area.right = bounds.right - bounds.left;
    area.bottom = bounds.bottom - bounds.top;
    ClipRect(&area);
    EraseRect(&area);
    creditArea = area;
    if (showSystemInfo)
        DrawSystemInfo();
    else
        DrawCredits();
    SetOrigin(0, 0);
    SetClip(saved);
    DisposeRgn(saved);
}

/* The short version in vers 1 follows six bytes of numeric version
   and region information. */
void GetVersNumber(Str255 text)
{
    Handle resource;
    StringPtr version;
    short saved, error;

    saved = CurResFile();
    UseResFile(applicationFile);
    resource = Get1Resource('vers', 1);
    if (!resource) {
        ReportError(ResError(), (unsigned char *)getVersionError);
        return;
    }
    if (resource) {
        version = (StringPtr)&(*resource)[6];
        CopyString(version, text);
    }
    ReleaseResource(resource);
    error = ResError();
    if (error != 0)
        ReportError(error, (unsigned char *)releaseVersionError);
    DisposHandle(resource);
    UseResFile(saved);
}

void DrawKilobytes(long bytes, short x, short y)
{
    Str255 text;

    FormatAmount(bytes / 1024, text);
    MoveTo(x, y);
    DrawString(text);
    DrawChar('K');
}

/* Up to seven names fit in a centered column. A longer list uses
   two columns. After fourteen names, let TextEdit wrap a paragraph. */
void DrawCredits(void)
{
    short savedFont, savedSize, savedFace, height;
    Str255 text;
    short twoColumns;
    Str255 separator = "\p, ";
    short length;
    Ptr list, next;
    FontInfo font;
    short x, widest, rows, gap;
    short count, i, y, width;
    short done, paragraph;

    savedFont = qd.thePort->txFont;
    savedSize = qd.thePort->txSize;
    savedFace = qd.thePort->txFace;
    TextFont(3);
    TextSize(9);
    GetFontInfo(&font);
    height = font.ascent + font.descent;
    width = 0;
    count = 1;
    done = 0;
    do {
        GetIndString(text, creditsNames, count);
        if (text[0] > 0)
            ++count;
        else {
            done = 1;
            --count;
        }
    } while (!done);

    twoColumns = 0;
    paragraph = 0;
    if (count > 14)
        paragraph = 1;
    else if (count > 7)
        twoColumns = 1;
    if (paragraph) {
        /* TextBox takes a byte count. Reserve space for commas and
           spaces, then append the names without their length bytes. */
        length = 0;
        for (i = 1; i <= count; ++i) {
            GetIndString(text, creditsNames, i);
            length += text[0];
        }
        length += separator[0] * (count - 1L);
        list = NewPtrClear(length);
        next = list;
        for (i = 1; i <= count; ++i) {
            GetIndString(text, creditsNames, i);
            if (i != count)
                AppendString(separator, text);
            BlockMove((Ptr)&text[1], next, text[0]);
            next += text[0];
        }
        TextBox(list, length, &creditArea, 0);
        DisposPtr(list);
    } else if (twoColumns) {
        /* The widest name on the left sets the second column origin. */
        widest = 0;
        rows = count / 2;
        if (count % 2 > 0)
            ++rows;
        gap = (creditArea.bottom - creditArea.top - height * rows) / rows;
        y = height;
        x = 0;
        for (i = 1; i <= rows; ++i) {
            GetIndString(text, creditsNames, i);
            width = StringWidth(text);
            widest = width > widest ? width : widest;
            MoveTo(x, y);
            y += height + gap;
            DrawString(text);
        }
        x = widest + 15;
        y = height;
        for (i = rows + 1; i <= count; ++i) {
            GetIndString(text, creditsNames, i);
            MoveTo(x, y);
            y += height + gap;
            DrawString(text);
        }
    } else {
        gap = (creditArea.bottom - creditArea.top - height * count) / count;
        x = (creditArea.right - creditArea.left) / 2;
        y = height;
        for (i = 1; i <= count; ++i) {
            GetIndString(text, creditsNames, i);
            width = StringWidth(text);
            MoveTo(x - width / 2, y);
            y += height + gap;
            DrawString(text);
        }
    }
    TextFont(savedFont);
    TextSize(savedSize);
    TextFace(savedFace);
}

/* Advance one row and align the label to the left of the values. */
void DrawSystemLabel(short x, short *y, short index, short height, short gap)
{
    Str255 text;
    short width;

    GetIndString(text, systemLabels, index);
    *y += height + gap;
    width = StringWidth(text);
    MoveTo(x - (width + 2), *y);
    DrawString(text);
}

/* Unknown machine types and processors get their numeric code. */
void DrawSystemInfo(void)
{
    long largest;
    Str255 text;
    short type;
    long total;
    FontInfo font;
    short savedFont, savedSize, savedFace;
    short y, index;
    short height, gap, x;

    savedFont = qd.thePort->txFont;
    savedSize = qd.thePort->txSize;
    savedFace = qd.thePort->txFace;
    TextFont(3);
    TextSize(9);
    GetFontInfo(&font);
    height = font.ascent + font.descent;
    x = (creditArea.right - creditArea.left) / 2;
    gap = (creditArea.bottom - creditArea.top - 7 * height) / 7;
    y = -gap;
    index = 1;

    DrawSystemLabel(x, &y, index++, height, gap);
    type = systemInfo.machineType;
    GetIndString(text, machineNames, type + 1);
    if (text[0] == 0) {
        type = 0;
        GetIndString(text, machineNames, 1);
    }
    MoveTo(x + 2, y);
    DrawString(text);
    if (!type) {
        NumToString(systemInfo.machineType, text);
        DrawString(text);
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    type = systemInfo.processor;
    GetIndString(text, processorNames, type + 1);
    if (text[0] == 0) {
        type = 0;
        GetIndString(text, processorNames, 1);
    }
    MoveTo(x, y);
    DrawString(text);
    if (!type) {
        NumToString(systemInfo.processor, text);
        DrawString(text);
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    MoveTo(x, y);
    /* The high byte holds the major version. The low byte holds
       two decimal digits. Omit the last component when it is zero. */
    DrawChar((systemInfo.systemVersion >> 8) + '0');
    DrawChar('.');
    DrawChar(((systemInfo.systemVersion >> 4) & 15) + '0');
    if ((systemInfo.systemVersion & 15) != 0) {
        DrawChar('.');
        DrawChar((systemInfo.systemVersion & 15) + '0');
    }

    DrawSystemLabel(x, &y, index++, height, gap);
    NumToString(systemInfo.atDrvrVersNum, text);
    MoveTo(x, y);
    DrawString(text);

    DrawSystemLabel(x, &y, index++, height, gap);
    DrawKilobytes(ApplLimit - ApplZone, x, y);
    DrawSystemLabel(x, &y, index++, height, gap);
    /* A single allocation needs contiguous space. Report both the
       largest block and the sum of all space available after purging. */
    PurgeSpace(&total, &largest);
    DrawKilobytes(largest, x, y);
    DrawSystemLabel(x, &y, index++, height, gap);
    DrawKilobytes(total, x, y);
    TextFont(savedFont);
    TextSize(savedSize);
    TextFace(savedFace);
}

/* BitXor changes the string contents in place and leaves the Pascal
   length byte intact. Repeating the operation restores the string. */
void DecodeAboutString(Str255 text)
{
    short length;
    long value;
    unsigned char decoded;
    short i;

    length = text[0];
    if (length > 0) {
        for (i = 1; i <= length; ++i) {
            value = BitXor(text[i], 0xeb);
            decoded = value;
            text[i] = decoded;
        }
    }
}

void EncodeAboutString(Str255 text)
{
    DecodeAboutString(text);
}

/* Replace the registration record in the application resource file. */
void AddKeyResource(Registration **registration)
{
    FInfo info;
    Handle previous;
    short saved;
    OSErr error;

    saved = CurResFile();
    UseResFile(applicationFile);
    previous = Get1Resource('MECC', registrationID);
    if (previous) {
        RmveResource(previous);
        DisposHandle(previous);
        previous = 0;
    }
    DecodeAboutString((**registration).owner);
    DecodeAboutString((**registration).organization);
    DecodeAboutString((**registration).extra);
    AddResource((Handle)registration, 'MECC', registrationID, 0);
    error = ResError();
    if (error != 0)
        ReportError(error, changeKeyError);
    UpdateResFile(applicationFile);
    error = ResError();
    if (error != 0)
        ReportError(error, updateKeyError);
    ReleaseResource((Handle)registration);
    UseResFile(saved);
    if (error == 0) {
        GetFInfo(applicationName, applicationVolume, &info);
        info.fdFlags |= 0x40;
        SetFInfo(applicationName, applicationVolume, &info);
    }
}

/* Check write access before asking the owner to personalize the copy. */
void Personalize(void)
{
    Registration **registration;
    Str255 text;
    ParamBlockRec volume;
    ParamBlockRec file;
    Str255 volumeName;
    OSErr error;

    applicationFile = CurResFile();
    UseResFile(applicationFile);
    CopyString(CurApName, applicationName);
    GetVol(volumeName, &applicationVolume);
    pendingRegistration = true;
    showOwner = true;
    volume.volumeParam.ioCompletion = 0;
    volume.volumeParam.ioVolIndex = -1;
    volume.volumeParam.ioNamePtr = volumeName;
    volume.volumeParam.ioVRefNum = applicationVolume;
    error = PBGetVInfo(&volume, false);
    /* Check both the physical and software lock bits. */
    diskLocked = ((volume.volumeParam.ioVAtrb & 0x80)
        + (volume.volumeParam.ioVAtrb & 0x8000)) > 0;
    file.fileParam.ioCompletion = 0;
    file.fileParam.ioVRefNum = applicationVolume;
    file.fileParam.ioFVersNum = 0;
    file.fileParam.ioFDirIndex = 0;
    file.fileParam.ioNamePtr = applicationName;
    error = PBGetFInfo(&file, false);
    applicationLocked = file.fileParam.ioFlAttrib & 1;

    registration = (Registration **)GetResource('MECC', registrationID);
    if (!registration)
        CancelStartup();
    DetachResource((Handle)registration);
    if ((**registration).edition == personalizedCopy) {
        if ((**registration).owner[0] == 0) {
            if (!diskLocked && !applicationLocked) {
                PersonalizeDialog();
                pendingRegistration = false;
            } else {
                GetIndString(text, applicationStrings, 29);
                ShowWarning(text);
                ExitToShell();
            }
        } else
            pendingRegistration = false;
    } else if ((**registration).edition == anonymousCopy) {
        pendingRegistration = false;
        showOwner = false;
    } else
        pendingRegistration = true;
    DisposHandle((Handle)registration);
}

/* DLOG 2001 uses a different set of items for the first-run form. */
void PersonalizeDialog(void)
{
    DialogPtr dialog;
    GrafPtr saved;
    Rect bounds;
    short kind;
    Handle handle;
    ControlHandle control;
    short item;
    Str255 text;
    Registration **registration;

    GetPort(&saved);
    dialog = GetNewDialog(aboutDialog, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        /* The About box and the first-run form share this dialog.
           Hide the display controls, leaving the name fields and buttons. */
        HideDItem(dialog, 1);
        HideDItem(dialog, 3);
        HideDItem(dialog, 4);
        HideDItem(dialog, 5);
        HideDItem(dialog, 6);
        HideDItem(dialog, 7);
        HideDItem(dialog, 8);
        HideDItem(dialog, 12);
        HideDItem(dialog, 13);
        GetVersNumber(text);
        GetDItem(dialog, 2, &kind, &handle, &bounds);
        SetIText(handle, text);
        do {
            ModalDialog(FilterNameField, &item);
            GetDItem(dialog, item, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            switch (item) {
            case 15:
                GetDItem(dialog, 17, &kind, &handle, &bounds);
                GetIText(handle, text);
                TrimSpaces(text);
                if (text[0] > 0) {
                    registration = (Registration **)NewHandleClear(sizeof(Registration));
                    CopyString(text, (**registration).owner);
                    GetDItem(dialog, 18, &kind, &handle, &bounds);
                    GetIText(handle, text);
                    CopyString(text, (**registration).organization);
                    (**registration).edition = personalizedCopy;
                    AddKeyResource(registration);
                    if (registration)
                        DisposHandle((Handle)registration);
                } else {
                    GetIndString(text, applicationStrings, 31);
                    ShowWarning(text);
                    SelIText(dialog, 17, 0, 255);
                    item = 0;
                    DrawDialog(dialog);
                }
                break;
            case 16:
                ExitToShell();
                break;
            }
        } while (item != 15);
    }
    SetPort(saved);
    DisposDialog(dialog);
}

pascal Boolean FilterNameField(DialogPtr dialog, EventRecord *event, short *item)
{
#pragma unused(item)
    signed char c;
    short length;
    short printable;
    TEHandle edit;

    if (event->what == keyDown || event->what == autoKey) {
        if ((c = charCodeMask & event->message) == returnKey || c == enterKey) {
            event->message = tabKey;
            return false;
        }
    }
    if (event->what == keyDown || event->what == autoKey) {
        if (c == escapeKey || c == deleteKey) {
            event->message = backspaceKey;
            return false;
        }
        if (c == backspaceKey || c == tabKey || c == leftKey ||
            c == rightKey || c == upKey || c == downKey)
            return false;

        edit = ((DialogPeek)dialog)->textH;
        length = (**edit).teLength - ((**edit).selEnd - (**edit).selStart);
        /* Replace the selection before checking the Str31 limit. */
        printable = c >= ' ' && c <= 255;
        if (length < 31 && printable) {
            if (TextFits(c, false, 255, edit)) {
                TEKey(c, edit);
                return true;
            } else {
                SysBeep(1);
                return true;
            }
        }
        SysBeep(1);
        return true;
    }
    if (event->what == updateEvt) {
        BeginUpdate(dialog);
        DrawDialog(dialog);
        EndUpdate(dialog);
    }
    return false;
}

/* Ask for a response and a nonblank owner name. An invalid entry
   keeps the dialog open so the user can correct it. */
void UnlockDialog(void)
{
    DialogPtr dialog;
    GrafPtr saved;
    Rect bounds;
    short kind;
    Handle handle;
    ControlHandle control;
    short item;
    Str255 text, challenge, entered;
    Registration **registration = 0;

    GetPort(&saved);
    dialog = GetNewDialog(2007, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        GetDItem(dialog, 3, &kind, &handle, &bounds);
        FormatHex(TickCount(), challenge);
        /* Replace the first two digits of the tick count with a fixed
           prefix. RegistrationResponse reads that pair separately. */
        FormatHex(0x42, text);
        challenge[1] = text[7];
        challenge[2] = text[8];
        SetIText(handle, challenge);
        DrawDialog(dialog);
        do {
            ModalDialog(FilterUnlockDialog, &item);
            GetDItem(dialog, item, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            switch (item) {
            case 1:
                GetDItem(dialog, 6, &kind, &handle, &bounds);
                GetIText(handle, entered);
                if (entered[0] < 8) {
                    SysBeep(1);
                    item = 0;
                }
                if (ValidateResponse(challenge, entered)) {
                    GetDItem(dialog, 4, &kind, &handle, &bounds);
                    GetIText(handle, text);
                    TrimSpaces(text);
                    if (text[0] > 0) {
                        pendingRegistration = false;
                        registration = (Registration **)NewHandleClear(sizeof(Registration));
                        CopyString(text, (**registration).owner);
                        GetDItem(dialog, 5, &kind, &handle, &bounds);
                        GetIText(handle, text);
                        CopyString(text, (**registration).organization);
                        (**registration).edition = personalizedCopy;
                        AddKeyResource(registration);
                        if (registration)
                            DisposHandle((Handle)registration);
                    } else {
                        GetIndString(text, applicationStrings, 31);
                        ShowWarning(text);
                        SelIText(dialog, 4, 0, 255);
                        item = 0;
                    }
                } else {
                    GetIndString(text, applicationStrings, 30);
                    ShowWarning(text);
                    item = 0;
                }
                break;
            }
        } while (item != 1 && item != 2);
    }
    SetPort(saved);
    DisposDialog(dialog);
}

pascal Boolean FilterUnlockDialog(DialogPtr dialog, EventRecord *event, short *item)
{
#pragma unused(item)
    signed char c;
    short length, valid;
    TEHandle edit;

    if (event->what == keyDown || event->what == autoKey) {
        if ((c = charCodeMask & event->message) == returnKey || c == enterKey) {
            event->message = tabKey;
            return false;
        }
    }
    if ((event->what == keyDown || event->what == autoKey)
        && ((DialogPeek)dialog)->editField + 1 == 6) {
        if (c == escapeKey || c == deleteKey) {
            event->message = backspaceKey;
            return false;
        }
        if (c == backspaceKey || c == tabKey || c == leftKey ||
            c == rightKey || c == upKey || c == downKey)
            return false;

        edit = ((DialogPeek)dialog)->textH;
        length = (**edit).teLength - ((**edit).selEnd - (**edit).selStart);
        /* The original field accepts uppercase G as well as A through F. */
        valid = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'G')
            || (c >= 'a' && c <= 'f');
        if (length < 8 && valid) {
            c = (c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c;
            TEKey(c, edit);
            return true;
        }
        SysBeep(1);
        return true;
    }
    return false;
}

/* Center the stop alert by adjusting its resource bounds before
   displaying it. Dismissing the alert exits the application. */
void CancelStartup(void)
{
    Handle alert;
    Rect *bounds;
    short answer;

    alert = GetResource('ALRT', 2008);
    HLock(alert);
    bounds = (Rect *)*alert;
    CenterDialogBounds(bounds);
    HUnlock(alert);
    answer = StopAlert(2008, 0);
    ExitToShell();
}

Boolean ValidateResponse(const unsigned char *challenge, const unsigned char *entered)
{
    Str255 expected;
    short i;

    RegistrationResponse(challenge, expected);
    /* Compare the length byte too. */
    for (i = 0; i <= 8; ++i) {
        if (expected[i] != entered[i])
            return false;
    }
    return true;
}

/* Write eight uppercase digits, keeping leading zeroes. The
   length byte is separate from the eight characters. */
void FormatHex(long value, Str255 text)
{
    short i;
    char digits[] = {'0', '1', '2', '3', '4', '5', '6', '7',
                     '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

    text[0] = 8;
    for (i = text[0]; i >= 1; --i) {
        text[i] = digits[value & 15];
        value >>= 4;
    }
}

/* Read the high digit first. Each remaining digit leaves four
   more bits to its right in the result. */
unsigned long ParseHex(const unsigned char *text)
{
    short i;
    unsigned long digit;
    unsigned long result = 0;

    for (i = 1; i <= text[0]; ++i) {
        digit = text[i] >= 'A' && text[i] <= 'F' ? text[i] - ('A' - 10) : text[i] - '0';
        result += digit << ((text[0] - i) * 4);
    }
    return result;
}

/* The diskette iterates six times, advancing by 24 bytes each
   time. This reaches beyond the two initialized rows after the
   second iteration. Preserve the original indexing for comparison. */
static void RegistrationResponse(const unsigned char *challenge, Str255 text)
{
    long column, value, sum, digit;
    short i;
    signed char *p;
    Str255 prefix, result;
    long table[2][6] = {
        {0xea, 0xae, 0xba, 0xab, 0xac, 0xca},
        {0xae, 0xea, 0xab, 0xba, 0xca, 0xac}
    };

    prefix[0] = 2;
    prefix[1] = challenge[1];
    prefix[2] = challenge[2];
    column = ParseHex(prefix) - 0x42;
    p = (signed char *)&challenge[3];
    sum = 0;
    for (i = 0; i < 6; ++i, ++p) {
        digit = *p;
        sum += BitXor(digit, table[i][column]);
    }
    FormatHex(sum, result);
    prefix[1] = result[7];
    prefix[2] = result[8];
    value = ParseHex(challenge);
    value += value;
    FormatHex(value, text);
    text[1] = prefix[1];
    text[2] = prefix[2];
}
