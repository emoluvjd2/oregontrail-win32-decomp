/* The system enters with the task or request pointer in A0. GetA0
   is Apple's helper from the MacTCP 802 LAP sample. Read it before
   making any other call. Both kinds of record have the application's
   saved A5 in the preceding longword. Restore the interrupted process
   after the worker returns. */
#include <AppleTalk.h>
#include <OSUtils.h>
#include <Retrace.h>

Ptr GetA0(void);
void ProcessConfigRequest(ATPParamBlock *request);
void DispatchMessages(VBLTask *task);
void AdvanceClock(VBLTask *task);

#pragma segment Main

void ConfigCompletion(void)
{
    Ptr request = GetA0();
    long previousA5 = SetA5(((long *)request)[-1]);

    ProcessConfigRequest((ATPParamBlock *)request);
    SetA5(previousA5);
}

pascal void PacketRetrace(void)
{
    Ptr task = GetA0();
    long previousA5 = SetA5(((long *)task)[-1]);

    DispatchMessages((VBLTask *)task);
    SetA5(previousA5);
}

#pragma segment Model

pascal void ModelRetrace(void)
{
    Ptr task = GetA0();
    long previousA5 = SetA5(((long *)task)[-1]);

    AdvanceClock((VBLTask *)task);
    SetA5(previousA5);
}
