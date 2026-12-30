#ifndef OTWIN_HUNT_STRINGS_H
#define OTWIN_HUNT_STRINGS_H

// String resources used to assemble the result dialog one phrase at a
// time. The journal shares the singular and plural units of weight.
enum {
    kEmptyHanded = 950,
    kYouShot,
    POUNDS,
    POUND,
    kCarryOnly,
    kPoundsCarried,
    kWithParty,
    kOnYourOwn,
    kNoRoom,
    kRoomFor,
    kPoundsInWagon,
    kPoundInWagon,
    kYouUsed,
    kBullets,
    kBullet,
    kNoBullets,
    kScarcityWarning
};

// The journal selects a complete message by limiting factor and party size.
enum { kNoMeatParty = 968, kNoMeatAlone, kAllMeatLoaded = 971, kCarryLimitParty = 973, kCarryLimitAlone, kWagonFull, kSomeRoomParty, kSomeRoomAlone };

#endif
