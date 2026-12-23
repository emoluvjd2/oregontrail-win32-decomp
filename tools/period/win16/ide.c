/* Prepare a Borland C++ 3.1 DOS IDE project from the module list.
 * The IDE keeps the uppercase spelling of each source name in its
 * debugger records. BCC creates an additional lowercase name per file.
 * BC /b compiles and links the entire project without opening the editor.
 *
 * The settings and dependency sections follow the format written by
 * the IDE and PRJCNVT. The IDE supplies defaults for omitted options.
 * Nothing here reads an existing project, object, library or program.
 */
#include <stdio.h>
#include <string.h>

enum ProjectRecord {
    Options = 50, Files = 53, End = 0xffff,
    ProjectInput = 2, EndOfFiles = 0x8000
};

enum CompilerSetting {
    Target = 246, MemoryModel = 252, Processor = 253,
    Alignment = 255, FloatingPoint = 256, DebugInfo = 270,
    Optimize = 273, Prolog = 279, Includes = 302,
    Libraries = 303, Browser = 4020
};

enum CompilerChoice {
    WindowsApp = 0x700, WindowsProlog = 0x100,
    Large = 4, Intel386 = 3, ByteAligned = 0,
    Off = 0, On = 1
};

static FILE *project;

static void word(unsigned n)
{
    putc(n & 255, project);
    putc((n >> 8) & 255, project);
}

static void fixed_text(const char *s, unsigned size)
{
    while (size--) {
        putc(*s, project);
        if (*s) ++s;
    }
}

static void option(unsigned key, unsigned size, unsigned long value)
{
    word(key);
    word(size);
    while (size--) {
        putc((int)(value & 255), project);
        value >>= 8;
    }
}

static void directory(unsigned key, const char *path)
{
    word(key);
    word(128);
    fixed_text(path, 128);
}

/* The length counts only the data following the length field. */
static long begin_section(unsigned tag)
{
    word(tag);
    word(0);
    return ftell(project);
}

static int end_section(long start)
{
    long end = ftell(project);
    if (start < 4 || end < start || end - start > 65535 ||
        fseek(project, start - 2, SEEK_SET))
        return 0;
    word((unsigned)(end - start));
    return !fseek(project, end, SEEK_SET);
}

static int settings(void)
{
    long start = begin_section(Options);
    option(Target, 4, WindowsApp);
    option(Browser, 1, On);
    option(MemoryModel, 1, Large);
    option(Processor, 1, Intel386);
    option(Alignment, 1, ByteAligned);
    option(FloatingPoint, 1, Off);
    option(DebugInfo, 1, On);
    option(Optimize, 1, Off);
    option(Prolog, 4, WindowsProlog);
    /* C: is the build folder mounted in the DOS emulator. */
    directory(Includes, "C:\\BORLANDC\\INCLUDE");
    directory(Libraries, "C:\\");
    option(End, 0, 0);
    return end_section(start);
}

static void dependency(const char *name)
{
    int i;
    word(*name ? ProjectInput : EndOfFiles);
    word(0);                     /* Select translator by extension */
    for (i = 0; i < 6; ++i)
        word(0xffff);            /* Unknown file dates and sizes */
    word(0);
    word(0);
    fixed_text(name, 88);
}

static int modules(FILE *list)
{
    char line[512], name[13];
    long start = begin_section(Files);
    unsigned count = 0;
    while (fgets(line, sizeof(line), list)) {
        char *unit = strtok(line, " \t\r\n");
        if (!unit) continue;
        if (strlen(unit) > 8 || strspn(unit, "ABCDEFGHIJKLMNOPQRSTUVWXYZ") != strlen(unit))
            return 0;
        sprintf(name, "%s.CPP", unit);
        dependency(name);
        ++count;
    }
    if (count != 33 || ferror(list))
        return 0;
    dependency("OREGON.DEF");
    dependency("");
    return end_section(start);
}

int main(int argc, char **argv)
{
    FILE *list;
    int ok;
    if (argc != 2 || !(list = fopen(argv[1], "r")))
        return 1;
    project = fopen("OREGON.PRJ", "wb");
    if (!project)
        return 1;

    /* Project signature and format version used by the DOS 3.1 kit. */
    fputs("Turbo C Project File \032", project);
    word(0x0100);
    word(0x120d);
    word(0x0117);
    word(0x001a);
    word(0x0701);

    ok = settings() && modules(list);
    option(End, 0, 0);
    if (fclose(list) || ferror(project)) ok = 0;
    if (fclose(project) || !ok) {
        fprintf(stderr, "Failed to write OREGON.PRJ\n");
        return 1;
    }
    return 0;
}
