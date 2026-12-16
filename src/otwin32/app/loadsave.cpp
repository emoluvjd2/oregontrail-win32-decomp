// LOADSAVE.CPP
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "main.h"
#include "loadsave.h"
#include "../trail/trail_journal_state.h"
#include "../trail/landmark.h"
#include "../trail/usergame.h"

static char currentgamename[MAX_PATH] = "";

// LOADSAVE.CPP, lines 50-127.
// A .gam file starts with the game record followed by up to 32,000 bytes
// of journal text. Remember the directory only after GameOK accepts it.
int LoadGame(HWND hwnd)
{
    char szFileTitle[MAX_PATH];
    char szDirName[MAX_PATH];
    char szFile[MAX_PATH];
    char szFilter[27] = OT_TEXT_SAVE_FILTER;
    OPENFILENAMEA ofn;
    DWORD bytesread;
    HANDLE hf;
    void* logtext;
    int retval;

    retval = 0;
    memset(&ofn, 0, sizeof(ofn));

    // Start in the directory of the last game. The file dialog should
    // leave the application's working directory alone.
    GetPrivateProfileStringA(
        "Game Configuration",
        "Game Dir",
        "",
        szDirName,
        256,
        Main::iniFileName);

    szFile[0] = 0;
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFileTitle = szFileTitle;
    ofn.nMaxFileTitle = MAX_PATH;
    ofn.lpstrInitialDir = szDirName;
    ofn.lpstrDefExt = "GAM";
    ofn.lpstrTitle = OT_TEXT_LOAD_TITLE;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;

    if (GetOpenFileNameA(&ofn)) {
        hf = CreateFileA(
            ofn.lpstrFile,
            GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_READONLY, 0);
        LPCSTR openError = OT_TEXT_UNREADABLE_SAVE;
        if (hf != INVALID_HANDLE_VALUE) {
            // Start with a fresh game, then read the saved record directly
            // over it. Its size determines where the journal begins.
            CUserGame::usergame->NewGame();

            if (ReadFile(hf, CUserGame::usergame, sizeof(*CUserGame::usergame), &bytesread, 0) == 0) {
                return 0;
            }

            // The rest of the file is journal text. The loader treats the last
            // byte it reads as the terminator, even at the 32000-byte limit.
            logtext = GlobalLock(LogClass::hLogEntries);
            ReadFile(hf, logtext, 32000, &bytesread, 0);
            CloseHandle(hf);

            if (bytesread != 0) {
                --bytesread;
                static_cast<char*>(logtext)[bytesread] = 0;
            }
            GlobalUnlock(LogClass::hLogEntries);

            // Rebuild the landmark data from the saved route before GameOK
            // checks the record. A rejected file leaves a new game in memory.
            CLandmark::landmark->InitData(
                CUserGame::usergame->GetNextLandmark());

            retval = 1;
            if (CUserGame::usergame->GameOK() == 0) {
                MessageBoxA(
                    0,
                    OT_TEXT_INVALID_SAVE,
                    "The Oregon Trail",
                    0);
                delete CUserGame::usergame;
                CUserGame::usergame = new CUserGame;
                return 0;
            } else {
                strncpy(
                    currentgamename,
                    ofn.lpstrFileTitle,
                    MAX_PATH);
                // nFileOffset points to the file name. Cut off the preceding
                // separator to remember only the directory for the next load.
                szFile[ofn.nFileOffset - 1] = 0;
                if (strcmp(szFile, szDirName) != 0) {
                    WritePrivateProfileStringA(
                        "Game Configuration",
                        "Game Dir",
                        szFile,
                        Main::iniFileName);
                }
            }
        } else {
            MessageBoxA(
                0,
                openError,
                "The Oregon Trail",
                0);
            return 0;
        }
    }
    return retval;
}

// LOADSAVE.CPP, lines 130-150. The saved journal includes its terminator
// when held in global memory.
unsigned int GetLogSize()
{
    unsigned int textlen = 0;

    if (LogClass::hLogBuf != 0) {
        textlen = GetWindowTextLengthA(LogClass::hLogWnd);
    } else if (LogClass::hLogEntries != 0) {
        const char* logEntries = static_cast<const char*>(GlobalLock(LogClass::hLogEntries));
        textlen = strlen(logEntries) + 1;
        GlobalUnlock(LogClass::hLogEntries);
    }

    return textlen;
}

// LOADSAVE.CPP, lines 154-172. Win95 uses GetDiskFreeSpace.
int checkdiskspace(char drive, long need)
{
    DWORD totalClusters;
    DWORD sectorsPerCluster;
    DWORD bytesPerSector;
    DWORD freeClusters;
    char root[4];

    root[0] = drive;
    root[1] = ':';
    root[2] = '\\';
    root[3] = '\0';

    if (!GetDiskFreeSpaceA(
            root,
            &sectorsPerCluster,
            &bytesPerSector,
            &freeClusters,
            &totalClusters)) {
        printf(OT_TEXT_SPACE_ERROR);
        exit(1);
    }

    if (static_cast<long>(freeClusters * bytesPerSector *
         sectorsPerCluster) < need) {
        MessageBeep(MB_ICONEXCLAMATION);
        MessageBoxA(
            0,
            OT_TEXT_DISK_FULL,
            "Disk Full",
            MB_ICONEXCLAMATION);
        return 0;
    }

    return 1;
}

