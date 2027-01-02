/* Prepare private text, scores, map, cursor data and the DOS link date.
   Keep the extractor and the original outside the game compilation. */
#include <stdio.h>
#include <string.h>

struct Edition {
    char *name;
    long size;
    unsigned long crc;
    long memory, pace, rations, party, recovery, topics, product;
    long death;
    long startup, archive, splash, ranks;
    long legends, scores, landmarks;
    long diskErrors, arrival, status, route;
    long store, grass, warnings, crossing, trade;
    long score, incidents, riverTitle, raft, travel, sight;
};

static struct Edition editions[] = {
    {   "dos30", 273648L, 0xafa516edUL, 0x1cc14L, 0x1d8f7L, 0x1e8b0L, 0x1ebeeL, 0x1f1f0L, 0x1f796L, 0x1ff0fL, 0x1f3e8L, 0x1c8c2L, 0x1ca47L,       0L, 0x1cbb3L, 0x1cf2aL, 0x1cea2L,
     0x1f26bL, 0x1c836L, 0x1c816L, 0x1ecaeL, 0x1fb58L, 0x1eedaL, 0x1effdL, 0x1deaaL, 0x1e3f2L, 0x1e985L, 0x1f523L, 0x1d986L, 0x1f44fL, 0x1d135L, 0x1d440L, 0x1ccaeL },
    {  "dos301", 278480L, 0xa8610592UL, 0x1da98L, 0x1e77dL, 0x1f736L, 0x1fa74L, 0x20076L, 0x2061cL, 0x20db3L, 0x2026eL, 0x1d6f6L, 0x1d892L, 0x1d9a8L, 0x1da37L, 0x1ddafL, 0x1dd26L,
     0x200f1L, 0x1d66aL, 0x1d64bL, 0x1fb34L, 0x209deL, 0x1fd60L, 0x1fe83L, 0x1ed30L, 0x1f278L, 0x1f80bL, 0x203a9L, 0x1e80cL, 0x202d5L, 0x1dfbbL, 0x1e2c6L, 0x1db32L },
    { "dosdemo", 256224L, 0xd73f5502UL, 0x1d162L, 0x1dc51L, 0x1ec0aL, 0x1ef48L, 0x1f54aL, 0x1f876L, 0x1ff15L,       0L, 0x1cdb6L, 0x1cf50L, 0x1d072L, 0x1d101L, 0x1d46bL, 0x1d3f0L,
     0x1f5c5L, 0x1cd2aL,       0L, 0x1f008L, 0x1fc38L, 0x1f234L, 0x1f357L, 0x1e204L, 0x1e74cL, 0x1ecdfL,       0L, 0x1dce0L, 0x1f701L,       0L, 0x1d792L, 0x1d1fcL }
};

struct Message {
    char *name;
    int length;
};

static struct Message memory[] = {
    {  "OUT_OF_MEMORY", 56 },
    { "REMOVE_DRIVERS", 55 },
    {        "RESTART", 39 }
};

static struct Message startup[] = {
    {  "MEMORY_NEEDED", 49 },
    {  "MEMORY_AMOUNT", 48 },
    {    "MEMORY_FREE", 48 },
    { "MEMORY_DRIVERS", 29 },
    {  "DISPLAY_ERROR", 52 },
    { "DISPLAY_NEEDED", 47 },
    {   "MOUSE_NEEDED", 43 }
};

static struct Message diskErrors[] = {
    {     "WRITE_ERROR", 28 },
    { "WRITE_PROTECTED", 22 },
    { "DRIVE_NOT_READY", 22 },
    {   "DISK_CRITICAL", 19 },
    {   "NOT_COMPLETED", 21 },
    {       "PRESS_KEY", 14 }
};

static struct Message score[] = {
    {       "SCORE_TITLE", 11 },
    {     "SCORE_ARRIVED", 15 },
    {      "SCORE_POINTS", 45 },
    {      "SCORE_PEOPLE",  8 },
    {      "SCORE_PERSON",  8 },
    {    "SCORE_ARRIVING", 12 },
    {        "SCORE_GOOD",  5 },
    {        "SCORE_FAIR",  5 },
    {        "SCORE_POOR",  5 },
    {   "SCORE_VERY_POOR", 10 },
    {      "SCORE_HEALTH",  9 },
    {      "SCORE_EQUALS",  2 },
    {       "SCORE_WAGON", 14 },
    { "SCORE_WAGON_VALUE",  2 },
    {        "SCORE_OXEN", 11 },
    {       "SCORE_PARTS", 24 },
    {     "SCORE_CLOTHES", 23 },
    {     "SCORE_BULLETS", 15 },
    {        "SCORE_FOOD", 22 },
    {       "SCORE_MONEY", 16 },
    {       "SCORE_BONUS",  8 },
    {        "SCORE_HALF",  2 },
    {       "SCORE_TOTAL", 12 }
};

