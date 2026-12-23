/* Generate an empty List Manager dispatch record with the MacApp SDK.
   InstallLegendList installs a procedure address at runtime. */
#include <Types.h>
#include <Files.h>

typedef struct {
    short instruction;
    Ptr target;
} ListEntry;

pascal void PatchJmpInstruction(Ptr patchAddress, Ptr jumpAddress);

int MakeList(void)
{
    ListEntry entry;
    long size = sizeof(entry);
    short file;
    OSErr error;
    Str15 name;

    PatchJmpInstruction((Ptr)&entry, 0);
    /* MPW tools with a direct entry point have no initialized globals.
       Build the Pascal file name on the stack. */
    name[0] = 4;
    name[1] = 'L';
    name[2] = 'i';
    name[3] = 's';
    name[4] = 't';
    error = Create(name, 0, 'MPS ', 'BINA');
    if (error)
        return error;
    error = FSOpen(name, 0, &file);
    if (error)
        return error;
    error = FSWrite(file, &size, &entry);
    FSClose(file);
    return error || size != sizeof(entry);
}
