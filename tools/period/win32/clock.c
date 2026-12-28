/* Run one of VC4's tools with its own clock on current Windows.
 *
 *   clock SECONDS CHILD-SECONDS PROGRAM [ARGUMENTS...]
 *
 * Both times are UTC seconds since 1970. The first is for PROGRAM, the
 * second for any program it starts, as LINK does with the librarian.
 * Use - for the second time if no child is expected. A name after @
 * stands for the time that file was last modified.
 *
 * Windows gives a debugger control of a new process before the program's
 * first instruction. We use that moment to redirect its requests for the
 * date. Only those processes see the supplied time. The computer's clock
 * and the program files on disk stay unchanged. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PROCESSES 16

/* What the date functions copy to their caller. */
typedef struct {
    SYSTEMTIME time;
    FILETIME fileTime;
    TIME_ZONE_INFORMATION utc;
} ClockData;

/* VC4's headers predate this function. */
typedef LPVOID (WINAPI *AllocateIn)(HANDLE, LPVOID, DWORD, DWORD, DWORD);

typedef struct {
    DWORD id;
    HANDLE handle;
    BOOL started;
} Process;

static Process processes[MAX_PROCESSES];
static int processCount;

static void fail(const char *action)
{
    fprintf(stderr, "clock: %s failed with error %lu\n", action, GetLastError());
    exit(2);
}

static unsigned long fileSeconds(const char *name)
{
    WIN32_FIND_DATA file;
    HANDLE search = FindFirstFile(name, &file);
    unsigned __int64 ticks;

    if (search == INVALID_HANDLE_VALUE)
        fail(name);
    FindClose(search);
    ticks = ((unsigned __int64)file.ftLastWriteTime.dwHighDateTime << 32) | file.ftLastWriteTime.dwLowDateTime;
    return (unsigned long)(ticks / 10000000 - 11644473600);
}

static void setClock(ClockData *data, const char *text)
{
    char *end = "";
    unsigned long seconds = *text == '@' ? fileSeconds(text + 1) : strtoul(text, &end, 10);
    unsigned __int64 ticks;

    if ((*text != '@' && (*text < '0' || *text > '9')) || *end || seconds > 0x7fffffff) {
        fprintf(stderr, "clock: invalid time %s\n", text);
        exit(2);
    }
    /* Windows counts tenths of a microsecond from 1601. */
    ticks = ((unsigned __int64)seconds + 11644473600) * 10000000;
    data->fileTime.dwLowDateTime = (DWORD)ticks;
    data->fileTime.dwHighDateTime = (DWORD)(ticks >> 32);
    if (!FileTimeToSystemTime(&data->fileTime, &data->time))
        fail("Converting the time");
}

/* Replace a function that fills in the structure passed by its caller.
 * Older libraries call it through KERNEL32. Those supplied with current
 * Windows, such as CRTDLL, call KERNELBASE directly. */
static void redirect(HANDLE process, const char *name, char *source, int size)
{
    static const char *libraries[] = { "kernel32.dll", "kernelbase.dll" };
    /* push esi / push edi / mov esi, source / mov edi, [esp+12]
     * mov ecx, size / rep movsb / pop edi / pop esi / xor eax, eax / ret 4 */
    BYTE code[] = {
        0x56, 0x57, 0xbe, 0, 0, 0, 0, 0x8b, 0x7c, 0x24, 0x0c,
        0xb9, 0, 0, 0, 0, 0xf3, 0xa4, 0x5f, 0x5e, 0x33, 0xc0, 0xc2, 4, 0
    };
    BYTE jump[5] = { 0xe9 };
    char *copy = source + size;
    DWORD written;
    int i;

    *(char **)(code + 3) = source;
    *(int *)(code + 12) = size;
    if (!WriteProcessMemory(process, copy, code, sizeof code, &written))
        fail(name);
    for (i = 0; i < 2; i++) {
        /* System libraries have the same address in every 32-bit process. */
        char *function = (char *)GetProcAddress(GetModuleHandle(libraries[i]), name);

        if (!function)
            fail(name);
        *(int *)(jump + 1) = copy - (function + sizeof jump);
        if (!WriteProcessMemory(process, function, jump, sizeof jump, &written) ||
            !FlushInstructionCache(process, function, sizeof jump))
            fail(name);
    }
}

