/* Borland records input file dates in local DOS time. Restore the dates
 * of the staged project files and the eight matching SDK headers before
 * compiling. The Borland 3.1 distribution and the CD agree on the kit date.
 * Do not change the source tree, installed SDK or any compiler output. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>
#include <time.h>
#include "../input_time.h"

static void fail(const char *path)
{
    fprintf(stderr, "dates: failed to prepare %s\n", path);
    exit(1);
}

static time_t file_time(const char *date)
{
    struct tm local;
    time_t seconds;
    char check[24];
    memset(&local, 0, sizeof(local));
    if (sscanf(date, "%4d-%2d-%2dT%2d:%2d:%2d", &local.tm_year, &local.tm_mon,
               &local.tm_mday, &local.tm_hour, &local.tm_min, &local.tm_sec) != 6)
        fail(date);
    local.tm_year -= 1900;
    local.tm_mon--;
    local.tm_isdst = -1;
    seconds = mktime(&local);
    if (seconds == (time_t)-1 ||
        !strftime(check, sizeof(check), "%Y-%m-%dT%H:%M:%S", &local) ||
        strcmp(check, date))
        fail(date);
    return seconds;
}

/* Only these private copies receive a recovered modification time.
 * Validate the complete list before making the first change. File names
 * passed to Windows come from the lists below, never from the CSV. */
static const char *const project[] = {
    "ABOUT.CPP", "ANIMATE.CPP", "DEATH.CPP", "GB.CPP", "GENDLG.CPP",
    "GRAVES.CPP", "HUNTING.CPP", "INTRO.CPP", "LANDMARK.CPP", "LEGENDS.CPP",
    "LOADSAVE.CPP", "LOG.CPP", "MCIWRAP.CPP", "OREGON.CPP", "OTCTRL.CPP",
    "RAFTING.CPP", "RIVER.CPP", "RIVMODEL.CPP", "RNDEVENT.CPP", "SCORE.CPP",
    "STORE.CPP", "STRTDATE.CPP", "TITLE.CPP", "TRADE.CPP", "TRAVEL.CPP",
    "TRDMODEL.CPP", "TRVBOX.CPP", "TRVDLG.CPP", "USERGAME.CPP", "USERMSG.CPP",
    "WELCOME.CPP", "WHOAMI.CPP", "WILLVALL.CPP",
    "ANIMATE.H", "CONSTANT.H", "CONSTANTS.H", "GRAVES.H", "HUNTING.H",
    "LANDMARK.H", "LEGENDS.H", "LOG.H", "OREGON.H", "OTCTRL.H", "RAFTING.H",
    "RIVER.H", "RIVMODEL.H", "RNDEVENT.H", "SCORE.H", "TITLE.H", "TRAVEL.H",
    "TRVBOX.H", "USERGAME.H", "USERMSG.H", "WELCOME.H"
};

static const char *const kit[] = {
    "commdlg.h", "dos.h", "mmsystem.h", "stdio.h",
    "stdlib.h", "string.h", "time.h", "windows.h"
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

int main(int argc, char **argv)
{
    char line[80], *comma;
    time_t times[COUNT(project)], release;
    FILE *dates;
    size_t i;
    if (argc != 2 || _access("oregon.res", 0) ||
        (_access("compile.bat", 0) && _access("oregon.prj", 0)))
        fail("run dates source-dates.csv in the Win16 EXE build directory");
    dates = fopen(argv[1], "r");
    if (!dates || !fgets(line, sizeof(line), dates) || strcmp(line, "file,modified\n"))
        fail(argv[1]);
    for (i = 0; i < COUNT(project); ++i) {
        if (!fgets(line, sizeof(line), dates) || !(comma = strchr(line, ',')))
            fail(argv[1]);
        *comma++ = 0;
        if (strcmp(line, project[i]))
            fail(argv[1]);
        comma[strcspn(comma, "\n")] = 0;
        times[i] = file_time(comma);
    }
    if (fgetc(dates) != EOF || ferror(dates) || fclose(dates))
        fail(argv[1]);
    release = file_time("1992-06-10T03:10:00");
    for (i = 0; i < COUNT(project); ++i)
        if (!set_input_time(project[i], times[i]))
            fail(project[i]);
    for (i = 0; i < COUNT(kit); ++i) {
        sprintf(line, "borlandc\\include\\%s", kit[i]);
        if (!set_input_time(line, release))
            fail(line);
    }
    return 0;
}
