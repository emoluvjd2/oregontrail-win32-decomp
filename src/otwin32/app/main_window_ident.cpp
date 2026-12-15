#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#include <stdio.h>
#include <string.h>

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "kernel32.lib")

#pragma intrinsic(strlen)

#pragma pack(push, 1)
struct ident_struct {
    long product_number;
    short ident_flag, demo_flag, write_flag, server_flag, server_stat;
    short run_count, misc_flag, major_version, minor_version;
    char copyright[41], mecc_addr1[41], mecc_addr2[41], mecc_phone[41];
    char ident_string[41], member_number[41], user_name[41], product_name[41];
};
typedef char IdentSize[sizeof(ident_struct) == 350 ? 1 : -1];
#pragma pack(pop)

#pragma code_seg(".text")

#pragma optimize("s", off)
#pragma optimize("t", on)

// OREGON.CPP, lines 1576-1606. Display the owner recorded in PRODUCT.PF.
// When the identification flag is set, center the name on the splash screen.
void DisplayIdent(HDC dc)
{
    ident_struct ident;
    FILE* fp;
    char* licensed_name;
    HDC device_context;

    fp = _fsopen(
        "product.pf",
        "rb",
        0x20);
    if (fp == 0) {
        FatalAppExitA(0, OT_TEXT_IDENT_OPEN);
    }

    if (fread(&ident, sizeof ident, 1, fp) == 0) {
        fclose(fp);
        FatalAppExitA(0, OT_TEXT_IDENT_READ);
    }
    fclose(fp);

    if (ident.ident_flag != 0) {
        licensed_name = ident.ident_string;
        if (strlen(licensed_name) == 0) {
            FatalAppExitA(0, OT_TEXT_IDENT_REQUIRED);
        }

        device_context = dc;
        SetTextColor(device_context, 0);
        SetTextAlign(device_context, TA_CENTER);
        SetBkMode(device_context, TRANSPARENT);
        SetBkMode(device_context, 0x00ffffff);
        TextOutA(
            device_context,
            320,
            315,
            "Licensed to:",
            12);
        TextOutA(
            device_context,
            320,
            340,
            licensed_name,
            strlen(licensed_name));
    }
}

#pragma optimize("", on)
#pragma code_seg()