static void installClock(HANDLE process, ClockData *data)
{
    /* Leave room for a copying routine after each structure. */
    enum { SLOT = 256 };
    AllocateIn allocate = (AllocateIn)GetProcAddress(GetModuleHandle("kernel32.dll"), "VirtualAllocEx");
    char *memory;
    DWORD written;

    if (!allocate)
        fail("Finding VirtualAllocEx");
    memory = (char *)allocate(process, NULL, 4 * SLOT, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!memory ||
        !WriteProcessMemory(process, memory, &data->time, sizeof data->time, &written) ||
        !WriteProcessMemory(process, memory + SLOT, &data->time, sizeof data->time, &written) ||
        !WriteProcessMemory(process, memory + 2 * SLOT, &data->fileTime, sizeof data->fileTime, &written) ||
        !WriteProcessMemory(process, memory + 3 * SLOT, &data->utc, sizeof data->utc, &written))
        fail("Storing the time");
    redirect(process, "GetSystemTime", memory, sizeof data->time);
    redirect(process, "GetLocalTime", memory + SLOT, sizeof data->time);
    redirect(process, "GetSystemTimeAsFileTime", memory + 2 * SLOT, sizeof data->fileTime);
    redirect(process, "GetTimeZoneInformation", memory + 3 * SLOT, sizeof data->utc);
}

static Process *findProcess(DWORD id)
{
    int i;

    for (i = 0; i < processCount; i++)
        if (processes[i].id == id)
            return &processes[i];
    fprintf(stderr, "clock: unknown process %lu\n", id);
    exit(2);
    return NULL;
}

/* Skip our own name and the two times, keeping the quotes in the rest. */
static char *programCommand(void)
{
    char *p = GetCommandLine();
    int i;

    for (i = 0; i < 3; i++) {
        BOOL quoted = FALSE;
        for (; *p && (quoted || (*p != ' ' && *p != '\t')); p++)
            if (*p == '"')
                quoted = !quoted;
        while (*p == ' ' || *p == '\t')
            p++;
    }
    return p;
}

int main(int argc, char **argv)
{
    static ClockData primary, child;
    STARTUPINFO startup;
    PROCESS_INFORMATION info;
    DEBUG_EVENT event;
    BOOL hasChild;
    DWORD result = 2;

    if (argc < 4) {
        fprintf(stderr, "Usage: clock SECONDS CHILD-SECONDS PROGRAM [ARGUMENTS...]\n");
        return 2;
    }
    setClock(&primary, argv[1]);
    hasChild = strcmp(argv[2], "-") != 0;
    if (hasChild)
        setClock(&child, argv[2]);

    SetEnvironmentVariable("TZ", "UTC0");
    memset(&startup, 0, sizeof startup);
    startup.cb = sizeof startup;
    if (!CreateProcess(NULL, programCommand(), NULL, NULL, TRUE, DEBUG_PROCESS, NULL, NULL, &startup, &info))
        fail("Starting the program");

    for (;;) {
        DWORD reply = DBG_CONTINUE;
        Process *process;

        if (!WaitForDebugEvent(&event, INFINITE))
            fail("Waiting for the program");
        switch (event.dwDebugEventCode) {
        case CREATE_PROCESS_DEBUG_EVENT:
            if (processCount == MAX_PROCESSES || (processCount && !hasChild)) {
                fprintf(stderr, "clock: the program started an unexpected process\n");
                return 2;
            }
            processes[processCount].id = event.dwProcessId;
            processes[processCount].handle = event.u.CreateProcessInfo.hProcess;
            processCount++;
            if (event.u.CreateProcessInfo.hFile)
                CloseHandle(event.u.CreateProcessInfo.hFile);
            break;
        case LOAD_DLL_DEBUG_EVENT:
            if (event.u.LoadDll.hFile)
                CloseHandle(event.u.LoadDll.hFile);
            break;
        case EXCEPTION_DEBUG_EVENT:
            /* The first breakpoint means that the libraries are in memory. */
            process = findProcess(event.dwProcessId);
            if (!process->started &&
                event.u.Exception.ExceptionRecord.ExceptionCode == EXCEPTION_BREAKPOINT) {
                process->started = TRUE;
                installClock(process->handle, process == processes ? &primary : &child);
            } else {
                reply = DBG_EXCEPTION_NOT_HANDLED;
            }
            break;
        case EXIT_PROCESS_DEBUG_EVENT:
            process = findProcess(event.dwProcessId);
            if (process == processes) {
                result = event.u.ExitProcess.dwExitCode;
                if (!process->started) {
                    fprintf(stderr, "clock: the program ended before its clock was set\n");
                    result = 2;
                }
                ContinueDebugEvent(event.dwProcessId, event.dwThreadId, reply);
                return (int)result;
            }
            break;
        }
        if (!ContinueDebugEvent(event.dwProcessId, event.dwThreadId, reply))
            fail("Continuing the program");
    }
}
