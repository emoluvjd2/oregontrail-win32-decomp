typedef char DIBResSizeCheck[sizeof(DIBRes) == 10 ? 1 : -1];

int DIBObj::LoadRes(unsigned int hInstance, unsigned int resID)
{
    int retval;

    HGLOBAL hGlobal;
    // This pointer is valid only while the descriptor is locked.
    DIBRes *dibRes;

    if (!resID)
        return 0;

    // Win16 passes the unsigned descriptor ID as the low word of the name.
    if ((hGlobal = LoadResource(hInstance,
            FindResource(hInstance, (LPCSTR)(long)resID,
                         MAKEINTRESOURCE(RT_DIBOBJ)))) == 0)
        return 0;

    if ((dibRes = (DIBRes *)LockResource(hGlobal)) == 0)
        return 0;

    // A descriptor with no bitmap still supplies a destination.
    // A later call to LoadDIB can fill it without changing the layout.
    rect.left = x = dibRes->x;
    rect.top = y = dibRes->y;
    width = dibRes->width;
    height = dibRes->height;
    rect.right = dibRes->x + dibRes->width;
    rect.bottom = dibRes->y + dibRes->height;

    if (dibRes->bitmapRes > 0)
        LoadDIB(hInstance, (unsigned short)dibRes->bitmapRes, x, y, width, height);

    // Success describes the descriptor, even when LoadDIB failed.
    UnlockResource(hGlobal);
    retval = FreeResource(hGlobal);
    return 1;
}
