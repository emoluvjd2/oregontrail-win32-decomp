enum { faceWidth = 42, faceHeight = 46, monoIconSize = 128 };

/* Each 42-pixel row has six blank bits at the right to align the next row. */
const unsigned short buttonDown[faceHeight][3] = {
    CD_BITMAP(buttonDown)
};

const unsigned short buttonUp[faceHeight][3] = {
    CD_BITMAP(buttonUp)
};
