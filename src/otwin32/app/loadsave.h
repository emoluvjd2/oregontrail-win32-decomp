#ifndef OTWIN_LOADSAVE_H
#define OTWIN_LOADSAVE_H

// LOADSAVE.CPP. The save and export dialogs share the journal length
// and disk space checks.
int LoadGame(void* hwnd);
unsigned int GetLogSize();
int checkdiskspace(char drive, long need);
int SaveGame(void* hwnd);
int ExportLog(void* hwnd);

#endif
