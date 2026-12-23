/* Record the modification time of a private input in UTC seconds.
 * VC4's _utime can apply today's daylight saving rules to a date from
 * another season. Use the absolute time for both DOS and PE inputs. */
#ifndef OT_INPUT_TIME_H
#define OT_INPUT_TIME_H

#include <windows.h>

static int set_input_time(const char *path, DWORD seconds)
{
    SYSTEMTIME epoch;
    FILETIME modified;
    ULARGE_INTEGER ticks;
    BY_HANDLE_FILE_INFORMATION info;
    HANDLE file;
    int ok;

    ZeroMemory(&epoch, sizeof(epoch));
    epoch.wYear = 1970;
    epoch.wMonth = epoch.wDay = 1;
    if (!SystemTimeToFileTime(&epoch, &modified))
        return 0;
    ticks.LowPart = modified.dwLowDateTime;
    ticks.HighPart = modified.dwHighDateTime;
    ticks.QuadPart += (unsigned __int64)seconds * 10000000;
    modified.dwLowDateTime = ticks.LowPart;
    modified.dwHighDateTime = ticks.HighPart;

    /* Leave any file shared through a hard link alone. */
    file = CreateFile(path, FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES,
                      0, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return 0;
    ok = GetFileInformationByHandle(file, &info) &&
         info.nNumberOfLinks == 1 &&
         SetFileTime(file, NULL, NULL, &modified);
    return CloseHandle(file) && ok;
}

#endif
