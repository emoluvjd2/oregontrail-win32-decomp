// GRAVES.H. A party that dies on the trail can leave a marker for
// another party to find on a later journey.

#ifndef OTWIN16_GRAVES_H
#define OTWIN16_GRAVES_H

#include "usergame.h"

// The death dialog asks for the inscription. It uses the leader's
// name from party slot zero and replaces line breaks with spaces.
// SaveGrave writes those strings to GraveName and Epitaph. When the
// next party finds the marker, the event dialog adds "Here lies"
// above the name and leaves a blank line before the inscription.

// Both field lengths include the terminating zero. The name uses
// the same limit as the saved party record. The edit control accepts
// at most 44 characters so the inscription fits in the Epitaph field.
const int maxepitaph = 45;

// Each "Zone n" section of the INI file holds one grave. Saving a new
// marker in that zone replaces the previous name, epitaph and location.
// LoadGrave reads the section when the party enters a different zone.
// A zone of -1 forces the first lookup.

// A pair of landmarks identifies the route segment. The grave's
// position counts miles remaining to the next landmark. GraveToday
// tests whether the day's travel passes that position on this route.
// The GraveSites setting can suppress the encounter without erasing
// the saved marker.
class CGrave {
    short zone;
    short lastlandmark, nextlandmark;
    short milestonext;
    signed char name[namelength];
    signed char epitaph[maxepitaph];

public:
    CGrave();
    int GraveSetting();
    int GraveToday();
    void LoadGrave();
    void SaveGrave(signed char *p_epitaph);

    // CGraveSite marks the grave after reporting it. Loading another
    // zone clears this flag. The profile never stores it.
    int seen;

    void GetEpitaph(signed char *buf);
    void GetName(signed char *buf);
};
// CGrave occupies 70 bytes in the Win16 build.


#include <string.h>
// The event dialog copies both strings before showing the marker.
inline void CGrave::GetEpitaph(signed char *buf)
{
    strcpy(buf, epitaph);
}

inline void CGrave::GetName(signed char *buf)
{
    strcpy(buf, name);
}

// The death dialog saves a marker for a later party to find.
extern CGrave *grave;

#endif
