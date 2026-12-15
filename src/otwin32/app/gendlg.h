#ifndef OTWIN_GENDLG_H
#define OTWIN_GENDLG_H

// GENDLG.CPP. Dialog units are measured against a 10 by 20 base.
// Window handles are opaque pointers, including in callers built with STRICT.
struct tagRECT;

void FilterChars(void* hDlg, unsigned int itemID);
int GetLastDlgLoc(const char* dlgName, tagRECT* rect);
void MapDlgControl(void* hParent, int childID, int dlgXUnit, int dlgYUnit);
void MapDlg(void* hParent, void* hDlg, int dlgXUnit, int dlgYUnit);
void SaveLastDlgLoc(const char* dlgName, const tagRECT* rect);
void SetDlgControl(void* hParent, int childID, int xcoord, int ycoord);
int ShowModalDialog(void* hInstance, void* hDlg, void* dlgProc,
                    const char* dlgTemplate, long lParam);
int OTMessageBox(void* theWindow, const char* lpszText, const char* lpszTitle, int fuStyle);

// Win95 helpers. These two names describe their use in the dialog procedures.
void ResizeControl(void* hDlg, int childID, int width, int height);
int SelectDialogCursor(int busy, void* hDlg);

#endif
