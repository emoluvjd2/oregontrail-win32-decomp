#ifndef IMAGES_H
#define IMAGES_H

/* A frame can refer to a pixmap or to a monochrome bitmap. Save
   both poses so moving a sprite can invalidate its old rectangle. */
typedef union {
    PixMapHandle map;
    Ptr data;
} FrameStorage;

typedef struct {
    FrameStorage pixels;
    short format;
    Rect bounds;
} SpriteFrame;

typedef struct {
    short visible;
    Point position;
    Rect destination;
    Rect source;
    SpriteFrame image;
    SpriteFrame mask;
    short transferMode;
} SpritePose;

typedef struct SpriteState {
    short kind;
    short changed;
    SpritePose current;
    SpritePose previous;
    short moveTicks;
    short moveDelay;
    short dx, dy;
    Fixed speedX;
    Fixed speedY;
    Fixed x;
    Fixed y;
    short frameTicks;
    short frameDelay;
    short firstFrame;
    short currentFrame;
    short lastFrame;
    SpriteFrame *images;
    SpriteFrame *masks;
    void (*frameProc)(struct SpriteState *);
    unsigned char unknown154[8];
    void (*afterDraw)(struct SpriteState *);
    Ptr script;
    long offset;
    short elapsed, duration;
    Boolean (*commandProc)(short, struct SpriteState *, Boolean);
    unsigned short repetitions;
    short remove;
    struct SpriteState *next;
    struct SpriteState *previousSprite;
} SpriteState;

typedef struct {
    Handle data;
    PixMapHandle map;
    short rowBytes;
    Rect bounds;
} Image;

typedef struct {
    short monoID, colorID, first;
    short count;
    short depth;
    Image images[1];
} ImageList, **ImageListHandle;

#endif
