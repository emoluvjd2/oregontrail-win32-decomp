#ifndef OTWIN_TRADE_TRADE_ADJUSTMENT_LIST_H
#define OTWIN_TRADE_TRADE_ADJUSTMENT_LIST_H

#pragma pack(push, 1)

// USERMSG.CPP. Goods occupy slots 0-6, whole dollars slot 7, party members 8-12.
struct CSupplyList {
    short sl[13];

    CSupplyList();
    int SomethingThere();
    short FillInSupplies(const char* note);
    void AddToWagon();
    void TakeFromWagon();

    int CantCarry(short item, short qty);
};
#pragma pack(pop)

#endif