static struct Message product[] = {
    {      "DISK_ERROR", 39 },
    {   "FILES_MISSING", 18 },
    {      "MEMBERSHIP", 47 },
    {  "NOT_REGISTERED", 50 },
    {       "DUPLICATE", 40 },
    {  "WORKING_COPIES", 25 },
    {       "DEMO_COPY", 41 },
    {         "TIME_UP", 13 },
    {       "CALL_MECC", 28 },
    {      "LEGAL_COPY", 16 },
    {     "UNAVAILABLE", 28 },
    {     "SINGLE_USER", 54 },
    {      "OTHER_USER", 55 },
    {         "NETWORK", 17 },
    {       "TRY_LATER", 25 },
    { "NETWORK_LICENSE", 52 },
    {           "PHONE", 39 },
    {         "DETAILS", 10 }
};

#define COUNT(table) (sizeof(table) / sizeof(table[0]))

/* Reject the wrong edition before using any file offsets. */
static int recognized(FILE *file, struct Edition *edition)
{
    static unsigned char buffer[4096];
    unsigned long crc = 0xffffffffUL;
    unsigned count, i;
    int bit;

    while ((count = fread(buffer, 1, sizeof buffer, file)) != 0) {
        for (i = 0; i < count; i++) {
            crc ^= buffer[i];
            for (bit = 0; bit < 8; bit++)
                crc = (crc & 1) ? (crc >> 1) ^ 0xedb88320UL : crc >> 1;
        }
    }
    return !ferror(file) && ftell(file) == edition->size && ~crc == edition->crc;
}

/* Read only the named, NUL-terminated text. Preserve embedded newlines
   and escape C punctuation so each message stays on one source line. */
static int literal(FILE *file, FILE *header, int limit)
{
    int i, ch;

    putc('"', header);
    for (i = 0; i <= limit; i++) {
        ch = getc(file);
        if (ch == 0) {
            putc('"', header);
            return ferror(header) ? -1 : i;
        }
        if (i == limit)
            return -1;
        if (ch == '\n')
            fputs("\\n", header);
        else if (ch >= ' ' && ch <= '~') {
            if (ch == '"' || ch == '\\' || ch == '?')
                putc('\\', header);
            putc(ch, header);
        } else if (ch >= 128)
            /* Preserve high-bit characters in the guide and score labels. */
            fprintf(header, "\\%03o", (unsigned)ch);
        else
            return -1;
    }
    return -1;
}

static int message(FILE *file, FILE *header, char *name, int length)
{
    fprintf(header, "#define OT_%s ", name);
    return literal(file, header, length) == length && putc('\n', header) != EOF;
}

/* Some tables include empty strings. For example, every landmark
   has an entry in the store table even when there is no store. */
static int nameTable(FILE *file, FILE *header, char *name, long start, int count, int bytes, int longest, int minimum)
{
    int i;

    if (fseek(file, start, SEEK_SET))
        return 0;
    fprintf(header, "#define OT_%s ", name);
    for (i = 0; i < count; i++) {
        if (i)
            fputs(", \\\n    ", header);
        if (literal(file, header, longest) < minimum)
            return 0;
    }
    return putc('\n', header) != EOF && ftell(file) == start + bytes;
}

static int names(FILE *file, FILE *header, char *name, long start, int count, int bytes, int longest)
{
    return nameTable(file, header, name, start, count, bytes, longest, 1);
}

/* The original high scores go with the ten names. Convert each
   little-endian word to a decimal score in the private header. */
static int scores(FILE *file, FILE *header, long start)
{
    unsigned value;
    int i;

    if (fseek(file, start, SEEK_SET))
        return 0;
    fputs("#define OT_LEGEND_SCORES ", header);
    for (i = 0; i < 10; i++) {
        if (fread(&value, sizeof value, 1, file) != 1 || value > 32767)
            return 0;
        fprintf(header, "%s%u", i ? ", " : "", value);
    }
    return putc('\n', header) != EOF;
}

