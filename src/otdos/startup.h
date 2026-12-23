#ifndef STARTUP_H
#define STARTUP_H

#include "sound.h"

/* The resident program saves these before changing directories. */
extern int originalDrive;
extern char originalDirectory[];
/* The drive chooser handles a drive-not-ready response itself. */
extern int showDiskErrors;
extern int driveNotReady;
extern void *xmsBuffer;
extern void *musicDriver, *instrumentBank;
#if defined(CD) || defined(DEMO)
extern char SaveDirectory[128];
#endif

int LoadMusicDriver(char *name);
int ReadSettings(struct Settings *options);
#if defined(CD) || defined(DEMO)
int WindowsActive(void);
#endif
void Shutdown(void);
void Startup(int force16, int noSound);

#endif
