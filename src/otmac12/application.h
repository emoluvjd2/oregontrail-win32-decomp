#ifndef APPLICATION_H
#define APPLICATION_H

/* Macintosh Toolbox interfaces and records for the two data owners. */

#include <AppleTalk.h>
#include <Dialogs.h>
#include <AppleEvents.h>
#include <Retrace.h>
#include <Sound.h>
#include <Desk.h>
#include <Lists.h>
#include <DiskInit.h>
#include <OSEvents.h>
#include <Scrap.h>
#include <Traps.h>
#include <GestaltEqu.h>
#include <Menus.h>
#include <Memory.h>
#include <Resources.h>
#include <ToolUtils.h>
#include <Events.h>
#include <TextEdit.h>
#include <Files.h>
#include <Fonts.h>
#include <Errors.h>
#include <OSUtils.h>
#include <SegLoad.h>
#include "items.h"
#include "journey.h"
#include "images.h"
#include "config.h"

typedef struct {
    Boolean hasColorQuickDraw;
    Boolean color;
    Rect bounds;
    CGrafPtr world;
    GrafPort port;
    GDHandle device;
    short depth;
    short purgeable;
    Handle pixels;
    long size;
    GrafPtr savedPort;
    GDHandle savedDevice;
    short signal;
    SpriteState *first;
    SpriteState *last;
    void (*background)(Rect *);
    void (*signalProc)(short);
} Animator;

typedef struct {
    unsigned char sender, status;
    short route;
    long lastSeen;
    Str15 name, gameName;
} LobbyEntry;

enum { maxPlayers = 32, maxListings = 60 };

enum { effectLimit = 8 };

enum { partySize = 5 };

typedef struct {
    unsigned char command, slot;
    short lost[supplyCount];
    unsigned char drowned[partySize], unused;
} Crossing;

enum { maxRocks = 3, noPreviousLane = -999 };

typedef struct {
    void (*receive)(Ptr);
    unsigned char kind;
} MessageHandler;

enum { maxPayload = 570 };

typedef struct {
    short status;
    signed char busy;
    unsigned char recipient;
    short route;
    long retryAt;
    unsigned char retryCount, recipients;
    unsigned char acknowledged[maxPlayers];
    MPPParamBlock request;
    unsigned char frame[36];
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12, sourceRoute;
    char payload[maxPayload];
} Packet;

typedef struct {
    long savedA5;
    VBLTask task;
} ModelClock;

typedef struct {
    unsigned char kind, detail;
    short first, second;
} PartyEvent;

typedef struct {
    signed char h, v;
} MapStep;

typedef MapStep **MapPath;

typedef struct {
    long size;
    PixMap map;
} ImageRecord;

enum { buffalo, deer, rabbit, squirrel, elk, bear, pronghorn, animalTypes };

enum { sceneryFrames = 20 };

typedef struct {
    SpriteFrame *right, *left;
} AnimalFrames;

typedef struct {
    ImageListHandle right, left;
} AnimalSheets;

typedef struct {
    unsigned char status, occupation, living, unknown3;
    long cents;
    short supplies[supplyCount];
    Str15 gameName;
    Str15 names[5];
} LobbyMessage;

enum { trailStopCount = 18 };

typedef struct {
    unsigned short direct, alternate;
} LegLength;

typedef struct {
    short route;
    unsigned char sender, count, phase, reserved;
    unsigned char status[maxPlayers];
    short routes[maxPlayers];
    Str15 gameName;
    Str15 leaders[maxPlayers];
} RestoredSession;

enum { maxActions = 24, maxTimers = 16 };

typedef struct {
    unsigned long elapsed, interval;
    ItemHandle item;
} ItemTimer;

enum { maxTitleSprites = 20 };

#endif
