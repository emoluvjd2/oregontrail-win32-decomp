#if __BORLANDC__ == 0x410
        DRAWITEMSTRUCT *dis = (LPDRAWITEMSTRUCT)lParam;
#else
        // BC5 rejects an initializer that a later case label bypasses.
        DRAWITEMSTRUCT *dis;
        dis = (LPDRAWITEMSTRUCT)lParam;
#endif
