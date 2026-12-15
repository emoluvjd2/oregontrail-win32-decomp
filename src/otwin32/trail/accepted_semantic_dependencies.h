#ifndef OTWIN_TRAIL_ACCEPTED_SEMANTIC_DEPENDENCIES_H
#define OTWIN_TRAIL_ACCEPTED_SEMANTIC_DEPENDENCIES_H

// Product-facing declarations for byte-verified semantic implementations.
// Keep callers on the accepted bodies instead of the matcher-only dependency
// aliases that live in excluded staging translation units.

int ShowModalDialog(void* hInstance, void* hDlg, void* dlgProc, const char* dlgTemplate, long lParam);

#endif
