#ifndef OTWIN_LANDMARK_H
#define OTWIN_LANDMARK_H

const int cStringsPerGroup = 16, TalkersPerLandmark = 3;

// Within the string group for each landmark the speaker records are
// consecutive triplets. The shorter status label follows the third one.
const int kLandmarkStrings = 208;
const int landmarkname = 0;
const int wavefilename = 1;
const int spkr1name = 2;
const int spkr1text = 3;
const int spkr1wavefile = 4;
const int kStringsPerSpeaker = 3;
const int shortname = spkr1name + TalkersPerLandmark * kStringsPerSpeaker;
const int kMonthsInYear = 12;
const int kAnimalTypes = 11;
const int kLandmarkScenes = 6;

// LANDMARK.H. The Win95 resource has a short for each animal frequency.
// The corresponding table in the Win16 resource holds unsigned bytes.
class CLandmark {
public:
    unsigned short landmarkID;
    short landmarktype, costmultiplier, weatherzone;
    short riverdepth, riverwidth, riverdifficulty, hasferry, hasguide;
    short nextlandmark, dist, alt_nextlandmark, alt_dist;
    short animalfreq[kMonthsInYear][kAnimalTypes];
    unsigned short littlebmp, scenebmps[kLandmarkScenes], storebmp, talkerbmp[TalkersPerLandmark], midisongres;
    short guidebookpage;

    void InitData(short lmid);
    unsigned int GetSceneID();
    char* JounalEntry(); // Borland public at 5:00fc.
    long GetCost(short item, short qty) const;
    short GetRiverWidth();
    short GetRiverDepth();

    unsigned int GetName(short which);
    short GetRiverDifficulty();
    unsigned int GetTalkerBmpID(short t);
    unsigned int GetTalkerNameID(int t);
    unsigned int GetTalkerTextID(int t);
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

// Each stop has a group of sixteen strings. Slots 0 and 1 give the
// place name and recording. Three speakers get three strings apiece,
// followed by the short name in slot 11.

inline unsigned int CLandmark::GetName(short which)
{
    const int firstString = kLandmarkStrings + landmarkname;
    const int group = cStringsPerGroup * which;
    return firstString + group;
}
inline unsigned int CLandmark::GetTalkerBmpID(short t)
{
    return talkerbmp[t];
}
inline unsigned int CLandmark::GetTalkerNameID(int t)
{
    const int firstSpeaker = kLandmarkStrings + spkr1name;
    return landmarkID * cStringsPerGroup + t * kStringsPerSpeaker + firstSpeaker;
}
inline unsigned int CLandmark::GetTalkerTextID(int t)
{
    const int firstSpeaker = kLandmarkStrings + spkr1text;
    return landmarkID * cStringsPerGroup + t * kStringsPerSpeaker + firstSpeaker;
}
inline unsigned int CLandmark::GetTalkerWaveID(short t)
{
    const int firstSpeaker = kLandmarkStrings + spkr1wavefile;
    return landmarkID * cStringsPerGroup + t * kStringsPerSpeaker + firstSpeaker;
}
inline short CLandmark::GetLandmarkID()
{
    return landmarkID;
}
inline short CLandmark::GetLandmarkType()
{
    return landmarktype;
}
inline short CLandmark::GetZone()
{
    return weatherzone;
}
inline short CLandmark::GetNextLandmark(short which)
{
    return which == 0 ? nextlandmark : alt_nextlandmark;
}
inline short CLandmark::GetDistance(short which)
{
    return which == 0 ? dist : alt_dist;
}
inline short CLandmark::FerryAvail()
{
    return hasferry;
}
inline short CLandmark::GuideAvail()
{
    return hasguide;
}
inline unsigned int CLandmark::GetName()
{
    return kLandmarkStrings + landmarkname + cStringsPerGroup * landmarkID;
}
inline unsigned int CLandmark::GetShortName()
{
    const int firstString = kLandmarkStrings + shortname;
    return firstString + cStringsPerGroup * landmarkID;
}
inline unsigned int CLandmark::GetWaveNameID()
{
    const int firstString = kLandmarkStrings + wavefilename;
    return firstString + cStringsPerGroup * landmarkID;
}
inline unsigned short CLandmark::GetLittleBmpID()
{
    return littlebmp;
}
inline unsigned short CLandmark::GetStoreBmpID()
{
    return storebmp;
}
inline short CLandmark::GuideBookPage()
{
    return guidebookpage;
}

#endif
