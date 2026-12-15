#ifndef OTWIN_TRDMODEL_H
#define OTWIN_TRDMODEL_H

int __stdcall SetupTrade(short item, short qty);
unsigned int __stdcall GetTraderBMP();
char* __stdcall GetTraderText();
void __stdcall DoTrade();

#endif