/* The later mouse error has a third line. Those editions also print
   a label on the splash screen before drawing the title. */
static int opening(FILE *file, FILE *header, struct Edition *edition)
{
    unsigned i;

    if (fseek(file, edition->startup, SEEK_SET))
        return 0;
    for (i = 0; i < COUNT(startup); i++)
        if (!message(file, header, startup[i].name, startup[i].length))
            return 0;
    if (edition->splash) {
        if (!message(file, header, "MOUSE_HELP", 49) || !message(file, header, "MOUSE_DRIVER", 27) || fseek(file, edition->splash, SEEK_SET)
            || !message(file, header, "SPLASH_LABEL", 12))
            return 0;
    } else if (!message(file, header, "MOUSE_HELP", 54))
        return 0;

    return !fseek(file, edition->archive, SEEK_SET) && message(file, header, "ARCHIVE_ERROR", 41) && message(file, header, "ARCHIVE_DAMAGED", 46)
        && message(file, header, "ARCHIVE_INSTALL", 35) && !fseek(file, edition->ranks, SEEK_SET) && message(file, header, "RANK_HIGH", 11)
        && message(file, header, "RANK_MIDDLE", 10) && message(file, header, "RANK_LOW", 9);
}

/* Three y coordinates describe one short section of the trail.
   All coordinates are relative to the top edge of the map. */
static int routeRows(FILE *file, FILE *header, char *name, int rows)
{
    int i, point[3];

    fprintf(header, "#define OT_%s ", name);
    for (i = 0; i < rows; i++) {
        if (fread(point, sizeof(int), 3, file) != 3 || point[0] < 0 || point[0] >= 128 || point[1] < 0 || point[1] >= 128 || point[2] < 0 || point[2] >= 128)
            return 0;
        if (i)
            fputs(", \\\n    ", header);
        fprintf(header, "{ %d, %d, %d }", point[0], point[1], point[2]);
    }
    return putc('\n', header) != EOF;
}

/* Dialog files and ordinary punctuation occur between the longer
   messages. Read each named string from its position in the data. */
struct StringEntry {
    int offset;
    char *name;
    int length;
};

static struct StringEntry warnings[] = {
    {    9,   "HUNT_OUTCOME", 16 },
    {   26,   "HUNT_BROUGHT", 17 },
    {   44,      "HUNT_SHOT",  9 },
    {   63,      "HUNT_USED", 18 },
    {   92,     "HUNT_AGAIN", 40 },
    {  133,    "HUNT_SCARCE", 25 },
    {  159,       "HUNT_FIT", 28 },
    {  202,     "HUNT_WAGON", 15 },
    {  218,     "HUNT_CARRY", 30 },
    {  258,      "HUNT_BACK", 14 },
    {  962,        "CROWDED", 43 },
    { 1006,     "CANNOT_FIX", 41 },
    { 1048,     "MUST_TRADE", 18 },
    { 1067,    "NO_INJURIES", 50 },
    { 1118, "SAVED_SUPPLIES", 18 },
    { 1146,     "YOUR_WAGON", 11 },
    { 1170, "WHILE_CROSSING", 26 },
    { 1197,       "YOU_LOST",  9 },
    { 1207,       "ALL_DIED", 32 },
    { 1240,        "DROWNED", 10 }
};

static struct StringEntry crossing[] = {
    {    0,    "TRAIL_CHOSEN", 33 },
    {  128,  "TO_GREEN_RIVER", 25 },
    {  154,      "TO_BRIDGER", 13 },
    {  168,  "TO_WALLA_WALLA", 17 },
    {  186,       "TO_DALLES", 11 },
    {  198,       "TO_BARLOW", 21 },
    {  220,      "GO_RAFTING", 26 },
    {  259,      "RIVER_HELP", 19 },
    {  279,      "FORD_LINE1", 50 },
    {  330,      "FORD_LINE2", 47 },
    {  378,      "FORD_LINE3",  9 },
    {  388,     "CAULK_LINE1", 50 },
    {  439,     "CAULK_LINE2", 48 },
    {  488,     "CAULK_LINE3", 35 },
    {  524,     "FERRY_LINE1", 51 },
    {  576,     "FERRY_LINE2", 45 },
    {  622,     "FERRY_LINE3", 45 },
    {  668,     "FERRY_LINE4", 28 },
    {  697,      "HIRE_LINE1", 43 },
    {  741,      "HIRE_LINE2", 47 },
    {  789,      "HIRE_LINE3", 17 },
    {  851,      "MUST_CROSS", 39 },
    {  891,      "RIVER_SIZE", 23 },
    {  915,     "RIVER_WIDTH", 15 },
    {  937,     "RIVER_DEPTH", 11 },
    {  971,   "BRIDGER_LINE1", 27 },
    {  999,   "BRIDGER_LINE2",  8 },
    { 1008,     "GREEN_LINE1", 24 },
    { 1033,     "GREEN_LINE2", 11 },
    { 1045,     "WALLA_LINE1", 27 },
    { 1073,     "WALLA_LINE2", 12 },
    { 1086, "DALLES_SHORTCUT", 31 },
    { 1118,     "TAKE_BARLOW", 25 },
    { 1144,       "RAFT_DOWN", 19 }
};

