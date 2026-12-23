/* The archives contain PCX pictures in two color depths. A name
   ending in .PCC is a template for either .PC4 or .PC8. */
#include <string.h>
#include "screen.h"
#include "otalloc.h"

/* Keep a picture for repeated drawing. PCX bounds include both corners. */
int LoadImage(struct GXImage **image, char *name)
{
    struct PcxHeader header;

    if (screenDepth == 8)
        name[strlen(name) - 1] = '8';
    else
        name[strlen(name) - 1] = '4';
    *image = AllocateMemory(sizeof(struct GXImage));
    pcxGetLibHeader(&archive, name, &header);
    gxCreateVirtual(imageMemory, *image, gxGetDisplay(),
                    header.right - header.left + 1, header.bottom - header.top + 1);
    pcxLibVirtual(&archive, name, *image, 0, 0);
    return 0;
}

/* Draw directly from the archive instead of allocating an image. */
int ShowImage(char *name, int x, int y)
{
    if (screenDepth == 8)
        name[strlen(name) - 1] = '8';
    else
        name[strlen(name) - 1] = '4';
    pcxLibDisplay(&archive, name, x, y, 0);
    return 0;
}
