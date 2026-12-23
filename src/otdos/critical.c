/* DOS calls interrupt 24h while the failing I/O request is still active.
   Keep its messages, buffers and drawing code in resident memory. */
#include <dos.h>
#include <stdio.h>
#include <ottext.h>
#include "screen.h"

enum { CRITICAL_ERROR = 0x24, WRITE_PROTECTED = 0, NOT_READY = 2, GENERAL_ERROR = 12 };
enum { IGNORE_REQUEST = 0, RETRY_REQUEST = 1, FAIL_REQUEST = 3 };
enum { RETRY_INTERVAL = 6 };
#define RETRY_DELAY 100000UL

int showDiskErrors = 1;
static int attempts = 0;
static unsigned long delayCount = 0;

static void interrupt (*previousHandler)(void);
int driveNotReady;
static unsigned char device, errorCode, drive;
static unsigned char writing, area, canIgnore, canRetry, canFail, flags;
static char firstLine[60], secondLine[60];

void interrupt DiskError(unsigned bp, unsigned di, unsigned si, unsigned ds,
                         unsigned es, unsigned dx, unsigned cx, unsigned bx,
                         unsigned ax);

int InstallErrorHandler(void)
{
    previousHandler = getvect(CRITICAL_ERROR);
    setvect(CRITICAL_ERROR, DiskError);
    return 0;
}

int RestoreErrorHandler(void)
{
    setvect(CRITICAL_ERROR, previousHandler);
    return 0;
}

/* Borland saves the incoming registers as interrupt parameters.
   Assigning to ax changes the response returned to DOS on IRET. */
void interrupt DiskError(unsigned bp, unsigned di, unsigned si, unsigned ds,
                         unsigned es, unsigned dx, unsigned cx, unsigned bx,
                         unsigned ax)
{
    int error;

    flags = (ax >> 8) & 0xff;
    device = (ax >> 15) & 1;
    errorCode = di & 0xff;
    drive = ax & 0xff;
    writing = flags & 1;
    area = (flags >> 1) & 3;
    canIgnore = flags & 8;
    canRetry = flags & 16;
    canFail = flags & 32;

    /* Give a busy drive four more tries before showing the error. */
    delayCount = 0;
    if (errorCode == GENERAL_ERROR) {
        attempts++;
        attempts = attempts % RETRY_INTERVAL;
        if (attempts != RETRY_INTERVAL - 1) {
            while (delayCount++ < RETRY_DELAY)
                ;
            ax = RETRY_REQUEST;
            return;
        }
    }

    attempts = 0;
    secondLine[0] = 0;
    error = errorCode;
    switch (error) {
    case WRITE_PROTECTED:
        sprintf(firstLine, OT_WRITE_ERROR, 'A' + drive);
        sprintf(secondLine, OT_WRITE_PROTECTED);
        break;
    case NOT_READY:
        driveNotReady = 1;
        if (showDiskErrors)
            sprintf(firstLine, OT_DRIVE_NOT_READY, 'A' + drive);
        else {
            ax = FAIL_REQUEST;
            return;
        }
        break;
    default:
        sprintf(firstLine, OT_DISK_CRITICAL, error);
        break;
    }

    /* Drawing directly avoids loading a dialog from the affected drive. */
    grSetFillStyle(grFSOLID, colors[WHITE], grOPAQUE);
    grSetColor(colors[BLACK]);
    grDrawRect(220, 185, 370, 285, grFILL | grOUTLINE);
    txSetFont(fonts[1]);
    txSetColor(colors[CYAN], colors[WHITE]);
    txPutString(firstLine, 230, 200);
    txPutString(secondLine, 230, 220);
    txPutString(OT_NOT_COMPLETED, 230, 240);
    txPutString(OT_PRESS_KEY, 230, 260);
    while (!kbhit())
        ;
    ax = IGNORE_REQUEST;
}
