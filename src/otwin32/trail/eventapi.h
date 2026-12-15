#ifndef OTWIN_EVENTAPI_H
#define OTWIN_EVENTAPI_H

#include <windows.h>

void SetEvent(short e);
void ClearEvent(short e);
void SetWellEvent(short v);
void SetDrowningEvent(short v);
void DaysEvents();
int GenerateRandomEvents(HWND hwnd, unsigned int time);

#endif
