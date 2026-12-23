#ifndef OTWIN16_LANDMARK_H
#define OTWIN16_LANDMARK_H

#include "constant.h"

// LANDMARK.H. InitData loads one DLL record by the party's saved route
// index. The record holds the distances to both exits. The game tracks
// the miles still to go separately. String IDs use 16 slots per stop.
//
// Animal frequencies include the column skipped by the hunting screen.
// Snow takes priority over autumn when choosing one of the scene pairs.

// Each stop has two kinds of resources. The DLL supplies the numeric
// record and a group of strings. Images and sounds are looked up only
// when the player requests the corresponding view or conversation.
//
// For example, the first speaker's portrait comes from talkerbmp[0].
// Three adjacent strings give the speaker's name, what to display and
// the filename to play. The other speakers follow in the same order.
//
// GetName can also look up a different place. The route map uses that
// form to label a stop while the current landmark stays loaded.

const int cStringsPerGroup = 16;
const int TalkersPerLandmark = 3;

// These describe the type of stop along the route. For the index of
// an individual place, such as the Kansas River, use CONSTANT.H.
// A river stop may offer a ferry, a guide or neither.
const int scenic = 0;
const int river = 1;
const int fort = 2;

// Offsets within the string group. Each speaker has three adjacent
// entries for their name, the words shown in Talk and the recording.
// The game selects the speaker's bitmap separately by its resource ID.
// The short name occupies the next slot after the third speaker.
const int landmarkname = 0;
const int wavefilename = 1;
const int spkr1name = 2;
const int spkr1text = 3;
const int spkr1wavefile = 4;
const int spkr2name = 5;
const int spkr2text = 6;
const int spkr2wavefile = 7;
const int spkr3name = 8;
const int spkr3text = 9;
const int spkr3wavefile = 10;
const int shortname = 11;

// InitData looks up type 500, resource 1200 + landmarkID, in OREGONSP.DLL.
// The 18 resources occupy a sector each. Only the first 184 bytes are
// copied into the object. Offsets below are in bytes from its start.
//
//   0   Landmark ID, type, store price multiplier and weather zone
//   8   River measurements, difficulty and available assistance
//  18   Two pairs of destination and distance
//  26   Twelve rows of eleven one-byte animal frequencies
// 158   Map symbol, six scenes, store and three speaker portraits
// 180   Music resource and Guide Book page
//
// USERGAME.CPP supplies one table of base prices for the entire route.
// GetCost applies the local percentage to the price of one item and
// drops any fraction of a cent before multiplying by the quantity.
// The dollar slot bypasses this calculation so cash keeps its face value.
class CLandmark {
    unsigned int landmarkID;
    short landmarktype, costmultiplier, weatherzone;
    short riverdepth, riverwidth, riverdifficulty, hasferry, hasguide;
    short nextlandmark, dist, alt_nextlandmark, alt_dist;
    unsigned char animalfreq[months][animal_types];
    unsigned int littlebmp, scenebmps[6], storebmp, talkerbmp[TalkersPerLandmark], midisongres;
    short guidebookpage;

public:
    short GetLandmarkID();
    short GetLandmarkType();
    unsigned int GetName();
    unsigned int GetName(short which);
    short GetZone();
    short GetDistance(short which);
    short GetNextLandmark(short which);
    inline long GetCost(short item, short qty);
    inline unsigned char *GetAnimalFreq();
    void InitData(short lmid);
    unsigned int GetSceneID();
    unsigned int GetLittleBmpID();
    unsigned int GetWaveNameID();
    inline unsigned int GetMidiID();  // Declared in the CD class record only.
    unsigned int GetTalkerBmpID(short t);
    unsigned int GetTalkerTextID(short t);
    unsigned int GetTalkerNameID(short t);
    unsigned int GetTalkerWaveID(short t);
    unsigned int GetStoreBmpID();
    unsigned int GetShortName();
    inline short GetRiverDepth();
    inline short GetRiverWidth();
    inline short GetRiverDifficulty();
    short FerryAvail();
    short GuideAvail();
    short GuideBookPage();
    signed char *JounalEntry();  // Spelling in the Borland public.
};

// CLandmark occupies 184 bytes in the Win16 build.