static struct StringEntry trade[] = {
    {   0,     "TRADE_NONE", 29 },
    {  30,       "TO_SPARE", 10 },
    {  53,    "TRADE_OFFER", 21 },
    {  75,      "TRADE_FOR",  5 },
    {  81,     "TRADE_DEAL", 15 },
    {  97,     "TRADE_HAVE", 10 },
    { 108,      "TRADE_END",  2 },
    { 125,         "TRADED", 11 },
    { 243, "TRADE_CLOTHING", 16 },
    { 260,     "TRADE_FOOD", 14 },
    { 277,    "TRADE_SPACE", 41 },
    { 319,    "TRADE_GRASS", 45 }
};

static struct StringEntry raft[] = {
    {   0,    "RAFT_LOST",  9 },
    {  10,  "RAFT_WHEELS", 13 },
    {  24, "RAFT_TONGUES", 14 },
    {  39,   "RAFT_AXLES", 12 },
    {  52,    "RAFT_FOOD", 15 },
    {  68, "RAFT_CLOTHES", 16 },
    {  85, "RAFT_BULLETS",  8 },
    {  94,    "RAFT_OXEN",  5 },
    { 100, "RAFT_DROWNED", 10 },
    { 111,    "RAFT_SUNK",  9 },
    { 121, "RAFT_NOTHING",  8 }
};

static struct StringEntry incidents[] = {
    {   18,   "EVENT_SNOWBOUND", 45 },
    {   64,       "EVENT_SNAKE", 23 },
    {   88,        "EVENT_FOOD", 36 },
    {  125,       "EVENT_FRUIT", 26 },
    {  152,    "EVENT_BLIZZARD",  9 },
    {  162,       "EVENT_STORM", 13 },
    {  176,         "EVENT_FOG", 10 },
    {  187,        "EVENT_HAIL", 10 },
    {  198,        "EVENT_LOST", 22 },
    {  221,       "EVENT_WRONG", 25 },
    {  247,  "EVENT_IMPASSABLE", 24 },
    {  272,       "EVENT_ROUGH", 12 },
    {  285,       "EVENT_WAGON", 16 },
    {  302,       "EVENT_FIXED", 31 },
    {  351,    "EVENT_REPLACED", 49 },
    {  401,      "EVENT_BROKEN", 24 },
    {  426,    "EVENT_STRANDED", 26 },
    {  453,     "EVENT_NO_OXEN", 22 },
    {  476,     "EVENT_SICK_OX", 14 },
    {  491,     "EVENT_DEAD_OX", 11 },
    {  503,         "EVENT_ARM", 18 },
    {  522,         "EVENT_LEG", 18 },
    {  541,        "EVENT_WIND", 13 },
    {  555,     "EVENT_OX_LOST", 19 },
    {  575,     "EVENT_MISSING", 10 },
    {  586,        "EVENT_FIRE", 31 },
    {  634, "EVENT_EMPTY_WAGON", 39 },
    {  674,   "EVENT_EMPTY_END", 29 },
    {  704,       "EVENT_FOUND", 10 },
    {  715,   "EVENT_ABANDONED", 23 },
    {  739,      "EVENT_STOLEN", 14 },
    {  754,   "EVENT_THEFT_END", 17 },
    {  772,    "EVENT_NO_GRASS", 22 },
    {  795,   "EVENT_BAD_WATER", 10 },
    {  806,    "EVENT_NO_WATER",  9 },
    {  830,          "EVENT_OX",  3 },
    {  834,   "EVENT_OX_PLURAL",  2 },
    {  837,         "EVENT_SET",  4 },
    {  844,    "EVENT_CLOTHING", 12 },
    {  857,      "EVENT_BULLET",  7 },
    {  867,       "EVENT_WHEEL", 12 },
    {  882,        "EVENT_AXLE", 11 },
    {  896,      "EVENT_TONGUE", 13 },
    {  912,       "EVENT_POUND",  6 },
    {  921,     "EVENT_OF_FOOD",  8 },
    {  933,         "EVENT_AND",  4 },
    { 1182,        "EVENT_DIED", 19 },
    { 1212,    "EVENT_MOURNING", 30 }
};