// LOADSAVE.CPP, lines 186-275.
int SaveGame(HWND hwnd)
{
    char szFileTitle[MAX_PATH];
    char szDirName[MAX_PATH];
    char szFile[MAX_PATH];
    char szFilter[27] = OT_TEXT_SAVE_FILTER;
    OPENFILENAMEA ofn;
    DWORD bytesWritten;
    int retval;

    retval = 0;
    memset(&ofn, 0, sizeof(ofn));

    GetPrivateProfileStringA(
        "Game Configuration",
        "Game Dir",
        "",
        szDirName,
        256,
        Main::iniFileName);

    szFile[0] = 0;
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFileTitle = szFileTitle;
    ofn.nMaxFileTitle = MAX_PATH;
    ofn.lpstrInitialDir = szDirName;
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrDefExt = "GAM";
    ofn.lpstrTitle = OT_TEXT_SAVE_TITLE;
    strcpy(szFile, currentgamename);
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR |
        OFN_HIDEREADONLY | OFN_NOREADONLYRETURN;

    if (GetSaveFileNameA(&ofn) != 0) {
        HANDLE hf;
        DWORD textlen;
        char* logtext;
        void* logEntries;

        strcpy(currentgamename, ofn.lpstrFileTitle);
        textlen = GetLogSize();
        if (!checkdiskspace(*ofn.lpstrFile, textlen + sizeof(*CUserGame::usergame))) {
            return 0;
        }

        // Win16 retains the extension pointer even when no suffix was supplied.
        char* ext;
        if (ofn.nFileExtension == 0) {
            ext = ofn.lpstrFile + strlen(ofn.lpstrFile);
            lstrcatA(ofn.lpstrFile, ".");
            lstrcatA(ofn.lpstrFile, ofn.lpstrDefExt);
        } else {
            ext = ofn.lpstrFile + ofn.nFileExtension;
        }

        hf = CreateFileA(
            ofn.lpstrFile,
            GENERIC_WRITE,
            0,
            0,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            0);

        if (hf != INVALID_HANDLE_VALUE) {
            WriteFile(hf, CUserGame::usergame, sizeof(*CUserGame::usergame), &bytesWritten, 0);

            if (LogClass::hLogBuf != 0) {
                logtext = new char[textlen + 1];
                GetWindowTextA(LogClass::hLogWnd, logtext, textlen);
                WriteFile(hf, logtext, textlen, &bytesWritten, 0);
                delete[] logtext;
            } else if (LogClass::hLogEntries != 0) {
                logEntries = GlobalLock(LogClass::hLogEntries);
                WriteFile(hf, logEntries, textlen, &bytesWritten, 0);
                GlobalUnlock(LogClass::hLogEntries);
            }

            CloseHandle(hf);
            retval = 1;
        }

        szFile[ofn.nFileOffset - 1] = 0;
        if (strcmp(szFile, szDirName) != 0) {
            WritePrivateProfileStringA(
                "Game Configuration",
                "Game Dir",
                szFile,
                Main::iniFileName);
        }
    }

    return retval;
}

// LOADSAVE.CPP, lines 291-371.
int ExportLog(HWND hwnd)
{
    char szFileTitle[256];
    char szDirName[256];
    char szFile[256];
    char szFilter[26] = OT_TEXT_TEXT_FILTER;
    OPENFILENAMEA ofn;
    DWORD bytesWritten;
    int retval;
    HANDLE hf;
    DWORD textlen;
    char* logtext;
    void* logEntries;

    retval = 0;
    memset(&ofn, 0, sizeof(ofn));

    GetPrivateProfileStringA(
        "Game Configuration",
        "Game Dir",
        "",
        szDirName,
        256,
        Main::iniFileName);

    szFile[0] = 0;
    ofn.hwndOwner = hwnd;
    ofn.lpstrFilter = szFilter;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = 256;
    ofn.lpstrFileTitle = szFileTitle;
    ofn.nMaxFileTitle = 256;
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrInitialDir = szDirName;
    ofn.lpstrDefExt = "TXT";
    ofn.lpstrTitle = OT_TEXT_EXPORT_TITLE;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR |
        OFN_HIDEREADONLY | OFN_NOREADONLYRETURN;

    if (GetSaveFileNameA(&ofn) != 0) {
        textlen = GetLogSize();
        if (!checkdiskspace(*ofn.lpstrFile, textlen)) {
            return 0;
        }

        // Win16 retains the extension pointer even when no suffix was supplied.
        char* ext;
        if (ofn.nFileExtension == 0) {
            ext = ofn.lpstrFile + strlen(ofn.lpstrFile);
            lstrcatA(ofn.lpstrFile, ".");
            lstrcatA(ofn.lpstrFile, ofn.lpstrDefExt);
        } else {
            ext = ofn.lpstrFile + ofn.nFileExtension;
        }

        hf = CreateFileA(
            ofn.lpstrFile,
            GENERIC_WRITE,
            0,
            0,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            0);

        if (hf != INVALID_HANDLE_VALUE) {
            if (LogClass::hLogBuf != 0) {
                logtext = new char[textlen + 1];
                GetWindowTextA(LogClass::hLogWnd, logtext, textlen);
                WriteFile(hf, logtext, textlen, &bytesWritten, 0);
                delete[] logtext;
            } else if (LogClass::hLogEntries != 0) {
                logEntries = GlobalLock(LogClass::hLogEntries);
                WriteFile(hf, logEntries, textlen, &bytesWritten, 0);
                GlobalUnlock(LogClass::hLogEntries);
            }

            CloseHandle(hf);
            retval = 1;
        }
    }

    return retval;
}
