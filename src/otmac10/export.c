/* Save the Macintosh diskette edition's trail log as plain text. */
#include <Errors.h>
#include <Files.h>
#include <Memory.h>
#include <TextEdit.h>
#include <ToolUtils.h>

#pragma segment Export

enum { maximumAttempts = 10, retryTicks = 30 };
enum { journalLimit = 32000, linesToDrop = 8, endOfText = 32767 };
enum { applicationStrings = 3000, writeProtectedMessage = 17 };

typedef struct Item **ItemHandle;

/* This temporary display record occupies 238 bytes in version 1.0.
   Its Pascal string has space for a length byte and 221 characters.
   The saved journal has its own layout. */
typedef struct {
    short entryIndex;
    short firstLine;
    char *data;
    unsigned char text[222];
    short lineCount;
    unsigned char lineStart[5];
    unsigned char face;
} Message;

typedef struct {
    char *firstMessage, *endMessages;
    short indexCount, discardedBytes, discardedEntries;
    short discardedLines, previousLine, messageCount;
    short *entryOffsets;
    short totalLines;
    short *entryLines;
    long lastDate;
} JournalState;

JournalState journalState;
TEHandle modelText;
short exportVolume;
unsigned char closeRoutine[];
unsigned char lineBreak[4] = "\p\n";

void ReportError(short code, const unsigned char *routine);
void ReportFileError(short code, Boolean fatal);
void ShowWarning(Str255 text);
short GameRandom(short limit);
pascal void AppendString(const unsigned char *suffix, StringPtr text);
Boolean SkipMessage(char *entry);
char *NextMsg(char *entry);
void FormatMessage(ItemHandle item, char *entry, short index,
                   short *line, Message *message);
void AppendJournal(TEHandle edit, StringPtr text, Boolean newLine);
void ExportError(short error);

void CloseFile(short *file)
{
    if (*file == -1)
        ReportError(rfNumErr, closeRoutine);
    FSClose(*file);
    FlushVol(0, exportVolume);
    *file = -1;
}

unsigned char closeRoutine[12] = "\pCloseFile";

/* Reuse the editor between exports. The invisible view lies to the
   left of the destination. Only a carriage return starts a new line. */
void InitJournal(void)
{
    Rect destination, view;

    if (modelText) {
        TESetSelect(0, endOfText, modelText);
        TEDelete(modelText);
    } else {
        destination.top = destination.left = 0;
        destination.bottom = destination.right = 100;
        view.top = 0;
        view.left = -100;
        view.bottom = 100;
        view.right = -1;
        modelText = TENew(&destination, &view);
        (**modelText).crOnly = -1;
    }
}

/* A permissions error may be a locked file. If another writer already
   has it open, pause for a random interval before trying again. */
short OpenExport(StringPtr name, short *file)
{
    short error, attempts;
    long ticks;
    ParamBlockRec request;

    attempts = maximumAttempts;
    while (attempts > 0) {
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioNamePtr = name;
        request.ioParam.ioVRefNum = exportVolume;
        request.ioParam.ioVersNum = 0;
        request.ioParam.ioPermssn = fsRdWrPerm;
        request.ioParam.ioMisc = 0;
        error = PBOpen(&request, false);
        if (!error) {
            *file = request.ioParam.ioRefNum;
            attempts = 0;
        } else {
            attempts--;
            switch (error) {
            case permErr:
                error = RstFLock(name, exportVolume);
                if (error != noErr)
                    attempts = 0;
                break;
            case opWrErr:
                Delay(retryTicks + GameRandom(retryTicks), &ticks);
                break;
            default:
                attempts = 0;
            }
        }
    }
    if (error != noErr)
        ReportFileError(error, false);
    return error;
}

/* Some journal entries affect the display without contributing a
   printed line. Keep counting them when looking up the next message. */
void ExportMessages(TEHandle edit)
{
    char *entry;
    Message message;
    short i, line;

    entry = journalState.firstMessage;
    line = 0;
    for (i = 0; i < journalState.messageCount; ++i) {
        if (!SkipMessage(entry)) {
            FormatMessage(0, entry, i, &line, &message);
            AppendJournal(edit, message.text, true);
        }
        entry = NextMsg(entry);
    }
}

void AppendResourceText(short list, short index, TEHandle edit, Boolean newLine)
{
    Str255 text;

    GetIndString(text, list, index);
    AppendJournal(edit, text, newLine);
}

/* TextEdit uses signed 16-bit positions. Once its handle exceeds
   32,000 bytes, trim the first eight lines before inserting more. */
void AppendJournal(TEHandle edit, StringPtr text, Boolean newLine)
{
    Handle data;

    if (newLine)
        AppendString(lineBreak, text);
    data = (**edit).hText;
    if (GetHandleSize(data) > journalLimit) {
        TESetSelect(0, (**edit).lineStarts[linesToDrop], edit);
        TEDelete(edit);
    }
    TESetSelect(endOfText, endOfText, edit);
    TEInsert(&text[1], text[0], edit);
}

/* Retry the entire log from offset zero after the user unlocks a disk.
   For other failures, let the caller remove the incomplete file. */
short WriteExport(short file, Ptr data, unsigned short length)
{
    short error;
    ParamBlockRec request;

    do {
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioRefNum = file;
        request.ioParam.ioBuffer = data;
        request.ioParam.ioReqCount = length;
        request.ioParam.ioPosMode = fsFromStart;
        request.ioParam.ioPosOffset = 0;
        error = PBWrite(&request, false);
        if (error != noErr) {
            ExportError(error);
            if (error != wPrErr)
                return error;
        }
    } while (error != noErr);
    return error;
}

/* If the volume is write-protected, eject it before displaying
   the warning so the next attempt can use the unlocked disk. */
void ExportError(short error)
{
    ParamBlockRec request;
    Str255 text;

    if (error != wPrErr)
        ReportFileError(error, false);
    else {
        GetIndString(text, applicationStrings, writeProtectedMessage);
        request.ioParam.ioCompletion = 0;
        request.ioParam.ioNamePtr = 0;
        request.ioParam.ioVRefNum = exportVolume;
        PBEject(&request);
        ShowWarning(text);
    }
}
