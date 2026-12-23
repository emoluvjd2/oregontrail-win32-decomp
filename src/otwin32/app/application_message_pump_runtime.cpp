// OREGON.CPP, lines 617-638. Let shortcuts and modeless dialogs handle
// the message before passing it to the active window.
#define WINVER 0x030a
#define STRICT
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

// The CD loads both API addresses only once before processing messages.
// Naming the two calls separately lets VC4 make the same choice.
typedef BOOL (WINAPI *DialogMessageProc)(HWND, LPMSG);
typedef BOOL (WINAPI *TranslateMessageProc)(const MSG*);

#include "main.h"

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
