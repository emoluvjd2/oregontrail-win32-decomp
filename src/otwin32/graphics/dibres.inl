// OTCTRL.CPP, lines 295-331. A descriptor may specify only a rectangle.
typedef char DIBResSizeCheck[sizeof(DIBRes) == 10 ? 1 : -1];

int DIBObj::LoadRes(void* hInstance, short resID)
{
    HGLOBAL hGlobal;
    DIBRes *dibRes;

    // The Win95 program sign-extends resID. Win16 uses an unsigned ID.
    if (!resID)
        return 0;
    if ((hGlobal = LoadResource(hInstance,
            FindResource(hInstance, (LPCSTR)(long)resID, MAKEINTRESOURCE(RT_DIBOBJ)))) == 0)
        return 0;
    if ((dibRes = (DIBRes *)LockResource(hGlobal)) == 0)
        return 0;

    rect.left = x = dibRes->x;
    rect.top = y = dibRes->y;
    width = dibRes->width;
    height = dibRes->height;
    rect.right = dibRes->x + dibRes->width;
    rect.bottom = dibRes->y + dibRes->height;
    if (dibRes->bitmapRes > 0)
        LoadDIB(hInstance, (unsigned short)dibRes->bitmapRes, x, y, width, height);

    FreeResource(hGlobal);
    return 1;
}
