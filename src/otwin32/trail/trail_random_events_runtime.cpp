#include "trail_event_table.h"
#include "trail_event_dialog_runtime.h"

// Slot zero is unused. All 34 handlers report to the travel window.
CRandomEvent* CRandomEvent::events[kSickPersonEvent + 1];
void* CurrentEvent::mainwind;