// Most of these accessors read the landmark record alone. Three groups
// of calculations also use information that changes during the journey.
//
//   GetCost                 Base prices for each supply
//   GetAnimalFreq           Current month of the simulation
//   River measurements      Current value of the rain counter
//
// Only the modules that have declared the relevant data can see the
// corresponding inline definitions. The class layout stays the same
// for the map, store, hunt and river dialogs.
//
// A landmark ID names a place. The type selects what can happen there.

// The route index selects the stop. A scenic stop has no crossing or store.
inline short CLandmark::GetLandmarkID()
{
    return landmarkID;
}

// The type is shared by all forts and by all river crossings.
inline short CLandmark::GetLandmarkType()
{
    return landmarktype;
}

// Cash keeps its face value at every stop. Only supplies use the
// local price multiplier, expressed as a percentage of the base price.
inline long CLandmark::GetCost(short item, short qty)
{
    if (item == dollar)
        return (long)qty * dollarcost;
    return qty * (basecosts[item] * costmultiplier / 100);
}

inline short CLandmark::GetZone()
{
    return weatherzone;
}

// Mileage from the current stop to the selected destination.
inline short CLandmark::GetDistance(short which)
{
    if (which == 0)
        return dist;
    else
        return alt_dist;
}

// The alternate trail uses the second destination in the same record.
inline short CLandmark::GetNextLandmark(short which)
{
    if (which == 0)
        return nextlandmark;
    else
        return alt_nextlandmark;
}

// Resource IDs refer to DLL strings. The caller loads the text.
inline unsigned int CLandmark::GetName()
{
    return 0xd0 + cStringsPerGroup * landmarkID + landmarkname;
}

// The map can label another stop without loading that landmark.
inline unsigned int CLandmark::GetName(short which)
{
    return 0xd0 + cStringsPerGroup * which + landmarkname;
}

// The recording of the name has its own entry in each string group.
inline unsigned int CLandmark::GetWaveNameID()
{
    return 0xd0 + cStringsPerGroup * landmarkID + wavefilename;
}

// Hunting looks up one frequency per animal type.
// These weights vary with the month of the journey. The returned
// pointer addresses the whole row used to populate the hunting screen.
// The month in CSimTime already starts at zero, so January uses
// the first row of the table.
inline unsigned char *CLandmark::GetAnimalFreq()
{
    return animalfreq[usergame->SimTime.GetMonth()];
}

inline unsigned int CLandmark::GetTalkerBmpID(short t)
{
    return talkerbmp[t];
}

// Each speaker owns three consecutive strings in the group.
inline unsigned int CLandmark::GetTalkerTextID(short t)
{
    return landmarkID * cStringsPerGroup + t * 3 + 0xd0 + spkr1text;
}

inline unsigned int CLandmark::GetTalkerNameID(short t)
{
    return landmarkID * cStringsPerGroup + t * 3 + 0xd0 + spkr1name;
}

inline unsigned int CLandmark::GetTalkerWaveID(short t)
{
    return landmarkID * cStringsPerGroup + t * 3 + 0xd0 + spkr1wavefile;
}

inline unsigned int CLandmark::GetLittleBmpID()
{
    return littlebmp;
}

// The store picture is independent of the six outdoor scenes.
inline unsigned int CLandmark::GetStoreBmpID()
{
    return storebmp;
}

inline unsigned int CLandmark::GetShortName()
{
    return 0xd0 + cStringsPerGroup * landmarkID + shortname;
}

// Depth is measured in tenths of a foot. Width is measured in feet.
inline short CLandmark::GetRiverDepth()
{
    return riverdepth * 10 + usergame->GetAccumrain() * 2 / 10;
}

// Each adjustment truncates separately in integer arithmetic.
inline short CLandmark::GetRiverWidth()
{
    return riverwidth + usergame->GetAccumrain() * 15 / 100;
}

// The crossing model adds a point for each full hundred units of rain.
inline short CLandmark::GetRiverDifficulty()
{
    return riverdifficulty + usergame->GetAccumrain() / 100;
}

// A crossing may offer a ferry, a guide, both or neither.
inline short CLandmark::FerryAvail()
{
    return hasferry;
}

// Guide service and ferry service are separate flags.
inline short CLandmark::GuideAvail()
{
    return hasguide;
}

inline short CLandmark::GuideBookPage()
{
    return guidebookpage;
}

// The store, travel window and hunt share the record loaded in LANDMARK.CPP.
extern CLandmark *landmark;

#endif
