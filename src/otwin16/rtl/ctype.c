/* The Win16 C locale. Decimal digits have their own flag. Only A-F and
   a-f also carry the flag for hexadecimal letters. */
#include <ctype.h>

enum {
    Control = _IS_CTL,
    Separator = _IS_SP | _IS_CTL,
    Space = _IS_SP,
    Punct = _IS_PUN,
    Digit = _IS_DIG,
    Upper = _IS_UPP,
    Lower = _IS_LOW,
    UpperHex = Upper | _IS_HEX,
    LowerHex = Lower | _IS_HEX
};

unsigned char _ctype[257] = {
    0,  /* EOF */
    Control, Control, Control, Control, Control, Control, Control, Control,
    Control, Separator, Separator, Separator, Separator, Separator, Control, Control,
    Control, Control, Control, Control, Control, Control, Control, Control,
    Control, Control, Control, Control, Control, Control, Control, Control,
    Space, Punct, Punct, Punct, Punct, Punct, Punct, Punct,
    Punct, Punct, Punct, Punct, Punct, Punct, Punct, Punct,
    Digit, Digit, Digit, Digit, Digit, Digit, Digit, Digit, Digit, Digit,
    Punct, Punct, Punct, Punct, Punct, Punct, Punct,
    UpperHex, UpperHex, UpperHex, UpperHex, UpperHex, UpperHex,
    Upper, Upper, Upper, Upper, Upper, Upper, Upper, Upper, Upper, Upper,
    Upper, Upper, Upper, Upper, Upper, Upper, Upper, Upper, Upper, Upper,
    Punct, Punct, Punct, Punct, Punct, Punct,
    LowerHex, LowerHex, LowerHex, LowerHex, LowerHex, LowerHex,
    Lower, Lower, Lower, Lower, Lower, Lower, Lower, Lower, Lower, Lower,
    Lower, Lower, Lower, Lower, Lower, Lower, Lower, Lower, Lower, Lower,
    Punct, Punct, Punct, Punct, Control
    /* Bytes 128 through 255 are unclassified. */
};
