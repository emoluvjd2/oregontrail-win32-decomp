#ifndef OTWIN_OREGON_H
#define OTWIN_OREGON_H

// Names from the CD's OREGON.RC. Values are verified against the compiled
// resources by tools/otmatch/recover_rc.py. Included headers are unavailable.

#define IDM_NEWGAME              100
#define IDM_LOADGAME             101
#define IDM_SAVEGAME             102
#define IDM_SAVELOG              103
#define IDM_CLOSE                104
#define IDM_EXIT                 105

#define IDM_UNDO                 110
#define IDM_CUT                  111
#define IDM_COPY                 112
#define IDM_PASTE                113
#define IDM_DELETE               114

#define IDM_INTRODUCTION         120
#define IDM_MUSIC                121
#define IDM_SOUND                122
#define IDM_CLEARLIST            123
#define IDM_SIMULATION           124
#define IDM_HUNT                 125

#define IDM_HLPCONTENTS          130
#define IDM_HLPSEARCH            131
#define IDM_HLPHELP              132
#define IDM_ABOUT                133

#define DLG_ABOUT                200
#define DLG_SIMSPEED             201
#define DLG_HUNTTIME             202
#define DLG_INTRODUCTION         203
#define DLG_CHECK_SAVE_GAME      204
#define DLG_LEGENDS              210
#define DLG_HUNT                 217
#define DLG_RAFT                 218
#define DLG_HUNT_RESULTS         230
#define DLG_OT_OK_MSGBOX         260
#define DLG_OT_YESNO_MSGBOX      261

#define BTN_OK                   300
#define BTN_CANCEL               301
#define BTN_ORIGINAL             303
#define BTN_REMOVE               304
#define BTN_YES                  308
#define BTN_NO                   309

#define RBTN_SIMSPEED_8          350
#define RBTN_SIMSPEED_4          351
#define RBTN_SIMSPEED_2          352
#define RBTN_HUNTTIME_120        354
#define RBTN_HUNTTIME_60         355
#define RBTN_HUNTTIME_40         356
#define RBTN_HUNTTIME_20         357
#define SIMSPEED_HEAD            401
#define HUNTTIME_HEAD            402

#define HUNT_MOVE_ID             2304
#define HUNT_STOP_ID             2305

// The two editions register the main window with different icons.
#define OTCD_ICON                1000
#define OTWIN_ICON               1001

#define FRAME1                   3000
#define FRAME2                   3001
#define FRAME3                   3002
#define FRAME4                   3003
#define SPLASH                   3004

#define BMP_SPLASH               10000
#define BMP_FRAMEH_TOP           10130
#define BMP_FRAMEV               10131
#define BMP_FRAMEH_BOTTOM        10135

#endif