static int messages(FILE *file, FILE *header, long start, struct StringEntry *entries, unsigned count)
{
    unsigned i;

    for (i = 0; i < count; i++)
        if (fseek(file, start + entries[i].offset, SEEK_SET) || !message(file, header, entries[i].name, entries[i].length))
            return 0;
    return 1;
}

/* Each rock course has a starting and ending x coordinate. The small
   map uses a separate x coordinate for each step down the river. */
static int raftCoordinates(FILE *file, FILE *header, char *name, int count, unsigned width)
{
    int i;
    long x;

    fprintf(header, "#define OT_%s ", name);
    for (i = 0; i < count; i++) {
        x = 0;
        if (fread(&x, width, 1, file) != 1 || x < 0 || x >= 640)
            return 0;
        if (i)
            fputs(i % 12 ? ", " : ", \\\n    ", header);
        fprintf(header, "%ld", x);
    }
    return putc('\n', header) != EOF;
}

static int raftPaths(FILE *file, FILE *header, long messages)
{
    /* The filenames occupy 135 bytes between the map and the labels. */
    long start = messages - 135 - 60 * sizeof(int) - 24 * sizeof(long);

    return !fseek(file, start, SEEK_SET) && raftCoordinates(file, header, "ROCK_START", 12, sizeof(long)) && raftCoordinates(file, header, "ROCK_END", 12, sizeof(long))
        && raftCoordinates(file, header, "RAFT_PATH", 60, sizeof(int));
}

static struct StringEntry travel[] = {
    {  386,   "TRAIL_START", 32 },
    {  421, "TRAIL_BROUGHT", 17 },
    {  439,   "TRAIL_POUND",  6 },
    {  448,    "TRAIL_FOOD",  9 },
    {  458,  "TRAIL_BOUGHT", 11 },
    {  470,   "TRAIL_STORE", 14 },
    {  485,    "TRAIL_HUNT", 20 },
    {  506,    "TRAIL_FORD", 28 },
    {  535,   "TRAIL_CAULK", 60 },
    {  596,   "TRAIL_FERRY", 43 },
    {  640,   "TRAIL_GUIDE", 59 },
    {  723,    "TRAIL_REST", 24 },
    {  748,     "TRAIL_DAY",  4 },
    {  757, "TRAIL_REACHED", 17 },
    {  883,   "TRAIL_MILES",  4 },
    {  976,     "TRAIL_LBS",  5 },
    {  982, "TRAIL_STOPPED",  7 },
    {  990, "TRAIL_RESTING",  7 },
    {  998, "TRAIL_DELAYED",  7 },
    { 1006,  "TRAIL_MOVING",  6 },
    { 1013,  "TRAIL_TIPPED",  6 },
    { 1020,    "TRAIL_SANK",  4 },
    { 1025,  "TRAIL_MEMBER",  7 },
    { 1035, "TRAIL_DROWNED", 23 },
    { 1059,   "TRAIL_WAGON", 11 },
    { 1071,    "TRAIL_LOST", 14 }
};

/* Each route has an extra column beyond the 18 landmarks. A zero
   mileage marks an unused stop or a fort bypassed on that route. */
static int mileages(FILE *file, FILE *header, long start)
{
    int route, stop, miles;

    if (fseek(file, start, SEEK_SET))
        return 0;
    fputs("#define OT_ROUTE_MILES ", header);
    for (route = 0; route < 4; route++) {
        if (route)
            fputs(", \\\n    ", header);
        fputs("{ ", header);
        for (stop = 0; stop < 19; stop++) {
            if (fread(&miles, sizeof(int), 1, file) != 1 || miles < 0 || miles > 3000)
                return 0;
            fprintf(header, "%s%d", stop ? ", " : "", miles);
        }
        fputs(" }", header);
    }
    return putc('\n', header) != EOF;
}

