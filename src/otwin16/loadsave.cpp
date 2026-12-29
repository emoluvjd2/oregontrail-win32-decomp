// Read and write the game record followed by the journal.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include "constant.h"


#include "usergame.h"
#include "usermsg.h"
#include "landmark.h"

#include "rndevent.h"
#include "rivmodel.h"
#include "graves.h"
#include "oregon.h"
#include "animate.h"
#include "otctrl.h"
#include "trvbox.h"
#include "log.h"
#include "river.h"
#include "travel.h"
// LOADSAVE.CPP. The Win16 save file holds a packed game followed by journal text.

// The global journal holds the text when the travel window is closed.


#include <commdlg.h>
#include <dos.h>

// The initial title is empty. The CD fills the rest of the field with spaces.
static char currentgamename[60] = "\0                                                          ";

// In a .GAM file the journal follows the game without a length field.
//
//     Offset   Size                Contents
//          0   341 bytes           Packed CUserGame
//        341   To end of file      Journal text, if present
//
// LoadGame reads up to the capacity of the global journal and uses
// the number of bytes read to terminate the string. SaveGame includes
// the terminating zero when it writes the journal.
//
// The File menu allocates the global journal before calling LoadGame.
// On success it opens the travel window, which takes over the text.
// On cancellation or failure the menu frees that allocation.
//
// The original loader restores the next landmark before GameOK
// checks the company, product name and format version.
int LoadGame(HWND hwnd)
{
    OPENFILENAME ofn;
    OFSTRUCT ofs;
    char szDirName[256];
    char szFile[256], szFileTitle[256];
    UINT bytesread;
    char szFilter[] = OT_TEXT_SAVE_FILTER;
    HFILE hf;

    char *logtext;
    int retval = 0;

    // ofn describes the common dialog. When the player selects
    // a file, OpenFile fills ofs with the file details.
    memset(&ofn, 0, sizeof(ofn));

    // Start in the last directory used for a game.
    GetPrivateProfileString("Game Configuration", "Game Dir", "", szDirName, sizeof(szDirName), Main::iniFileName);
    szFile[0] = 0;

    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFileTitle = szFileTitle;
    ofn.nMaxFileTitle = sizeof(szFileTitle);
    ofn.lpstrInitialDir = szDirName;
    ofn.lpstrDefExt = "GAM";
    ofn.lpstrTitle = OT_TEXT_LOAD_TITLE;

    // Leave the working directory alone when the dialog closes.
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;

    if (GetOpenFileName(&ofn)) {
        // NewGame clears the previous journey before the read. The
        // original returns immediately on HFILE_ERROR, leaving the
        // file open. A short read still proceeds to the journal.
        hf = OpenFile(ofn.lpstrFile, &ofs, OF_READ);
        if (hf != HFILE_ERROR) {
            usergame->NewGame();
            bytesread = _lread(hf, usergame, sizeof(CUserGame));
            if (bytesread == (UINT)HFILE_ERROR)
                return 0;

            logtext = GlobalLock(hLogEntries);
            bytesread = _lread(hf, logtext, LogClass::logCapacity);
            _lclose(hf);
            if (bytesread != (UINT)HFILE_ERROR)
                logtext[bytesread] = 0;

            GlobalUnlock(hLogEntries);
            landmark->InitData(usergame->GetNextLandmark());
            retval = 1;
        } else {
            MessageBox(0, OT_TEXT_UNREADABLE_SAVE, "The Oregon Trail", MB_OK);
            return 0;
        }

        // GameOK accepts earlier versions with matching names.
        if (!usergame->GameOK()) {
            MessageBox(0, OT_TEXT_INVALID_SAVE, "The Oregon Trail", MB_OK);

            // Discard the invalid record and restore the default identifiers.
            delete usergame;
            usergame = new CUserGame;
            return 0;
        }

        // Keep the title, then trim the file name from the full path.
        strncpy(currentgamename, ofn.lpstrFileTitle, sizeof(currentgamename));
        szFile[ofn.nFileOffset - 1] = 0;
        if (strcmp(szFile, szDirName))
            WritePrivateProfileString("Game Configuration", "Game Dir", szFile, Main::iniFileName);
    }
    return retval;
}

