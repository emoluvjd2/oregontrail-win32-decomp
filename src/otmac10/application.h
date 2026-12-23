/* Shared types for the diskette application and startup data. */
#ifndef APPLICATION_H
#define APPLICATION_H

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
    GrafPtr world;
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
    long lastSeen;
    Str15 name, gameName;
} LobbyEntry;

enum { maxPlayers = 32, maxListings = 60, maxWagons = 30, broadcast = 255 };

enum { effectLimit = 8, sampleBase = 10000, endMarker = 'Paul' };

enum { dead = 9, wagonReady = 8, partySize = 5 };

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

enum { packetCount = 16, maxPayload = 572, eventCount = 8 };

typedef struct {
    short status;
    signed char busy;
    unsigned char recipient;
    long retryAt;
    unsigned char retryCount, recipients;
    unsigned char acknowledged[maxPlayers];
    MPPParamBlock request;
    unsigned char frame[36];
    long serial;
    unsigned short length;
    unsigned char source, fragments, part, flags, kind, reserved;
    short unknown12;
    char payload[maxPayload];
} Packet;

typedef struct {
    long savedA5;
    VBLTask task;
} ModelClock;

typedef struct {
    unsigned char kind, detail, first, second;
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

enum { sceneryFrames = 20, maxAttempts = 20, maxActiveAnimals = 2, maxHits = 4 };

typedef struct {
    SpriteFrame *right, *left;
} AnimalFrames;

typedef struct {
    ImageListHandle right, left;
} AnimalSheets;

typedef struct {
    unsigned char status, occupation;
    long cents;
    short supplies[supplyCount];
    unsigned char living;
    Str15 gameName;
    unsigned char unknown37;
    Str15 names[5];
} LobbyMessage;

enum { trailStopCount = 18 };

typedef struct {
    unsigned short direct, alternate;
} LegLength;

typedef struct {
    unsigned char sender, count, phase;
    Str15 gameName;
    unsigned char status[maxPlayers];
    Str15 leaders[maxPlayers];
} RestoredSession;

enum { maxActions = 24, maxTimers = 16 };

typedef struct {
    unsigned long elapsed, interval;
    ItemHandle item;
} ItemTimer;

enum { maxTitleSprites = 20, ticksPerSecond = 60 };

#endif
