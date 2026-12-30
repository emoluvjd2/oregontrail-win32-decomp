#ifndef OTWIN_STORE_H
#define OTWIN_STORE_H

// STORE.CPP. The control names are inferred from the dialog layout.
enum StoreControls {
    storeTitle = 1500,
    columnHeading = 1520,
    inventory = 1530,
    quantity = 1540,
    itemName = 1550,
    unitPrice = 1560,
    itemTotal = 1570,
    storeTotal = 1581,
    storeCash = 1583,
    cancelButton = 301,
    explainButton = 305,
    buyButton = 313
};

#include "supplies.h"

enum StoreMessage { kMenuOpen = 0x0464, kAppInactive = 0x0465, kSoundOff = 0x0469 };

#include "../graphics/otctrl.h"
BOOL CALLBACK StoreExplainDlgProc(HWND hDlg, UINT iMsg, WPARAM wParam, LPARAM lParam);

enum StoreResource { kStoreInformationDialog = 0x00e0, kStoreText1 = 0x640, kStoreText2 = 0x641, kStoreText3 = 0x642, kStoreText4 = 0x643 };

struct StoreDlgInfo {
    DIBObj explainUp, explainDown;
    DIBObj buyUp, buyDown;
    DIBObj cancelUp, cancelDown;
    DIBObj backDIB;
    RaisedPanel panel;
};

void MapStoreControls(HWND hDlg, int firstShop);
void FillStoreFields(HWND hDlg, int firstShop);
void InitStoreDlg(HWND hDlg, int firstShop);
void UpdateStoreTotals(HWND hDlg);
int GetStoreInfo(HWND hDlg, int firstShop);

#endif
