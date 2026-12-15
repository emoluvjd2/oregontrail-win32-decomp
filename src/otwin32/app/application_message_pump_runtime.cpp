// Main::MessageLoop in OREGON.CPP lines 617-638 in Win16. Win32 entry at 0x00402ed0.

#if !defined(_MSC_VER) || !defined(_M_IX86)
#error "This product source must be compiled with 32-bit MSVC."
#endif

#pragma comment(lib, "user32.lib")

#define WINVER 0x030a
#define STRICT
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef BOOL (WINAPI *DialogMessageProc)(HWND, LPMSG);
typedef BOOL (WINAPI *TranslateMessageProc)(const MSG*);

#include "main.h"

#pragma optimize("s", off)
#pragma optimize("t", on)
#pragma code_seg(".text")

int Main::MessageLoop()
{
    DialogMessageProc dispatch_to_dialog;
    MSG message;

    while (GetMessageA(&message, 0, 0, 0)) {
        dispatch_to_dialog = IsDialogMessageA;

        if (TranslateAcceleratorA(
                message.hwnd, static_cast<HACCEL>(hAccelerators), &message)) {
            continue;
        }

        // A dialog can replace a later window while handling the message.
        if (IsWindow(static_cast<HWND>(hNonModalDlg)) &&
            dispatch_to_dialog(static_cast<HWND>(hNonModalDlg), &message)) {
            continue;
        }
        if (IsWindow(static_cast<HWND>(hNonModalChild1)) &&
            dispatch_to_dialog(static_cast<HWND>(hNonModalChild1), &message)) {
            continue;
        }
        if (IsWindow(static_cast<HWND>(hNonModalChild2)) &&
            dispatch_to_dialog(static_cast<HWND>(hNonModalChild2), &message)) {
            continue;
        }

        TranslateMessageProc translate_message = TranslateMessage;
        translate_message(&message);
        DispatchMessageA(&message);
    }

    return static_cast<int>(message.wParam);
}

#pragma code_seg()
#pragma optimize("", on)
