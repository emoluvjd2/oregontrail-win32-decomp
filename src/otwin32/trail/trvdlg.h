#ifndef OTWIN_TRVDLG_H
#define OTWIN_TRVDLG_H

#include <windows.h>
#include <stddef.h>

#define kDropOk 300
#define kDropCancel 301
// Control captions in dialog 240 identify the labels and edit field.
#define kDropPrompt 0x11f8
#define kDropQuantity 0x11f9
#define kDropItems 0x11fa
#define kDropYouHave 0x11fb
#define kDropNumber 0x11fc
#define kClothingItem 0x11fd
#define kBulletsItem 0x11fe
#define kWheelsItem 0x11ff
#define kAxlesItem 0x1200
#define kTonguesItem 0x1201
#define kFoodItem 0x1202
#define kClothingCount 0x1204
#define kBoxCount 0x1205
#define kWheelCount 0x1206
#define kAxleCount 0x1207
#define kTongueCount 0x1208
#define kFoodCount 0x1209

// TRVDLG.CPP and TRAVEL.CPP share this four-byte result.
struct DropInfo {
    short item;
    short qty;
};

typedef char DropInfoSizeCheck[sizeof(DropInfo) == 0x4 ? 1 : -1];

#endif
