/* Build a private copy of PSoundApp for System 7.1. Keep the original
   SIZE -1, including its flags and minimum. System 7.1 reads the two
   user settings below. Finder's memory fields round to whole KiB.

   The preferred size in bytes was measured for the IIci desktop in
   README.md. It is not evidence of the developer's memory settings. */
include "Macintosh HD:PSoundApp";
type 'SIZE' {
    unsigned integer;
    longint;
    longint;
};
#define editorFlags 0x5880
#define minimumMemory (150 * 1024)
#define preferredMemory 2070772
resource 'SIZE' (1) { editorFlags, preferredMemory, minimumMemory };
resource 'SIZE' (0) { editorFlags, preferredMemory, minimumMemory };