/* DOS mouse drivers use a pair of 16 by 16 monochrome bitmaps.
   The first masks the screen pixels and the second toggles them. */
static int cursorRows(FILE *file, FILE *header, char *name)
{
    unsigned mask;
    int i;

    fprintf(header, "#define OT_%s ", name);
    for (i = 0; i < 16; i++) {
        if (fread(&mask, sizeof mask, 1, file) != 1)
            return 0;
        fprintf(header, "%s0x%04x", i ? ", " : "", mask);
    }
    return putc('\n', header) != EOF;
}

static int extract(FILE *file, FILE *header, struct Edition *edition)
{
    unsigned i;

    /* The demo replaces the saved game extension with a longer
       dialog filename between the landmarks and the journal entries. */
    long travelText = edition->travel + (edition->death ? 0 : 7);

    if (fseek(file, edition->sight, SEEK_SET) || !cursorRows(file, header, "SIGHT_MASK") || !cursorRows(file, header, "SIGHT_IMAGE"))
        return 0;
    if (!mileages(file, header, edition->travel - 4 * 19 * sizeof(int)) || !names(file, header, "TRAIL_TOWNS", edition->travel, 18, 327, 34)
        || !messages(file, header, travelText, travel, COUNT(travel)) || !names(file, header, "MONTHS", travelText + 777, 12, 86, 9)
        || !names(file, header, "TRAIL_PACES", travelText + 893, 3, 26, 9) || !names(file, header, "TRAIL_RATIONS", travelText + 919, 3, 26, 10))
        return 0;

    if (!opening(file, header, edition) || fseek(file, edition->route, SEEK_SET) || !routeRows(file, header, "FORT_BRIDGER", 6) || !routeRows(file, header, "FORT_WALLA_WALLA", 8)
        || !routeRows(file, header, "TRAIL", 55) || !names(file, header, "LEGEND_NAMES", edition->legends, 10, 143, 15) || !scores(file, header, edition->scores)
        || !names(file, header, "LANDMARK_NAMES", edition->landmarks, 17, 289, 34))
        return 0;

    if (!names(file, header, "WARNINGS", edition->warnings + 273, 15, 662, 69) || !names(file, header, "TRADE_GOODS", edition->trade + 155, 8, 83, 15)
        || !messages(file, header, edition->warnings, warnings, COUNT(warnings)) || !messages(file, header, edition->crossing, crossing, COUNT(crossing))
        || !messages(file, header, edition->trade, trade, COUNT(trade)))
        return 0;

    if (fseek(file, edition->store, SEEK_SET) || !message(file, header, "WAGON_FULL", 103) || !nameTable(file, header, "STORES", ftell(file), 17, 94, 16, 0)
        || fseek(file, edition->grass, SEEK_SET) || !message(file, header, "NOT_ENOUGH_GRASS", 61) || !message(file, header, "MORE_OXEN", 5)
        || !message(file, header, "BUY_FEWER_OXEN", 45))
        return 0;

    if (edition->arrival && (fseek(file, edition->arrival, SEEK_SET) || !message(file, header, "PULLING_IN", 22)))
        return 0;
    if (fseek(file, edition->diskErrors, SEEK_SET))
        return 0;
    for (i = 0; i < COUNT(diskErrors); i++)
        if (!message(file, header, diskErrors[i].name, diskErrors[i].length))
            return 0;

    if (fseek(file, edition->memory, SEEK_SET))
        return 0;
    for (i = 0; i < COUNT(memory); i++)
        if (!message(file, header, memory[i].name, memory[i].length))
            return 0;

    if (fseek(file, edition->pace, SEEK_SET) || !message(file, header, "CHANGE_PACE", 34) || fseek(file, edition->rations, SEEK_SET) || !message(file, header, "CHANGE_RATIONS", 28)
        || fseek(file, edition->recovery, SEEK_SET) || !message(file, header, "RECOVERED", 15))
        return 0;

    if (!names(file, header, "PARTY_NAMES", edition->party, 10, 51, 5) || !names(file, header, "CONDITIONS", edition->status, 11, 101, 10)
        || !names(file, header, "OCCUPATIONS", edition->status + 101, 8, 71, 11) || !names(file, header, "HEALTH_RATINGS", edition->status + 172, 5, 31, 9)
        || !names(file, header, "GUIDE_TOPICS", edition->topics, 61, 899, 26))
        return 0;

    /* The demo lacks the ending screens. */
    if (edition->death && (fseek(file, edition->death, SEEK_SET) || !message(file, header, "DEATH_LINE1", 32) || !message(file, header, "DEATH_LINE2", 50)))
        return 0;

    if (edition->score) {
        if (fseek(file, edition->score, SEEK_SET))
            return 0;
        for (i = 0; i < COUNT(score); i++)
            if (!message(file, header, score[i].name, score[i].length))
                return 0;
        /* The default name follows two dialog filenames. */
        if (fseek(file, sizeof("SCORE2.CTR") + sizeof("SCORE1.CTR"), SEEK_CUR) || !message(file, header, "SCORE_ANONYMOUS", 16))
            return 0;
    }

    if (!messages(file, header, edition->incidents, incidents, COUNT(incidents)) || !names(file, header, "EVENT_PARTS", edition->incidents, 3, 18, 6)
        || !names(file, header, "ILLNESS_LINES", edition->incidents + 938, 6, 122, 30) || !nameTable(file, header, "DEATH_LINES", edition->incidents + 1060, 9, 106, 23, 0))
        return 0;

    if (fseek(file, edition->riverTitle, SEEK_SET) || !message(file, header, "CROSSING_TITLE", 18))
        return 0;
    if (edition->raft && (!raftPaths(file, header, edition->raft) || !messages(file, header, edition->raft, raft, COUNT(raft))))
        return 0;

    if (fseek(file, edition->product, SEEK_SET))
        return 0;
    for (i = 0; i < COUNT(product); i++) {
        /* The second printf format follows the first message. */
        if (i == 1 && fseek(file, sizeof("\n%s"), SEEK_CUR))
            return 0;
        if (!message(file, header, product[i].name, product[i].length))
            return 0;
    }
    return 1;
}

