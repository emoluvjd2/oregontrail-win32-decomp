#ifndef OTWIN_HUNT_OUTCOME_H
#define OTWIN_HUNT_OUTCOME_H

// The hunt supplies the first two fields. The parent computes the two
// carrying limits while handling the synchronous result message.
struct HuntResultsInfo {
    unsigned int bulletsUsed;
    unsigned int poundsShot;
    unsigned int poundsCarriedBack;
    unsigned int poundsAccumulated;
};

#endif
