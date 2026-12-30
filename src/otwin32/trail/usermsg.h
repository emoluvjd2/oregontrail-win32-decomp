#ifndef OTWIN_USERMSG_H
#define OTWIN_USERMSG_H

// Canonical layout of the trail-event text runtime at original address
// 0x0043b6a0.  The final flag is at +0x38c (0x0043ba2c), so the complete
// storage range is 0x0043b6a0 through 0x0043ba2f: exactly 0x390 bytes.
enum { maxmessagesize = 400 };

#pragma pack(push, 1)
struct CUserMessage {
    char* entity;                          // +0x000
    char* journalname;                     // +0x004
    char* supply;                          // +0x008
    char* other;                           // +0x00c
    short currentvoice;                    // +0x010
    char delay[10];                        // +0x012, @D
    char pronoun[10];                      // +0x01c
    char capitalpronoun[10];               // +0x026
    char possessive[10];                   // +0x030, @O
    char passive[10];                      // +0x03a, @U
    char lostword[10];                     // +0x044, @L
    char capitallost[10];                  // +0x04e, @M
    char isword[10];                       // +0x058, @A
    char hasword[10];                      // +0x062, @H
    char message2ndPerson[maxmessagesize]; // +0x06c
    char message1stPerson[maxmessagesize]; // +0x1fc
    int EndOfJournal;                      // +0x38c

    CUserMessage();
    void UpdatePronouns(short requested_mode);
    char* FillInMessage(int string_id);
    void SetDelay(short days);
    void SetSupply(char* sup) { supply = sup; }
    void SetEntity(char* ent) { entity = ent; }
    char* GetFinishedMessage(short which) { return which ? message1stPerson : message2ndPerson; }

    static CUserMessage usermessage;
};

#pragma pack(pop)

#endif