// Return the number of journal bytes to save, including the terminator.
unsigned int GetLogSize()
{
    char near *logtext;
    int textlen = 0;
    char *logEntries;

    if (hLogBuf) {
        logtext = (char near *)LocalLock(hLogBuf);
        textlen = GetWindowTextLength(hLogWnd);
        logtext[textlen++] = 0;
        LocalUnlock(hLogBuf);
    } else {
        // The global copy already includes a terminating zero.
        if (hLogEntries) {
            logEntries = GlobalLock(hLogEntries);
            textlen = strlen(logEntries) + 1;
            GlobalUnlock(hLogEntries);
        }
    }
    return textlen;
}

// DOS numbers drives from 1 for A. Convert free clusters to
// bytes before comparing with the requested file size.
int checkdiskspace(unsigned int drive, long need)
{
    diskfree_t free;
    long avail;

    if (_dos_getdiskfree(drive, &free)) {
        printf(OT_TEXT_DOS_SPACE_ERROR);
        exit(1);
    }
    avail = (long)free.avail_clusters *
            free.bytes_per_sector *
            free.sectors_per_cluster;
    if (avail < need) {
        MessageBeep(MB_ICONEXCLAMATION);
        MessageBox(0, OT_TEXT_DISK_FULL, "Disk Full", MB_ICONEXCLAMATION);
        return 0;
    }
    return 1;
}

// Save the current journey and its journal in one file.
//
// While the travel window is open, the journal edit control owns
// the latest text. Its local handle is valid only while the control
// exists. Otherwise the global allocation holds the last copy.
//
// GetLogSize selects the same buffer as the write below. The disk
// space check includes both the game record and that buffer.
//
// The File menu clears newGameData on success. The CD reports success
// if the file opened, even when a subsequent write failed.

int SaveGame(HWND hwnd)
{
    OPENFILENAME ofn;
    OFSTRUCT ofs;
    char szDirName[256];
    char szFile[256], szFileTitle[256];

    char szFilter[] = OT_TEXT_SAVE_FILTER;
    HFILE hf;
    char *ext;  // Set but never read on the CD. Those lines are a best guess.
    char near *logtext;
    int retval = 0;
    int textlen = 0;
    int drivenum;

    // The dialog returns two forms of the chosen path.
    // szFile includes the directory. szFileTitle holds the file
    // name alone, which becomes the default for the next save.
    memset(&ofn, 0, sizeof(ofn));

    // Load and Save share the same initial directory.
    GetPrivateProfileString("Game Configuration", "Game Dir", "", szDirName, sizeof(szDirName), Main::iniFileName);

    szFile[0] = 0;

    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = szFile;

    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFileTitle = szFileTitle;

    ofn.nMaxFileTitle = sizeof(szFileTitle);
    ofn.lpstrInitialDir = szDirName;
    ofn.lpstrDefExt = "GAM";
    ofn.lpstrTitle = OT_TEXT_SAVE_TITLE;

    // Suggest the name of the last game loaded or saved.
    strcpy(szFile, currentgamename);
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_NOREADONLYRETURN;

    // The suggested name changes even if the write fails later.
    if (GetSaveFileName(&ofn)) {
        strcpy(currentgamename, ofn.lpstrFileTitle);

        drivenum = ofn.lpstrFile[0] - 'A' + 1;

        // Only a game file needs room for the packed record.
        textlen = GetLogSize();
        if (!checkdiskspace(drivenum, textlen + sizeof(CUserGame)))
            return 0;

        // Supply the default extension when the dialog returned none.
        if (!ofn.nFileExtension) {
            ext = ofn.lpstrFile + strlen(ofn.lpstrFile);
            lstrcat(ofn.lpstrFile, ".");
            lstrcat(ofn.lpstrFile, ofn.lpstrDefExt);
        }
        else {
            ext = ofn.lpstrFile + ofn.nFileExtension;
        }

        // The journal follows immediately after the packed record.
        hf = OpenFile(ofn.lpstrFile, &ofs, OF_CREATE | OF_WRITE);
        if (hf != HFILE_ERROR) {
            _lwrite(hf, usergame, sizeof(CUserGame));
            if (hLogBuf) {
                logtext = (char near *)LocalLock(hLogBuf);
                _lwrite(hf, logtext, textlen);
                LocalUnlock(hLogBuf);
            } else {
                // Without a live edit control, use the saved text.
                if (hLogEntries) {
                    char *logEntries = GlobalLock(hLogEntries);
                    _lwrite(hf, logEntries, textlen);
                    GlobalUnlock(hLogEntries);
                }
            }
            _lclose(hf);
            retval = 1;
        }
        szFile[ofn.nFileOffset - 1] = 0;
        if (strcmp(szFile, szDirName))
            WritePrivateProfileString("Game Configuration", "Game Dir", szFile, Main::iniFileName);
    }

    return retval;

}

