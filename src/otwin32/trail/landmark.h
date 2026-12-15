#ifndef OTWIN_LANDMARK_H
#define OTWIN_LANDMARK_H

#include <stddef.h>

const int cStringsPerGroup = 16, TalkersPerLandmark = 3;

// LANDMARK.H. The Win95 resource has a short for each animal frequency.
// The corresponding table in the Win16 resource holds unsigned bytes.
class CLandmark {
public:
    unsigned short landmarkID;
    short landmarktype, costmultiplier, weatherzone;
    short riverdepth, riverwidth, riverdifficulty, hasferry, hasguide;
    short nextlandmark, dist, alt_nextlandmark, alt_dist;
    short animalfreq[12][11];
    unsigned short littlebmp, scenebmps[6], storebmp, talkerbmp[TalkersPerLandmark], midisongres;
    short guidebookpage;

    void InitData(short lmid);
    unsigned int GetSceneID();
    char* JounalEntry();  // Borland public at 5:00fc.
    long GetCost(short item, short qty) const;
    short GetRiverWidth();
    short GetRiverDepth();

    unsigned int GetName(short which);
    short GetRiverDifficulty();
    unsigned int GetTalkerBmpID(short t);
    unsigned int GetTalkerNameID(short t);
    unsigned int GetTalkerTextID(short t);
    unsigned int GetTalkerWaveID(short t);
    short GetLandmarkID();
    short GetLandmarkType();
    short GetZone();
    short GetNextLandmark(short which);
    short GetDistance(short which);
    short FerryAvail();
    short GuideAvail();
    unsigned int GetName();
    unsigned int GetShortName();
    unsigned int GetWaveNameID();
    unsigned short GetLittleBmpID();
    unsigned short GetStoreBmpID();
    short GuideBookPage();

    static CLandmark* landmark;

private:
    static long basecosts[8];
};

typedef char LandmarkLayout[
    sizeof(CLandmark) == 316 && offsetof(CLandmark, animalfreq) == 26 &&
    offsetof(CLandmark, weatherzone) == 6 && offsetof(CLandmark, littlebmp) == 290 &&
    offsetof(CLandmark, scenebmps) == 292 && offsetof(CLandmark, storebmp) == 304 &&
    offsetof(CLandmark, talkerbmp) == 306 && offsetof(CLandmark, guidebookpage) == 314 ? 1 : -1];

inline unsigned int CLandmark::GetName(short which) { return 0xd0 + cStringsPerGroup * which; }
inline unsigned int CLandmark::GetTalkerBmpID(short t) { return talkerbmp[t]; }
inline unsigned int CLandmark::GetTalkerNameID(short t) { return landmarkID * cStringsPerGroup + t * 3 + 0xd2; }
inline unsigned int CLandmark::GetTalkerTextID(short t) { return landmarkID * cStringsPerGroup + t * 3 + 0xd3; }
inline unsigned int CLandmark::GetTalkerWaveID(short t) { return landmarkID * cStringsPerGroup + t * 3 + 0xd4; }
inline short CLandmark::GetLandmarkID() { return landmarkID; }
inline short CLandmark::GetLandmarkType() { return landmarktype; }
inline short CLandmark::GetZone() { return weatherzone; }
inline short CLandmark::GetNextLandmark(short which) {
    return which == 0 ? nextlandmark : alt_nextlandmark;
}
inline short CLandmark::GetDistance(short which) {
    return which == 0 ? dist : alt_dist;
}
inline short CLandmark::FerryAvail() { return hasferry; }
inline short CLandmark::GuideAvail() { return hasguide; }
inline unsigned int CLandmark::GetName() { return 0xd0 + cStringsPerGroup * landmarkID; }
inline unsigned int CLandmark::GetShortName() { return 0xdb + cStringsPerGroup * landmarkID; }
inline unsigned int CLandmark::GetWaveNameID() { return 0xd1 + cStringsPerGroup * landmarkID; }
inline unsigned short CLandmark::GetLittleBmpID() { return littlebmp; }
inline unsigned short CLandmark::GetStoreBmpID() { return storebmp; }
inline short CLandmark::GuideBookPage() { return guidebookpage; }

#endif
