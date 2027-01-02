// Run one of Borland's DOS tools in DOSBox-X instead of the simulated PC.
//
//     dosbox.exe TLINK.EXE @link.rsp
//
// It is used the same way as the simulated PC in native/. Start it in the
// folder that holds the tool. That folder becomes drive C, the tool's messages
// come back on standard output and a failed tool gives exit code 1.
//
// DOSBOX names dosbox-x.exe. DOS_DATE=03/01/1994 sets the date in DOS.
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <io.h>
#include <windows.h>

// A plain 386 with 32 MB, no sound and no network. Nothing but the build
// folder is mounted.
static const char settings[] = "[sdl]\noutput=surface\nfullscreen=false\nshowmenu=false\n"
                               "[dosbox]\nmemsize=32\n"
                               "[cpu]\ncycles=max\n"
                               "[mixer]\nnosound=true\n"
                               "[midi]\nmididevice=none\n"
                               "[sblaster]\nsbtype=none\n"
                               "[dos]\ndos idle api=false\nhard drive data rate limit=0\n"
                               "network redirector=false\nautomountall=false\nstartcmd=false\n"
                               "dos clipboard api=false\ndos clipboard device enable=false\nlfn=false\n"
                               "[ipx]\nipx=false\n"
                               "[ne2000]\nne2000=false\n";

enum { DOS_COMMAND = 126 };

static void fail(const char *message)
{
    fprintf(stderr, "dosbox: %s\n", message);
    exit(1);
}

static void save(const char *name, const char *text)
{
    FILE *file = fopen(name, "wb");
    if (!file || fputs(text, file) < 0 || fclose(file))
        fail("cannot write in the build folder");
}

// Copy a file the tool wrote to standard output. Return its first line.
static void show(const char *name, FILE *output, char *first, size_t size)
{
    char block[4096];
    size_t count;
    FILE *file = fopen(name, "rb");
    if (first)
        *first = 0;
    if (!file)
        return;
    while ((count = fread(block, 1, sizeof block, file)) > 0) {
        if (first && !*first) {
            size_t length = count < size - 1 ? count : size - 1;
            memcpy(first, block, length);
            first[length] = 0;
            first[strcspn(first, "\r\n")] = 0;
        }
        if (output)
            fwrite(block, 1, count, output);
    }
    fclose(file);
}

int main(int count, char **arguments)
{
    static const char *const temporary[] = { "DOSRUN.BAT", "DOSRUN.CNF", "DOSRUN.OUT", "DOSRUN.DAY", "DOSRUN.OK" };
    char command[DOS_COMMAND + 1] = "", script[512], line[1024], day[32];
    const char *emulator = getenv("DOSBOX"), *date = getenv("DOS_DATE");
    SECURITY_ATTRIBUTES inherit = { sizeof inherit, 0, TRUE };
    STARTUPINFOA start = { .cb = sizeof start, .dwFlags = STARTF_USESTDHANDLES };
    PROCESS_INFORMATION process;
    int year, month, date_day;
    if (count < 2) {
        fprintf(stderr, "usage: dosbox tool [argument ...]\n");
        return 2;
    }
    if (!emulator || !*emulator || GetFileAttributesA(emulator) == INVALID_FILE_ATTRIBUTES)
        fail("set DOSBOX to the path of dosbox-x.exe");
    if (date && !*date)
        date = 0;
    if (date && (sscanf(date, "%2d/%2d/%4d", &month, &date_day, &year) != 3 || strlen(date) != 10))
        fail("DOS_DATE must be a date such as 03/01/1994");
    for (int i = 1; i < count; i++) {
        if (strlen(command) + strlen(arguments[i]) + 1 > DOS_COMMAND)
            fail("the command is too long for DOS");
        if (i > 1)
            strcat(command, " ");
        strcat(command, arguments[i]);
    }
    for (size_t i = 0; i < sizeof temporary / sizeof *temporary; i++)
        remove(temporary[i]);

    // The batch file reports the date DOS used and whether the tool succeeded.
    snprintf(script, sizeof script,
        "@echo off\r\nset PATH=C:\\;%%PATH%%\r\nset TEMP=C:\\\r\n%s%s%s"
        "date /t >DOSRUN.DAY\r\n%s >DOSRUN.OUT\r\nif errorlevel 1 goto finish\r\n"
        "echo ok>DOSRUN.OK\r\n:finish\r\nexit\r\n",
        date ? "date " : "", date ? date : "", date ? "\r\n" : "", command);
    save("DOSRUN.BAT", script);
    save("DOSRUN.CNF", settings);

    snprintf(line, sizeof line,
        "\"%s\" -silent -fastlaunch -nomenu -nogui -noautoexec -noconsole -conf DOSRUN.CNF "
        "-c \"mount c .\" -c \"c:\" -c \"config -securemode\" -c \"DOSRUN.BAT\" -c \"exit\"",
        emulator);
    // No window and no sound device are opened.
    SetEnvironmentVariableA("SDL_VIDEODRIVER", "dummy");
    SetEnvironmentVariableA("SDL_AUDIODRIVER", "dummy");
    HANDLE log = CreateFileA("dosbox.log", FILE_APPEND_DATA, FILE_SHARE_READ, &inherit, OPEN_ALWAYS, 0, 0);
    HANDLE nothing = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, 0);
    if (log == INVALID_HANDLE_VALUE || nothing == INVALID_HANDLE_VALUE)
        fail("cannot write dosbox.log");
    start.hStdInput = nothing, start.hStdOutput = log, start.hStdError = log;
    if (!CreateProcessA(0, line, 0, 0, TRUE, 0, 0, 0, &start, &process))
        fail("cannot start DOSBox-X");
    WaitForSingleObject(process.hProcess, INFINITE);
    CloseHandle(process.hProcess), CloseHandle(process.hThread), CloseHandle(log), CloseHandle(nothing);

    _setmode(_fileno(stdout), _O_BINARY);
    show("DOSRUN.OUT", stdout, 0, 0);
    fflush(stdout);
    show("DOSRUN.DAY", 0, day, sizeof day);
    bool worked = GetFileAttributesA("DOSRUN.OK") != INVALID_FILE_ATTRIBUTES;
    for (size_t i = 0; i < sizeof temporary / sizeof *temporary; i++)
        remove(temporary[i]);
    if (!*day)
        fail("DOSBox-X did not run the tool. See dosbox.log");
    // A link date that DOS did not accept would change the linked file.
    if (date && strcmp(day, date))
        fail("DOSBox-X did not use the requested date");
    return worked ? 0 : 1;
}
