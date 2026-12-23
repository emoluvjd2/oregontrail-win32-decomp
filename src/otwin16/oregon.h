// OREGON.H. Win16 window handles and coordinates occupy one word each.
#ifndef OTWIN16_OREGON_H
#define OTWIN16_OREGON_H

#include <windows.h>
#include <mmsystem.h>

// OREGON.RC supplies the menu and control IDs below. Callback names
// and parameter types follow the Win16 symbols and their callers.

// The Win16 CD also contains two icon groups.
#define OTCD_ICON            1000
#define OTWIN_ICON           1001

// Palette entries used by Windows controls and the travel display.
// Sky and ground each have a reserved slot so a change in the weather
// can recolor the entire view without redrawing its background bitmap.
const int clr_background = 87;
const int clr_edge = 133;
const int clr_shadow = 136;
const int clr_lighted = 131;
const int clr_sky = 226;
const int clr_ground = 227;
const int clr_redline = 41;

// Water and fire rotate contiguous ranges of entries.
const int clr_water_cycle = 113;
const int num_water_colors = 8;
const int clr_fire_cycle = 186;
const int num_fire_colors = 6;

// COLORREF stores red in the low byte, then green and blue.
const unsigned long cr_green_grass = 0x00fa3aUL;
const unsigned long cr_brown_grass = 0x00aadcUL;
const unsigned long cr_snow = 0xfffcfcUL;
const unsigned long cr_blue_sky = 0xfad763UL;
const unsigned long cr_gray_sky = 0xc8c8c8UL;
const unsigned long cr_night_sky = 0x020202UL;
const unsigned long cr_clear_night_sky1 = 0xfc6464UL;
const unsigned long cr_clear_night_sky2 = 0xc83232UL;
const unsigned long cr_clear_night_sky3 = 0xc80202UL;

// Frame and playable area in screen pixels.
const int ot_gamearea_height = 420;
const int ot_gamearea_width = 620;
const int ot_frame_width = 10;

const int occupationmax = 8;
const int numsupplies = 7;

#ifndef MMNOMCI
extern tagMCI_WAVE_OPEN_PARMS mci_open;
#endif

// Wave audio commands. MIDI calls are declared separately in MIDI.H.
void CloseMCI();
void OpenMCI(HWND hWnd, signed char *fileName);
void PlayMCI();
void StopMCI();

// The main window owns the settings, hunt results and save prompt.
int far pascal CheckGameSaveDlgProc(HWND, unsigned short, unsigned short, long);
int far pascal HuntResultsDlgProc(HWND, unsigned short, unsigned short, long);
int far pascal HuntTimeDlgProc(HWND, unsigned short, unsigned short, long);
int far pascal SimSpeedDlgProc(HWND, unsigned short, unsigned short, long);
long far pascal WndProc(HWND, unsigned int, unsigned int, long);
int far pascal LegendDlgProc(HWND, unsigned short, unsigned short, long);

// Menu commands in the File, Edit, Game and Help menus.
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

// Dialog templates and the controls reused by their callbacks.
#define DLG_SIMSPEED             201
#define DLG_HUNTTIME             202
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

// The frame descriptors select the bitmaps used around the play area.
#define FRAME1                   3000
#define FRAME2                   3001
#define FRAME3                   3002
#define FRAME4                   3003
#define SPLASH                   3004

#define BMP_SPLASH               10000
#define BMP_FRAMEH_TOP           10130
#define BMP_FRAMEV               10131
#define BMP_FRAMEH_BOTTOM        10135
// Private window messages shared by the main window and its dialogs.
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

// Sent synchronously after saving the List of Legends.
#define OTM_REFRESH_LEGENDS       0x047f

// Dialog entry points. Win16 passes the command in wParam and the
// notification code in the high word of lParam. Hunt uses unsigned int
// for its two message words. The other callbacks use unsigned short.

// Opening screens and party selection.
int far pascal IntroDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam);
int far pascal TitleDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam);
int far pascal WelcomeDlgProc(HWND hDlg, unsigned short iMsg,
                              unsigned short wParam, long lParam);
int far pascal WhoAmIDlgProc(HWND hDlg, unsigned short iMsg,
                             unsigned short wParam, long lParam);
int far pascal WhoAmIExplainDlgProc(HWND hDlg, unsigned short iMsg,
                                    unsigned short wParam, long lParam);
int far pascal StartDateDlgProc(HWND hDlg, unsigned short iMsg,
                                unsigned short wParam, long lParam);

// Supplies and trail decisions.
int far pascal StoreDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam);
int far pascal StoreExplainDlgProc(HWND hDlg, unsigned short iMsg,
                                   unsigned short wParam, long lParam);
int far pascal TravelDlgProc(HWND hDlg, unsigned short iMsg,
                             unsigned short wParam, long lParam);
int far pascal ChangePaceDlgProc(HWND hDlg, unsigned short iMsg,
                                 unsigned short wParam, long lParam);
int far pascal ChangeRationsDlgProc(HWND hDlg, unsigned short iMsg,
                                    unsigned short wParam, long lParam);
int far pascal ChooseRouteDlgProc(HWND hDlg, unsigned short iMsg,
                                  unsigned short wParam, long lParam);
int far pascal DropDlgProc(HWND hDlg, unsigned short iMsg,
                           unsigned short wParam, long lParam);
int far pascal EventDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam);
int far pascal PartyStatusDlgProc(HWND hDlg, unsigned short iMsg,
                                  unsigned short wParam, long lParam);
