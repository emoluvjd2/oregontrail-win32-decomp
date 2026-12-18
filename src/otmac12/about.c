/* Macintosh diskette About panel, system information and owner name.
   Startup shows the owner information for up to two seconds. */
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
enum { aboutDialog = 2001, nameDialog = 2006, unlockDialog = 2007,
       startupDialog = 2101, colorPicture = 10256, startupTicks = 120 };
enum { systemMachineNames = -16395, machineNames = 2110, processorNames = 2111,
       creditsNames = 2003, systemLabels = 2112, aboutStrings = 2113 };
/* MECC 4 ends in a four-byte tag. The first three bytes spell ORG
   and the last byte distinguishes the two recognized formats. */
enum { registrationID = 4, personalizedCopy = 'ORG\220', anonymousCopy = 'ORG\326' };

/* MECC 4 holds four Pascal strings followed by an edition tag. */
typedef struct {
    Str31 caption, owner, organization, serial;
    OSType edition;
} Registration;

/* Low-memory globals for the current app, click interval and heap. */
#define CurApName ((unsigned char *)0x0910)
#define DblTime (*(long *)0x02f0)
#define ApplLimit (*(Ptr *)0x0130)
#define ApplZone (*(Ptr *)0x02aa)

unsigned char registrationCaption[16] = DISK_MESSAGE(registrationCaption);
unsigned char getUserError[14] = "\pGetUserInfo";
unsigned char releaseUserError[32] = DISK_MESSAGE(releaseUserError);
unsigned char setupGetError[26] = DISK_MESSAGE(setupGetError);
unsigned char setupReleaseError[30] = DISK_MESSAGE(setupReleaseError);
unsigned char changeKeyError[34] = DISK_MESSAGE(changeKeyError);
unsigned char updateKeyError[32] = DISK_MESSAGE(updateKeyError);

Str255 applicationName;
/* Personalize still sets showOwner as in the older About dialog.
   This version always fills in the four registration fields. */
short showOwner, applicationVolume, applicationFile;
short applicationLocked, diskLocked, demonstration;
/* The color picture, version line and registration fields are shared
   by the splash screen and About box. GetDItem fills these together. */
short aboutKind;
Handle aboutHandle;
Rect aboutBounds;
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
void SetupPicture(DialogPtr dialog);
void SetupInfo(DialogPtr dialog);
void SetAboutRegistration(DialogPtr dialog);
void ShowRegistration(void);
void AddKeyResource(Registration **registration);
void GetUserInfo(Str255 caption, Str255 owner, Str255 organization, Str255 serial);
pascal Boolean FilterAboutDialog(DialogPtr dialog, EventRecord *event, short *item);
pascal Boolean FilterUnlockDialog(DialogPtr dialog, EventRecord *event, short *item);
pascal Boolean FilterNameField(DialogPtr dialog, EventRecord *event, short *item);
void UnlockDialog(void);
void PersonalizeDialog(Str255 serial);
void CancelStartup(void);
Boolean ValidateResponse(const unsigned char *challenge, const unsigned char *entered);
void FormatHex(long value, Str255 text);
static void RegistrationResponse(const unsigned char *challenge, Str255 text);

/* Double-click the picture to switch between credits and system
   information. The registration link shares its click timer. */
