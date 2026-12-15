#include "module.h"
// HUNTING.CPP. Animal frequencies, sprite timing and results.
#include "hunting.h"
#include "gamevars.h"
#include "landmark.h"

OTWIN_MODULE_INLINE unsigned char *CLandmark::GetAnimalFreq()
{
    return animalfreq[Game::usergame->SimTime.GetMonth()];
}

OTWIN_MODULE_INLINE short CUserGame::GetLastHunt() { return LastHunt; }
OTWIN_MODULE_INLINE int AnimationObject::GetDepth() { return depth; }
OTWIN_MODULE_INLINE unsigned int AnimationObject::GetDirection() { return direction; }
OTWIN_MODULE_INLINE unsigned int AnimationObject::GetId() { return id; }
OTWIN_MODULE_INLINE unsigned long AnimationObject::GetLastTimeDrawn() { return last_time_drawn; }

// The timer stores a long, but the interface returns a 16-bit interval.
OTWIN_MODULE_INLINE unsigned int AnimationObject::GetTicDelta() { return (unsigned int)tic_delta; }

OTWIN_MODULE_INLINE void AnimationObject::SetLastTimeDrawn(unsigned long time) { last_time_drawn = time; }
OTWIN_MODULE_INLINE unsigned int AnimationObject::GetTransparentColor() { return transparent_color; }
OTWIN_MODULE_INLINE unsigned int Hunt::GetBulletsUsed() { return bullets_used; }
OTWIN_MODULE_INLINE unsigned int Hunt::GetPoundsShot() { return food_shot; }