int far pascal RestDlgProc(HWND hDlg, unsigned short iMsg,
                           unsigned short wParam, long lParam);
int far pascal TradeDlgProc(HWND hDlg, unsigned short iMsg,
                            unsigned short wParam, long lParam);
int far pascal TradeDudeDlgProc(HWND hDlg, unsigned short iMsg,
                                unsigned short wParam, long lParam);

// Guide book and river crossing.
int far pascal GuideDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);
int far pascal GuideIndexDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);
int far pascal RiverMethodDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);
int far pascal RiverMethodExpDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);
int far pascal TalkDlgProc(HWND hDlg, unsigned short iMsg,
                           unsigned short wParam, long lParam);
int far pascal RaftDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);

// Hunting and trip results.
int far pascal HuntDlgProc(HWND hDlg, unsigned int iMessage, unsigned int wParam, long lParam);
int far pascal WillVallDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);
int far pascal DeathDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);
int far pascal EpitaphDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);
int far pascal ScoreDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);
int far pascal AboutDlgProc(HWND hDlg, unsigned short iMsg, unsigned short wParam, long lParam);

// GENDLG.CPP. Keep dialog positions in screen coordinates and convert
// resource dimensions to client pixels when placing the controls.
void FilterChars(HWND hDlg, unsigned int itemID);
int GetLastDlgLoc(signed char *dlgName, tagRECT *rect);
void MapDlgControl(HWND hParent, int childID, int dlgXUnit, int dlgYUnit);
void MapDlg(HWND hParent, HWND hDlg, int dlgXUnit, int dlgYUnit);
void SaveLastDlgLoc(signed char *dlgName, tagRECT *rect);
void SetDlgControl(HWND hParent, int childID, int xcoord, int ycoord);
int ShowModalDialog(unsigned int hInstance, HWND hDlg,
                    DLGPROC dlgProc, unsigned int dlgTemplate, long lParam);
int OTMessageBox(HWND theWindow, const signed char *lpszText,
                 const signed char *lpszTitle, unsigned int fuStyle);

class Main {
public:
    // The frame loads oregonsp.dll for supplemental resources.
    static HINSTANCE hInstance, hSuppInst, hPrevInstance;
    static HACCEL hAccelerators;  // Also used in the hunt and raft loops.
    static int nCmdShow;

    static HPALETTE hPal;
    static HBRUSH hBackBrush, hEditBrush;  // Dialog and edit backgrounds.
    // MessageLoop checks each modeless window before dispatching a key.
    static HWND hNonModalDlg, hNonModalChild1, hNonModalChild2;
    static HFONT hFont, hSmallFont;
    static signed char *iniFileName;
    static int simSpeed;
    static unsigned long huntTime;
    static int soundOn, musicOn;
    static int enableLegends, enableEpitaphs;
    static int newGameData, newLogData;
    static int working, cdROMversion;
    static int MessageLoop();
};

// The map uses the display depth chosen when the main window opens.
extern int video_256;

// Wave and MIDI commands can finish after the window procedure returns.
// The raft and travel windows check these flags before starting a sound.
extern int mci_playing, midi_playing;

#ifndef MMNOMCI
// The main window owns the command blocks for both devices.
// The two devices can be open at the same time.
extern tagMCI_GENERIC_PARMS mci_gen, midi_gen;
extern tagMCI_PLAY_PARMS mci_play, midi_play;
extern tagMCI_STATUS_PARMS mci_status, midi_status;
#endif

// WndProc gets the object pointer from the WM_CREATE message.
// It stores the pointer in the extra bytes of the new window
// and forwards the message to the object's LocalWndProc.
//
// Messages that arrive before creation go to DefWindowProc.
class Window {
protected:
    HWND hWnd;  // WndProc associates the object with its window at WM_CREATE.

public:
    inline HWND GetHandle();

    // ShowWindow returns the previous visibility of this window.
    int Show(int nCmdShow) { return ShowWindow(hWnd, nCmdShow); }

    // Update lets Windows process a pending repaint before the next
    // turn through the message loop.
    inline void Update();
    virtual long LocalWndProc(unsigned int iMessage, unsigned int wParam, long lParam) = 0;
};
// Window occupies 4 bytes in the Win16 build.

// Window coordinates may be negative when a dialog is partly off screen.
// Center dialogs by halving the signed extent before adding the origin.
inline int CenterY(tagRECT &rect)
{
    return rect.top + (rect.bottom - rect.top) / 2;
}

inline int CenterX(tagRECT &rect)
{
    return rect.left + (rect.right - rect.left) / 2;
}

inline int Height(tagRECT &rect)
{
    return rect.bottom - rect.top;
}

inline int Width(tagRECT &rect)
{
    return rect.right - rect.left;
}


// Store resource numbers follow the Win16 dialogs. The column names
// are inferred. Add the supply index to the first control of each column.
#define DLG_STORE_INFO           224
#define BTN_EXPLAIN              305
#define BTN_BUY                  313
#define STORE_TITLE             1500
#define STORE_HEADING           1520
#define STORE_INVENTORY         1530
#define STORE_QUANTITY          1540
#define STORE_ITEM_NAME         1550
#define STORE_UNIT_PRICE        1560
#define STORE_ITEM_TOTAL        1570
#define STORE_TOTAL_LABEL       1580
#define STORE_TOTAL             1581
#define STORE_CASH_LABEL        1582
#define STORE_CASH              1583
#define STORE_TEXT1             1600
#define STORE_TEXT2             1601
#define STORE_TEXT3             1602
#define STORE_TEXT4             1603

#endif
