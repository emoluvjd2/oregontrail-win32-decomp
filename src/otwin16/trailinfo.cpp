#include "module.h"
// TRVDLG.CPP. Party, conversation, graves and river information.
#include "gamevars.h"
#include "landmark.h"
#include "graves.h"
#include <string.h>

OTWIN_MODULE_INLINE unsigned int CUserGame::GetOccupationName() { return 0xa0 + Occupation; }

OTWIN_MODULE_INLINE unsigned int CUserGame::GetHealthWord(short person)
{
    if (healthcondition[person])
        return 0xc0 + healthcondition[person];
    return 0xb0 + GetGroupHealthID();
}

OTWIN_MODULE_INLINE short CUserGame::GetPace() { return Pace; }

// Each landmark has a group of strings, starting with its name.
OTWIN_MODULE_INLINE unsigned int CLandmark::GetTalkerBmpID(short t) { return talkerbmp[t]; }

OTWIN_MODULE_INLINE unsigned int CLandmark::GetTalkerNameID(short t)
{
    return landmarkID * cStringsPerGroup + t * 3 + 0xd0 + spkr1name;
}

OTWIN_MODULE_INLINE unsigned int CLandmark::GetTalkerTextID(short t)
{
    return landmarkID * cStringsPerGroup + t * 3 + 0xd0 + spkr1text;
}

OTWIN_MODULE_INLINE unsigned int CLandmark::GetTalkerWaveID(short t)
{
    return landmarkID * cStringsPerGroup + t * 3 + 0xd0 + spkr1wavefile;
}

OTWIN_MODULE_INLINE void CGrave::GetName(signed char *buf) { strcpy(buf, name); }
OTWIN_MODULE_INLINE void CGrave::GetEpitaph(signed char *buf) { strcpy(buf, epitaph); }

// Depth is in tenths of a foot.
OTWIN_MODULE_INLINE short CLandmark::GetRiverWidth()
{
    return riverwidth + Game::usergame->GetAccumrain() * 15 / 100;
}

OTWIN_MODULE_INLINE short CLandmark::GetRiverDepth()
{
    return riverdepth * 10 + Game::usergame->GetAccumrain() * 2 / 10;
}

OTWIN_MODULE_INLINE unsigned int CUserGame::GetGroupHealthID() { return GroupHealth / 35; }