void AboutDialog(void)
{
    GrafPtr saved;
    ControlHandle control;
    short item;
    Str255 text;
    DialogPtr dialog;
    long lastClick, now, doubleTime;

    showSystemInfo = 0;
    GetPort(&saved);
    dialog = GetNewDialog(aboutDialog, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        SetupPicture(dialog);
        SetupInfo(dialog);
        SetAboutRegistration(dialog);
        /* Item 11 opens registration for a demonstration copy.
           After a successful change, hide the link and reread the owner. */
        if (!demonstration)
            HideDItem(dialog, 11);
        lastClick = 0;
        doubleTime = DblTime;
        do {
            ModalDialog(FilterAboutDialog, &item);
            GetDItem(dialog, item, &aboutKind, &aboutHandle, &aboutBounds);
            control = (ControlHandle)aboutHandle;
            switch (item) {
            case 1:
                break;
            case 2:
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
            case 11:
                if (lastClick) {
                    now = TickCount();
                    if (lastClick + doubleTime > now) {
                        if (diskLocked || applicationLocked) {
                            GetIndString(text, aboutStrings, 3);
                            ShowWarning(text);
                        } else
                            UnlockDialog();
                        if (!demonstration) {
                            HideDItem(dialog, 11);
                            GetDItem(dialog, 7, &aboutKind, &aboutHandle, &aboutBounds);
                            SetIText(aboutHandle, registrationCaption);
                            SetAboutRegistration(dialog);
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
    Handle control;
    short kind;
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

/* The resource stores each Pascal string in a 32-byte field.
   The decoder works in place, so release the record after copying. */
void GetUserInfo(Str255 caption, Str255 owner, Str255 organization, Str255 serial)
{
    Registration **user;
    short saved, error;

    saved = CurResFile();
    UseResFile(applicationFile);
    user = (Registration **)GetResource('MECC', registrationID);
    if (!user) {
        ReportError(0, getUserError);
        return;
    }
    EncodeAboutString((**user).caption);
    EncodeAboutString((**user).owner);
    EncodeAboutString((**user).organization);
    EncodeAboutString((**user).serial);
    CopyString((**user).caption, caption);
    CopyString((**user).owner, owner);
    CopyString((**user).organization, organization);
    CopyString((**user).serial, serial);
    ReleaseResource((Handle)user);
    error = ResError();
    if (error != 0)
        ReportError(error, releaseUserError);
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

/* Both views draw in item 13 with a local origin and clip. */
void DrawCreditPanel(DialogPtr dialog)
{
    Rect bounds, area;
    short kind;
    Handle handle;
    Str255 text;
    short width;
    RgnHandle saved;

    GetIndString(text, aboutStrings, showSystemInfo + 1);
    GetDItem(dialog, 12, &kind, &handle, &bounds);
    EraseRect(&bounds);
    width = StringWidth(text);
    bounds.right = bounds.left + width + 4;
    SetDItem(dialog, 12, kind, handle, &bounds);
    GetDItem(dialog, 14, &kind, &handle, &bounds);
    PenPat(&qd.gray);
    FrameRect(&bounds);
    PenNormal();
    GetDItem(dialog, 12, &kind, &handle, &bounds);
    SetIText(handle, text);

    saved = NewRgn();
    GetClip(saved);
    GetDItem(dialog, 13, &kind, &handle, &bounds);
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

/* The About box uses the first of the two phone numbers in MECC 0. */
void SetupInfo(DialogPtr dialog)
{
    Str255 text;
    Handle resource;
    short error;

    resource = GetResource('MECC', 0);
    if (!resource)
        ReportError(0, setupGetError);
    else {
        CopyString((unsigned char *)&(*resource)[0], text);
        ReleaseResource(resource);
        error = ResError();
        if (error != 0)
            ReportError(error, setupReleaseError);
        GetDItem(dialog, 6, &aboutKind, &aboutHandle, &aboutBounds);
        SetIText(aboutHandle, text);
    }
}

/* Keep the original dialog picture unless a color replacement
   is available. The new picture uses the same item bounds. */
void SetupPicture(DialogPtr dialog)
{
    PicHandle picture;

    if (colorDisplay) {
        picture = GetPicture(colorPicture);
        if (picture) {
            GetDItem(dialog, 2, &aboutKind, &aboutHandle, &aboutBounds);
            ReleaseResource(aboutHandle);
            SetDItem(dialog, 2, aboutKind, (Handle)picture, &aboutBounds);
        }
    }
}

/* The caption, owner, organization and serial fill items 7 to 10.
   Read them together so all four come from the same resource. */
void SetAboutRegistration(DialogPtr dialog)
{
    Str255 serial, owner, organization, caption;

    GetUserInfo(caption, owner, organization, serial);
    GetDItem(dialog, 7, &aboutKind, &aboutHandle, &aboutBounds);
    SetIText(aboutHandle, caption);
    GetDItem(dialog, 8, &aboutKind, &aboutHandle, &aboutBounds);
    SetIText(aboutHandle, owner);
    GetDItem(dialog, 9, &aboutKind, &aboutHandle, &aboutBounds);
    SetIText(aboutHandle, organization);
    GetDItem(dialog, 10, &aboutKind, &aboutHandle, &aboutBounds);
    SetIText(aboutHandle, serial);
}

/* A mouse click dismisses the startup panel early. Otherwise
   120 ticks give the reader about two seconds. */
void ShowRegistration(void)
{
    DialogPtr dialog;
    EventRecord event;
    GrafPtr saved;
    unsigned long start;

    GetPort(&saved);
    dialog = GetNewDialog(startupDialog, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        SetupPicture(dialog);
        SetupInfo(dialog);
        SetAboutRegistration(dialog);
        DrawDialog(dialog);
        start = TickCount();
        do {
            WaitNextEvent(mDownMask, &event, 0, 0);
        } while (TickCount() < start + startupTicks && event.what != mouseDown);
    }
    SetPort(saved);
    DisposDialog(dialog);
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

/* Version 1.0 indents the machine name and offsets the labels by two
   pixels. Here the name starts on the boundary and labels end six
   pixels to its left. */
enum { machineIndent = 0, labelGap = 6 };

/* Advance one row and align the label to the left of the values. */
void DrawSystemLabel(short x, short *y, short index, short height, short gap)
{
    Str255 text;
    short width;

    GetIndString(text, systemLabels, index);
    *y += height + gap;
    width = StringWidth(text);
    MoveTo(x - (width + machineIndent) - labelGap, *y);
    DrawString(text);
}

/* Unknown machine types and processors get their numeric code. */
void DrawSystemInfo(void)
{
    long largest;
    Str255 text;
    long total;
    FontInfo font;
    short savedFont, savedSize, savedFace;
    short y, index;
    short type, height, gap, x;

    savedFont = qd.thePort->txFont;
    savedSize = qd.thePort->txSize;
    savedFace = qd.thePort->txFace;
    TextFont(3);
    TextSize(9);
    GetFontInfo(&font);
    height = font.ascent + font.descent;
    x = (creditArea.right - creditArea.left) / 2 - 5;
    gap = (creditArea.bottom - creditArea.top - 7 * height) / 7;
    y = -gap;
    index = 1;

    DrawSystemLabel(x, &y, index++, height, gap);
    /* Try the system's machine names before the application's list.
       If neither knows this model, include its numeric machine type. */
    type = systemInfo.machineType;
    GetIndString(text, systemMachineNames, type + 2);
    if (text[0] == 0) {
        GetIndString(text, machineNames, type + 1);
        if (text[0] == 0) {
            type = 0;
            GetIndString(text, machineNames, 1);
        }
    }
    MoveTo(x + machineIndent, y);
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

/* The edition stores the four display strings with the same XOR
   mask. Keep the length byte intact so each remains a Pascal string. */
void DecodeAboutString(Str255 text)
{
    short length;
    short i;

    length = text[0];
    if (length > 0) {
        for (i = 1; i <= length; ++i)
            text[i] ^= 0xeb;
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
    previous = GetResource('MECC', registrationID);
    if (previous) {
        SetResAttrs(previous, ~resProtected & GetResAttrs(previous));
        RmveResource(previous);
        DisposHandle(previous);
        previous = 0;
    }
    DecodeAboutString((**registration).caption);
    DecodeAboutString((**registration).owner);
    DecodeAboutString((**registration).organization);
    DecodeAboutString((**registration).serial);
    AddResource((Handle)registration, 'MECC', registrationID, 0);
    error = ResError();
    if (error != 0)
        ReportError(error, changeKeyError);
    SetResAttrs((Handle)registration, resProtected | GetResAttrs((Handle)registration));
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
    ParamBlockRec volume;
    ParamBlockRec file;
    Str255 volumeName, text;
    OSErr error;

    applicationFile = CurResFile();
    UseResFile(applicationFile);
    CopyString(CurApName, applicationName);
    GetVol(volumeName, &applicationVolume);
    demonstration = 1;
    showOwner = 1;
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

    /* Save the registration data separately from the resource map.
       The first-run dialog can replace the resource on disk. */
    registration = (Registration **)GetResource('MECC', registrationID);
    DetachResource((Handle)registration);
    HLock((Handle)registration);
    if ((**registration).edition == personalizedCopy) {
        if ((**registration).owner[0] == 0) {
            if (!diskLocked && !applicationLocked) {
                PersonalizeDialog((**registration).serial);
                demonstration = 0;
            } else {
                GetIndString(text, aboutStrings, 3);
                ShowWarning(text);
                ExitToShell();
            }
        } else
            demonstration = 0;
    } else if ((**registration).edition == anonymousCopy)
        demonstration = 0;
    else if (!(**registration).edition)
        CancelStartup();
    else
        demonstration = 1;
    if (registration)
        DisposHandle((Handle)registration);
    ShowRegistration();
}

/* Keep the serial number supplied with a new copy. */
void PersonalizeDialog(Str255 serial)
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
    dialog = GetNewDialog(nameDialog, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        SetupInfo(dialog);
        do {
            ModalDialog(FilterNameField, &item);
            GetDItem(dialog, item, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            switch (item) {
            case 1:
                GetDItem(dialog, 10, &kind, &handle, &bounds);
                GetIText(handle, text);
                TrimSpaces(text);
                if (text[0] > 0) {
                    registration = (Registration **)NewHandleClear(sizeof(Registration));
                    CopyString(text, (**registration).owner);
                    CopyString(DISK_MESSAGE(personalizeCaption), (**registration).caption);
                    GetDItem(dialog, 11, &kind, &handle, &bounds);
                    GetIText(handle, text);
                    CopyString(text, (**registration).organization);
                    /* The supplied serial is already encoded. Decode it here
                       because AddKeyResource encodes all four fields together. */
                    EncodeAboutString(serial);
                    CopyString(serial, (**registration).serial);
                    (**registration).edition = personalizedCopy;
                    AddKeyResource(registration);
                } else {
                    GetIndString(text, aboutStrings, 5);
                    ShowWarning(text);
                    SelIText(dialog, 10, 0, 255);
                    item = 0;
                    DrawDialog(dialog);
                }
                break;
            case 7:
                ExitToShell();
                break;
            }
        } while (item != 1);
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
            if (TextFits(c, false, 176, edit)) {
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
    dialog = GetNewDialog(unlockDialog, 0, (WindowPtr)-1);
    if (dialog) {
        SetPort(dialog);
        CenterDialog(dialog);
        ShowWindow(dialog);
        SelectWindow(dialog);
        FormatHex(TickCount() ^ 'ORGN', challenge);
        GetDItem(dialog, 9, &kind, &handle, &bounds);
        SetIText(handle, challenge);
        DrawDialog(dialog);
        do {
            ModalDialog(FilterUnlockDialog, &item);
            GetDItem(dialog, item, &kind, &handle, &bounds);
            control = (ControlHandle)handle;
            switch (item) {
            case 1:
                GetDItem(dialog, 10, &kind, &handle, &bounds);
                GetIText(handle, entered);
                if (ValidateResponse(challenge, entered)) {
                    GetDItem(dialog, 7, &kind, &handle, &bounds);
                    GetIText(handle, text);
                    TrimSpaces(text);
                    if (text[0] > 0) {
                        /* Only the validated response and a nonblank name
                           reach this point. A new record starts with an empty serial. */
                        demonstration = 0;
                        registration = (Registration **)NewHandleClear(sizeof(Registration));
                        CopyString(text, (**registration).owner);
                        CopyString(DISK_MESSAGE(unlockCaption), (**registration).caption);
                        GetDItem(dialog, 8, &kind, &handle, &bounds);
                        GetIText(handle, text);
                        CopyString(text, (**registration).organization);
                        (**registration).edition = personalizedCopy;
                        AddKeyResource(registration);
                    } else {
                        GetIndString(text, aboutStrings, 5);
                        ShowWarning(text);
                        SelIText(dialog, 7, 0, 255);
                        item = 0;
                    }
                } else {
                    GetIndString(text, aboutStrings, 4);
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

/* Return advances to the next field. In the response field,
   uppercase typed letters and allow ten characters after replacement. */
pascal Boolean FilterUnlockDialog(DialogPtr dialog, EventRecord *event, short *item)
{
#pragma unused(item)
    signed char c;
    short length;
    TEHandle edit;

    if (event->what == keyDown || event->what == autoKey) {
        if ((c = charCodeMask & event->message) == returnKey || c == enterKey) {
            event->message = tabKey;
            return false;
        }
    }
    if ((event->what == keyDown || event->what == autoKey)
        && ((DialogPeek)dialog)->editField + 1 == 10) {
        if (c == escapeKey || c == deleteKey) {
            event->message = backspaceKey;
            return false;
        }
        if (c == backspaceKey || c == tabKey || c == leftKey ||
            c == rightKey || c == upKey || c == downKey)
            return false;

        edit = ((DialogPeek)dialog)->textH;
        length = (**edit).teLength - ((**edit).selEnd - (**edit).selStart);
        if (length < 10) {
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

/* Check the Pascal length byte as well as all eight digits. */
Boolean ValidateResponse(const unsigned char *challenge, const unsigned char *entered)
{
    Str255 expected;
    short i;

    if (challenge[0] != 8)
        return false;
    RegistrationResponse(challenge, expected);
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

/* Pair the last digit with the first, then work inward. Combine
   this reordered value with the original eight-digit number. */
static void RegistrationResponse(const unsigned char *challenge, Str255 text)
{
    Str255 reordered;
    unsigned long original, other;
    short position, pair;

    reordered[0] = 8;
    original = ParseHex(challenge);
    for (position = 1, pair = 0; position <= 8; position += 2, ++pair) {
        reordered[position] = challenge[position + (7 - pair * 3L)];
        reordered[position + 1] = challenge[(position + 1L) / 2];
    }
    other = ParseHex(reordered);
    original ^= other;
    FormatHex(original, text);
}
