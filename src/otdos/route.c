/* Draw the portion of the trail already traveled on the small map. */
#include <ottext.h>
#include "screen.h"
#include "game.h"

enum { MAP_LEFT = 116, MAP_TOP = 114 };

/* Each point is a two-pixel vertical stroke. The rows of the map data
   give three successive heights. Level stretches can reuse a row. */
#define POINT(row) grDrawLine(x + MAP_LEFT, (row)[i] + (MAP_TOP - 1), x + MAP_LEFT, (row)[i] + MAP_TOP)

#define WEST(miles, start, end, row) \
    do { \
        i = 0; \
        if (distance > (miles)) { \
            for (x = (start); x >= (end); x--) { \
                POINT(row); \
                i++; \
            } \
        } \
    } while (0)

/* Where the route bends north or south, the three points share an x. */
#define BEND(miles, column, row) \
    do { \
        i = 0; \
        if (distance > (miles)) { \
            x = (column); \
            for (i = 0; i < 3; i++) \
                POINT(row); \
        } \
    } while (0)

int DrawRoute(long distance, int route)
{
    int i, x, oldColor, extra = 0;
    int bridger[][3] = { OT_FORT_BRIDGER };
    int walla[][3] = { OT_FORT_WALLA_WALLA };
    int trail[][3] = { OT_TRAIL };

    oldColor = grGetColor();
    grSetColor(colors[CYAN]);
    grDisplayMouse(grHIDE);

    /* Independence to South Pass. The map advances in discrete steps. */
    WEST(33, 231, 229, trail[0]);
    WEST(66, 228, 226, trail[1]);
    WEST(99, 225, 223, trail[2]);
    WEST(120, 222, 220, trail[3]);
    WEST(140, 219, 217, trail[4]);
    WEST(160, 216, 214, trail[5]);
    WEST(180, 213, 211, trail[6]);
    WEST(205, 210, 208, trail[7]);
    WEST(230, 207, 205, trail[8]);
    WEST(255, 204, 202, trail[9]);
    WEST(290, 201, 199, trail[10]);
    WEST(305, 198, 196, trail[10]);
    WEST(325, 195, 193, trail[10]);
    WEST(345, 193, 191, trail[10]);
    WEST(385, 190, 188, trail[10]);
    WEST(405, 187, 185, trail[10]);
    WEST(430, 184, 182, trail[11]);
    WEST(455, 181, 179, trail[11]);
    WEST(480, 178, 176, trail[11]);
    WEST(493, 175, 173, trail[11]);
    WEST(510, 172, 170, trail[11]);
    WEST(525, 169, 167, trail[11]);
    WEST(540, 166, 164, trail[12]);
    WEST(550, 163, 161, trail[13]);
    WEST(595, 160, 158, trail[14]);
    WEST(635, 157, 155, trail[15]);
    WEST(650, 154, 152, trail[16]);
    WEST(670, 151, 149, trail[17]);
    WEST(700, 148, 146, trail[18]);
    WEST(730, 145, 143, trail[19]);
    WEST(760, 142, 140, trail[20]);
    WEST(790, 139, 137, trail[21]);
    WEST(810, 136, 134, trail[22]);
    WEST(825, 133, 131, trail[23]);
    WEST(860, 130, 128, trail[24]);
    WEST(880, 127, 125, trail[25]);
    WEST(900, 124, 122, trail[25]);
    WEST(925, 121, 119, trail[26]);

    /* The detour through Fort Bridger adds 94 miles to every later stop. */
    if (route == BOTH_FORTS || route == SKIP_WALLA_WALLA) {
        WEST(940, 118, 116, bridger[0]);
        WEST(960, 115, 113, bridger[1]);
        WEST(980, 112, 110, bridger[2]);
        BEND(1050, 110, bridger[3]);
        BEND(1100, 111, bridger[4]);
        BEND(1150, 110, bridger[5]);
        extra = 94;
    } else {
        WEST(960, 118, 116, trail[27]);
        WEST(1005, 115, 113, trail[27]);
        WEST(1050, 112, 110, trail[27]);
    }

    /* Both paths rejoin before reaching the Blue Mountains. */
    WEST(extra + 1090, 109, 107, trail[27]);
    WEST(extra + 1120, 106, 104, trail[28]);
    WEST(extra + 1160, 103, 101, trail[29]);
    WEST(extra + 1200, 100, 98, trail[30]);
    WEST(extra + 1220, 97, 95, trail[31]);
    WEST(extra + 1250, 94, 92, trail[32]);
    WEST(extra + 1280, 91, 89, trail[33]);
    WEST(extra + 1310, 88, 86, trail[34]);
    WEST(extra + 1340, 85, 83, trail[34]);
    WEST(extra + 1370, 82, 80, trail[34]);
    WEST(extra + 1395, 79, 77, trail[35]);
    WEST(extra + 1410, 76, 74, trail[36]);
    WEST(extra + 1435, 73, 71, trail[37]);
    WEST(extra + 1470, 70, 68, trail[38]);
    WEST(extra + 1510, 67, 65, trail[39]);
    WEST(extra + 1550, 64, 62, trail[40]);
    BEND(extra + 1590, 61, trail[41]);
    BEND(extra + 1620, 62, trail[42]);
    BEND(extra + 1660, 61, trail[43]);
    WEST(extra + 1690, 60, 58, trail[44]);
    BEND(extra + 1710, 57, trail[45]);

    /* The road to Fort Walla Walla adds another 50 miles. */
    if (route == BOTH_FORTS || route == SKIP_BRIDGER) {
        BEND(extra + 1725, 58, walla[0]);
        BEND(extra + 1735, 59, walla[1]);
        BEND(extra + 1745, 59, walla[2]);
        WEST(extra + 1755, 58, 56, walla[3]);
        WEST(extra + 1765, 55, 53, walla[4]);
        WEST(extra + 1790, 52, 50, walla[4]);
        WEST(extra + 1820, 49, 47, walla[5]);
        WEST(extra + 1850, 46, 44, walla[6]);
        WEST(extra + 1880, 43, 42, walla[7]);
        extra += 50;
    } else {
        WEST(extra + 1730, 56, 54, trail[46]);
        WEST(extra + 1750, 53, 51, trail[47]);
        WEST(extra + 1780, 50, 48, trail[48]);
        WEST(extra + 1800, 47, 45, trail[49]);
        WEST(extra + 1830, 44, 42, trail[50]);
    }

    WEST(extra + 1860, 41, 39, trail[51]);
    WEST(extra + 1890, 38, 36, trail[52]);
    WEST(extra + 1910, 35, 33, trail[53]);
    /* The last section extends one more column to the river. */
    i = 0;
    if (distance > extra + 1935) {
        for (x = 32; x >= 30; x--) {
            POINT(trail[54]);
            i++;
        }
        grDrawLine(145, 156, 145, 157);
    }
    grDisplayMouse(grSHOW);
    grSetColor(oldColor);
    return 0;
}
