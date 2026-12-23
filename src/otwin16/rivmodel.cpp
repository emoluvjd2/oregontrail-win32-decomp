// Decide the outcome of the crossing and the cost to the party.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include "constant.h"

// Choose the outcome before the river dialog plays the crossing.
// The event message describes any supplies lost or travelers drowned.

#include "usermsg.h"
#include "landmark.h"
#include "rndevent.h"
#include "rivmodel.h"
#include "graves.h"
#include "oregon.h"

int crossinganimation;  // Several outcomes can share an animation.

static int crossingmethod;
static int safetyfactor;
static int delaydays;


// A crossing can change supplies and queue a drowning event.
// The travel window displays the result when the crossing finishes.

// String IDs inferred from the resources. Titles follow the method order.
enum {
    methodTitleOffset = 1001 - ford,
    clothingSets = 903, drownedSuffix = 943,
    tooShallowToFloat = 1034,
    ferryClosed = 1048, ferryOffer, cannotPayFerry,
    guideOffer = 1064, cannotPayGuide, guideWillFord, guideWillFloat,
    campByRiver = 1072
};

// Return the preparation time in days. A refusal reopens the dialog.
// The separate crossing method tells the animation which route to show.
short pascal SetupRiverCrossing(HWND hWnd, short method)
{
    const int ferryfare = 500;  // Cents.
    const int bufsiz = 150;
    signed char msg[bufsiz];
    signed char msg2[bufsiz];
    signed char title[60];
    short guidewage;
    int response;

    safetyfactor = 1;
    crossingmethod = method;
    delaydays = 0;
    LoadString(Main::hInstance, method + methodTitleOffset, title, sizeof title);
    if (landmark->GetLandmarkType() != river)
        return 0;
    switch (method) {
    case ford:
        return 0;

    case caulk:  // Allow one day to caulk. Depth is in tenths of a foot.
        if (landmark->GetRiverDepth() < 15) {
            OTMessageBox(hWnd, usermessage.FillInMessage(tooShallowToFloat), title, MB_OK);
            return -1;
        }
        return 1;

    case ferry:
        if (landmark->GetRiverDepth() < 25) {
            OTMessageBox(hWnd, usermessage.FillInMessage(ferryClosed), title, MB_OK);
            return -1;
        }
        delaydays = random(6) + 1;
        usermessage.SetDelay(delaydays);
        response = OTMessageBox(hWnd, usermessage.FillInMessage(ferryOffer), title, MB_YESNO);
        if (response == IDNO)
            return -1;
        if (usergame->GetMoney() < ferryfare) {
            OTMessageBox(hWnd, usermessage.FillInMessage(cannotPayFerry), title, MB_OK);
            return -1;
        }
        usergame->SetMoney(usergame->GetMoney() - ferryfare);
        return delaydays;

    case guide:  // A guide chooses the method and reduces the risk.
        guidewage = random(2) + 2;
        LoadString(Main::hInstance, clothingSets, msg2, 39);
        wsprintf(msg, "%d %s", guidewage, msg2);
        usermessage.SetSupply(msg);
        if (usergame->GetClothing() < guidewage) {
            OTMessageBox(hWnd, usermessage.FillInMessage(cannotPayGuide), title, MB_OK);
            return -1;
        }
        response = OTMessageBox(hWnd, usermessage.FillInMessage(guideOffer), title, MB_YESNO);
        if (response == IDNO)
            return -1;
        usergame->SetClothing(usergame->GetClothing() - guidewage);
        safetyfactor = 5;
        if (landmark->GetRiverDepth() < 25) {
            crossingmethod = ford;
            response = guideWillFord;
            delaydays = 0;
        } else {
            response = guideWillFloat;
            crossingmethod = caulk;
            delaydays = 1;
        }
        OTMessageBox(hWnd, usermessage.FillInMessage(response), title, MB_OK);
        return delaydays;

    case waitandsee:
        OTMessageBox(hWnd, usermessage.FillInMessage(campByRiver), title, MB_OK);
        return 1;
    default: return 0;
    }
}

// The three crossing methods build a single list of losses. The order
// of the rolls varies by method. LoseSupplies always comes last because
// it applies the whole list and prepares the report for the player.
//
// The death event uses a separate flag for each traveler. A traveler is
// marked dead here, but RNDEVENT displays the death notice later.

// SetDrowningEvent takes the party index, not the supply list index.

// The party occupies the slots after the goods and cash in CSupplyList.
// Subtract the first person slot to get the zero-based party index.
// The leader is at people, followed by the four companions.

