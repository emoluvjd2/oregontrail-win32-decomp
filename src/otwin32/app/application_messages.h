#ifndef OTWIN_APPLICATION_MESSAGES_H
#define OTWIN_APPLICATION_MESSAGES_H

// Private window messages shared by the main window and its dialogs.
// Some senders declare the Windows calls directly and do not include windows.h.
#define OTM_PAUSE                 0x0464
#define OTM_PAUSE_AUDIO           0x0465
#define OTM_MENU_CLOSE            0x0466
#define OTM_RESTART_TIMER         0x0467
#define OTM_SOUND_OFF             0x0469
#define OTM_RESUME                0x046a
#define OTM_CLOSE_AUDIO           0x046b
#define OTM_SIM_SPEED             0x046c
#define OTM_SHOW_TITLE            0x046d
#define OTM_NEW_JOURNEY           0x046e
#define OTM_CHOOSE_PARTY          0x046f
#define OTM_CHOOSE_START_DATE     0x0470
#define OTM_SHOW_STORE            0x0471
#define OTM_SHOW_TRAIL            0x0472

// The main window posts the start message again to the new dialog.
// Hunt sends its result pointer in lParam and frees it after the parent returns.
#define OTM_START_HUNT            0x0473
#define OTM_HUNT_RESULTS          0x0474
#define OTM_START_RAFTING         0x0475
#define OTM_RAFTING_FINISHED      0x0476
#define OTM_TRAIL_EVENT           0x0477

// Journal focus passes the low word of the edit window handle in wParam.
#define OTM_JOURNAL_SETFOCUS      0x0478
#define OTM_JOURNAL_KILLFOCUS     0x0479

#define OTM_ARRIVE_IN_VALLEY      0x047b
#define OTM_SHOW_VALLEY_SUMMARY   0x047c
#define OTM_SHOW_DEATH            0x047d
#define OTM_REFRESH_STATUS        0x047e

// Sent synchronously after saving the List of Legends.
#define OTM_REFRESH_LEGENDS       0x047f

#endif
