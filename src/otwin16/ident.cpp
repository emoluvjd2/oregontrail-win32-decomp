#include "oregon.h"
#include <stdio.h>
#include <string.h>
#include "app/identity.h"
// PRODUCT.PF supplies the licensee name for the splash screen.
void DisplayIdent(HDC hDC)
{
    FILE *fp;
    ident_struct ident;
    unsigned int retval;

    fp = _fsopen("product.pf", "rb", 0x20);
    if (!fp)
        FatalAppExit(0, OT_TEXT_IDENT_OPEN);

    retval = fread(&ident, sizeof ident, 1, fp);
    if (!retval) {
        fclose(fp);
        FatalAppExit(0, OT_TEXT_IDENT_READ);
    }
    fclose(fp);

    if (!ident.ident_flag)
        return;

    if (!strlen(ident.ident_string))
        FatalAppExit(0, OT_TEXT_IDENT_REQUIRED);

    unsigned long color = 0;
    SetTextColor(hDC, color);
    SetTextAlign(hDC, 6);
    SetBkMode(hDC, 1);
    SetBkMode(hDC, -1);
    TextOut(hDC, 320, 315, "Licensed to:", 12);
    TextOut(hDC, 320, 340, ident.ident_string, strlen(ident.ident_string));
}