// Each supply has a separate chance of being lost. The quantity
// comes from the current wagon load. A zero loss leaves the entry
// empty even if the probability test succeeded.
//
// Add losses of goods to any people and oxen already on the list.
int LoseSupplies(short probability, CSupplyList *slist)
{
    signed char d[10];  // Text following each name in the list of drownings.
    int i;

    LoadString(Main::hInstance, drownedSuffix, d, sizeof d);

    if (random(100) < probability)
        slist->sl[clothes] = random(usergame->GetClothing() + 1);
    if (random(100) < probability)
        slist->sl[bullet] = random(usergame->GetBullets() + 1);
    if (random(100) < probability)
        slist->sl[wheel] = random(usergame->GetWheels() + 1);
    if (random(100) < probability)
        slist->sl[axle] = random(usergame->GetAxles() + 1);
    if (random(100) < probability)
        slist->sl[tongue] = random(usergame->GetTongues() + 1);
    if (random(100) < probability)
        slist->sl[food] = random(usergame->GetTotalFood() + 1);
    slist->TakeFromWagon();
    currentevent.extralines = slist->FillInSupplies(d);
    for (i = people; i < people + peoplemax; ++i) {
        if (slist->sl[i])
            SetDrowningEvent(i - people);
    }
    return slist->SomethingThere();
}

// Risk to the ox team
//
// probability is a percentage for each ox. Each successful roll adds
// exactly one animal to the list. The crossing can cost the whole team,
// including the last ox that a trader would refuse to take.
//
// Count against the original team size throughout the loop.
// LoseSupplies subtracts the accumulated loss after all rolls finish.
//
// The saved game has only one sickness flag for the entire team.
// Clear it on the first loss, even if other animals survive.
// Further losses in the same crossing just clear it again.
// The simulation does not track which animal was sick.
void LoseOxen(short probability, CSupplyList *slist)
{
    int i;

    for (i = 0; i < usergame->GetOxen(); i++)
        if (random(100) < probability) {
            ++slist->sl[ox];
            usergame->SetSickOx(0);
        }
}

// Risk to the party
//
// Each companion has one slot in the loss list. The leader occupies
// the first slot and gets a separate roll only when the rest of the
// party is dead or marked for drowning.
//
// A dead companion still consumes a random number. Removing those rolls
// changes the risk to the leader and every subsequent check for goods.
//
// The flags in slist are provisional. TakeFromWagon clears a flag if
// the corresponding traveler was already dead. Only the remaining
// names appear in the crossing report.

void LosePeople(short probability, CSupplyList *slist)
{
    int i;
    int killTheLeader = 1;

    // Roll for all four companion slots before checking who survived.
    // TakeFromWagon will remove earlier deaths from the loss report.
    for (i = people + 1; i < people + peoplemax; ++i) {
        if (random(100) < probability)
            slist->sl[i] = 1;
    }

    // A single living, unmarked companion protects the leader.
    for (i = people + 1; i < people + peoplemax; ++i) {
        if (usergame->GetHealthCondition(i - people) != dead && slist->sl[i] != 1)
            killTheLeader = 0;
    }

    if (killTheLeader) {
        if (random(100) < probability)
            slist->sl[people] = 1;
    }
}

// The crossing model stores depths in tenths of a foot.
// Both thresholds below apply to the ford. They do not depend on
// the width of the river or how long the party has waited.
//
// A shallow ford depends on the riverbed. At 2.5 feet the wagon
// gets wet and the party spends a day drying out. At 3 feet the
// game starts rolling for losses instead.
enum {
    wetDepth = 25,
    deepFord = 30
};

// These string IDs select both the dialog and journal versions.
const int stuck = 1017;
const int notstuck = 1018;
const int roughcrossing = 1019;
const int tipped = 1020;
const int tippedwithlosses = 1021;
const int gotwet = 1022;
const int sunk = 1023;

short DoFord()
{
    unsigned int outcome = 1016;  // Successful ford.
    short chanceoftrouble;
    CSupplyList *slist = new CSupplyList;

    crossinganimation = fordOK;
    if (landmark->GetRiverDepth() < wetDepth) {
        switch (landmark->GetLandmarkID()) {
        case kansas_river:
            // Below 2.5 feet the riverbed sets the risk. The Kansas is safe.
            break;

        case big_blue_river:
            chanceoftrouble = 40 / safetyfactor;
            if (random(100) < chanceoftrouble) {
                outcome = stuck;
                delaydays = 1;
                crossinganimation = fordStuck;
            } else
                outcome = notstuck;
            break;

        case green_river:
        case snake_river:
            outcome = roughcrossing;
            chanceoftrouble = 16 / safetyfactor;
            if (random(100) < chanceoftrouble) {
                outcome = tipped;
                crossinganimation = fordTip;
                if (LoseSupplies(random(30) + 10, slist))
                    outcome = tippedwithlosses;
            }
        }
    } else {
        if (landmark->GetRiverDepth() < deepFord) {
            outcome = gotwet;
            delaydays = 1;
        } else {
            // In deep water the game rolls separately for each type of loss.
            // Subtract one foot of depth when computing the risk to oxen.
            chanceoftrouble = (landmark->GetRiverDepth() - 10) / safetyfactor;
            LoseOxen(chanceoftrouble, slist);

            // Only the depth beyond 2.5 feet counts against the travelers.
            chanceoftrouble = (landmark->GetRiverDepth() - wetDepth) / safetyfactor;
            LosePeople(chanceoftrouble, slist);

            // Supplies use the full depth. Any loss triggers the sinking animation.
            chanceoftrouble = landmark->GetRiverDepth() / safetyfactor;
            if (LoseSupplies(chanceoftrouble, slist)) {
                outcome = sunk;
                crossinganimation = fordSink;
            }
        }
    }
    delete slist;
    return outcome;
}

