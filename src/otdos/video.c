#include "genus.h"

/* Return the number of bits per pixel. Zero tells the caller to display
   the video setup error after restoring the text screen. */
int StartVideo(int force16)
{
    struct VesaInfo info;
    int mode;
    int depth = 0;

    /* Genus returns zero on success. Prefer the VESA driver when it
       can provide 256 colors, unless setup requested standard VGA. */
    if (!force16 && !gxVESAInstalled(&info))
        gxSetChipset(chipVESA);

    if (!gxVerifyDisplayType(gxVESA_101) && !force16) {
        mode = gxVESA_101;
        depth = 8;
    } else if (!gxVerifyDisplayType(gxVGA_12)) {
        mode = gxVGA_12;
        depth = 4;
    }

    /* Both modes show 640 by 480 pixels. In VESA mode the video card
       may leave space at the end of each row. gxSetDisplay gets the
       row length from the BIOS before gxSetMode leaves text mode. */
    if (depth && !gxSetDisplay(mode))
        gxSetMode(gxGRAPHICS);
    return depth;
}

void StopVideo(void)
{
    gxSetMode(gxTEXT);
}
