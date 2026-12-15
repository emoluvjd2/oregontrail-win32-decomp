#ifndef OTWIN16_TRADE_H
#define OTWIN16_TRADE_H
#include "otctrl.h"
struct TradeDlgInfo {
    DIBObj okUp, okDown, cancelUp, cancelDown;
    int *tradeDone;
};
typedef char TradeDlgInfoSize[sizeof(TradeDlgInfo) == 116 ? 1 : -1];

int HandleTrade(HWND hDlg, short *itemSelected, short *qty);
void InitTradeDlg(HWND hDlg, int *tradeDone);

struct TradeDudeDlgInfo {
    DIBObj balloon, figure;
    int *tradeDone;
    DIBObj yesUp, yesDown, noUp, noDown, okUp, okDown;
};
typedef char TradeDudeDlgSize[sizeof(TradeDudeDlgInfo) == 228 ? 1 : -1];

unsigned int pascal GetTraderBMP();
signed char *pascal GetTraderText();
void pascal DoTrade();
#endif