/* TLINK follows the segment directory with a 12-byte name field and
   the day, month and year. Save the date as text for the guest clock.
   The linker will create a new directory and write its own metadata. */
static int linkDate(FILE *file, long size)
{
    unsigned last, pages, year;
    int day, month, ok;
    long end, table, count;
    char signature[4];
    FILE *out;

    if (fseek(file, 2, SEEK_SET) || !fread(&last, sizeof last, 1, file) || !fread(&pages, sizeof pages, 1, file) || !pages || last >= 512)
        return 0;
    end = (pages - 1) * 512L + (last ? last : 512);
    if (end > size - 16 || fseek(file, end, SEEK_SET) || !fread(signature, sizeof signature, 1, file) || memcmp(signature, "FBOV", 4) || fseek(file, end + 8, SEEK_SET)
        || !fread(&table, sizeof table, 1, file) || !fread(&count, sizeof count, 1, file))
        return 0;
    if (table < 0 || table > end - 16 || count < 1 || count > (end - table - 16) / 8 || fseek(file, table + count * 8 + 12, SEEK_SET))
        return 0;
    day = fgetc(file);
    month = fgetc(file);
    if (!fread(&year, sizeof year, 1, file) || year < 1980 || year > 2099 || day < 1 || day > 31 || month < 1 || month > 12)
        return 0;
    out = fopen("linkdate.txt", "w");
    if (!out)
        return 0;
    ok = fprintf(out, "%02d/%02d/%04u\n", month, day, year) > 0;
    return fclose(out) == 0 && ok;
}

int main(int argc, char **argv)
{
    FILE *file, *header;
    unsigned i;
    int ok;

    if (argc != 2)
        return 1;
    for (i = 0; i < COUNT(editions); i++)
        if (!strcmp(argv[1], editions[i].name))
            break;
    file = fopen("original.bin", "rb");
    if (i == COUNT(editions) || !file || !recognized(file, &editions[i])) {
        puts("Check the edition of the installed OREGON.EXE.");
        return 1;
    }
    if (!linkDate(file, editions[i].size)) {
        puts("Could not read the DOS link date.");
        fclose(file);
        return 1;
    }
    header = fopen("ottext.h", "w");
    if (!header)
        return 1;
    ok = extract(file, header, &editions[i]);
    fclose(file);
    if (fclose(header) || !ok) {
        puts("Could not prepare the DOS messages.");
        return 1;
    }
    return 0;
}