// Float a caulked wagon
//
// Setup permits caulking from 1.5 feet, but this second check
// skips all risk until the water reaches 2.5 feet. At that depth
// the first roll tests the difficulty of the crossing.
//
// The second calculation can give a negative percentage in water
// shallower than 3 feet. LosePeople still makes the companion rolls.
// The signed comparison prevents a loss on those rolls.
//
// The wagon tips only if the final list contains a loss.
// The ox team gets no separate roll on this route.
short DoCaulk()
{
    unsigned int outcome = 1032;  // Floated safely across.
    short chanceoftrouble = landmark->GetRiverDifficulty() * 5 / safetyfactor;
    crossinganimation = floatOK;

    CSupplyList *slist = new CSupplyList;
    if (landmark->GetRiverDepth() >= 25) {
        if (random(100) < chanceoftrouble) {
            chanceoftrouble = (landmark->GetRiverDepth() - 30) * 2 / (safetyfactor * 3);
            LosePeople(chanceoftrouble, slist);
            chanceoftrouble = (landmark->GetRiverDifficulty() * 5 + 2) / safetyfactor;
            if (LoseSupplies(chanceoftrouble, slist)) {
                crossinganimation = floatTip;
                outcome = 1033;  // The floating wagon tipped and lost supplies or people.
            }
        }
    }
    delete slist;
    return outcome;
}

// Take the ferry
//
// The fare was paid in SetupRiverCrossing. The ferry trip adds
// no time here. Even a broken ferry leaves delaydays at zero.
// The party can lose travelers and oxen as well as supplies.
//
// The difficulty sets the chance of trouble on the ferry. Losses
// are rolled separately for travelers, oxen and goods, in that order.
// Even a safe crossing uses the random number generator once.
//
// The outcome selects the text. Only a broken ferry changes the
// animation chosen at the start of the crossing.
short DoFerry()
{
    unsigned int outcome = 1051;  // Safe ferry crossing.
    int chanceoftrouble;
    crossinganimation = ferryOK;
    int dif = landmark->GetRiverDifficulty();
    CSupplyList *slist = new CSupplyList;

    if (dif < 5)
        chanceoftrouble = 0;
    else if (dif < 10)
        chanceoftrouble = 5;
    else
        chanceoftrouble = 10;

    if (random(100) < chanceoftrouble) {
        LosePeople(20, slist);
        LoseOxen(50, slist);
        if (LoseSupplies(80, slist)) {
            crossinganimation = ferryBreak;
            outcome = 1052;  // The ferry broke loose.
        } else
            outcome = 1053;  // Trouble on the ferry, but nothing lost.
    }

    delete slist;
    return outcome;
}

// TravelClass::InitRiverCrossing keeps the player's original choice
// for RiverCrossClass. Here we need the method the party will actually
// attempt. A guide chooses a ford or a float from the depth at the time
// of hiring and sets the safety factor for that crossing to five.
//
// Resolve the crossing before starting the animation. A ferry that
// runs into trouble but loses nothing gets the same animation as a safe
// trip, with a different message. At a ford the same picture of a tipped
// wagon can accompany either a list of losses or a narrow escape.
//
// HandleRiverCrossingResults displays the second-person account and adds
// the first-person account to the journal once the animation finishes.
// Both pointers in CurrentEvent refer to buffers owned by CUserMessage.
// Formatting another message would replace their contents.
short pascal DoRiverCrossing(HWND hWnd)
{
    unsigned int response;

    // Setup's waiting time has elapsed. Count only the days lost crossing.
    delaydays = 0;
    currentevent.eventnamestring = crossingmethod + methodTitleOffset;

    // Waiting returns the player to the choice dialog. Only the three
    // methods below should reach this point with an outcome to report.
    switch (crossingmethod) {
    case ford:
        response = DoFord();
        break;
    case caulk:
        response = DoCaulk();
        break;
    case ferry:
        response = DoFerry();
        break;
    default:
        response = 0;
    }
    if (response)
        // Fill both buffers before reading either version.
        usermessage.FillInMessage(response);
    currentevent.summary = usermessage.GetFinishedMessage(secondperson);
    currentevent.logsummary = usermessage.GetFinishedMessage(firstperson);
    return delaydays;  // Travel charges one extra day for a stuck or wet
                       // wagon, even if the party lost no supplies.
}