// Export just the journal as a text file.
//
// The dialog starts in the game directory. The selected text file
// leaves both the game directory setting and currentgamename alone.
//
// GetLogSize counts one byte for the terminating zero. ExportLog uses
// that count for the space check, then measures the text again once
// it has opened the file. The two sources differ by one byte here.
//
//     Source                    Bytes exported
//     Live edit control         Text and terminating zero
//     Saved global buffer       Text only
//
// The File menu uses the return value to clear newLogData.
int ExportLog(HWND hwnd)
{
    OPENFILENAME ofn;
    OFSTRUCT ofs;
    char szDirName[256];
    char szFile[256], szFileTitle[256];

    char szFilter[] = OT_TEXT_TEXT_FILTER;
    HFILE hf;
    char *ext;  // Set but never read on the CD. Those lines are a best guess.
    char near *logtext;
    int retval = 0;
    int textlen = 0;
    int drivenum;

    // Clear the optional fields before setting the file name,
    // title, filter and overwrite options for this export.
    memset(&ofn, 0, sizeof(ofn));

    // Reuse the game directory without proposing a game file name.
    GetPrivateProfileString("Game Configuration", "Game Dir", "", szDirName, sizeof(szDirName), Main::iniFileName);
    szFile[0] = 0;

    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = szFile;

    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFileTitle = szFileTitle;

    ofn.nMaxFileTitle = sizeof(szFileTitle);
    ofn.lpstrInitialDir = szDirName;
    ofn.lpstrDefExt = "TXT";
    ofn.lpstrTitle = OT_TEXT_EXPORT_TITLE;

    // Ask before replacing an existing file.
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_HIDEREADONLY | OFN_NOREADONLYRETURN;

    // Take the drive letter from the full path chosen in the dialog.
    if (GetSaveFileName(&ofn)) {
        drivenum = ofn.lpstrFile[0] - 'A' + 1;

        // Check space for the journal alone.
        textlen = GetLogSize();
        if (!checkdiskspace(drivenum, textlen))
            return 0;

        // Use TXT when the player omitted the extension.
        if (!ofn.nFileExtension) {
            ext = ofn.lpstrFile + strlen(ofn.lpstrFile);
            lstrcat(ofn.lpstrFile, ".");
            lstrcat(ofn.lpstrFile, ofn.lpstrDefExt);
        }
        else {
            ext = ofn.lpstrFile + ofn.nFileExtension;
        }

        // Write the current edits in preference to the saved copy.
        hf = OpenFile(ofn.lpstrFile, &ofs, OF_CREATE | OF_WRITE);
        if (hf != HFILE_ERROR) {
            if (hLogBuf) {
                logtext = (char near *)LocalLock(hLogBuf);
                _lwrite(hf, logtext, strlen(logtext) + 1);
                LocalUnlock(hLogBuf);
            } else {
                // This path excludes the terminating zero.
                if (hLogEntries) {
                    char *logEntries = GlobalLock(hLogEntries);
                    _lwrite(hf, logEntries, strlen(logEntries));
                    GlobalUnlock(hLogEntries);
                }
            }
            _lclose(hf);
            retval = 1;
        }
    }

    return retval;

}
