/* The diskette application uses one Sound Manager channel. A request
   can either play immediately or wait in an eight-entry FIFO. */
#include <Memory.h>
#include <Resources.h>
#include <Errors.h>
#include <Sound.h>

#pragma segment Main

/* Names from the newer Sound interface for existing Sound Manager commands. */
enum { dataOffsetFlag = 0x8000, freqDurationCmd = 40 };
enum { effectLimit = 8, sampleBase = 10000, endMarker = 'Paul' };
enum { playingSample = 1, sampleComplete = 2 };

SndChannelPtr soundChannel;
Boolean effectsEnabled = true;
short effectCount;
short queuedEffects[effectLimit];
short soundResource = -1;
SignedByte resourceState;

Handle effectResource;

short effectIndex;

Boolean effectSequence;

void UnlockEffectResource(void);

void CloseSoundChannel(void);

OSErr QueueCompletion(void);

void PlayResourceEffect(short id);

void PlayEffect(short id);

void QueueEffect(short id);

typedef struct {
    unsigned char pitch;
    unsigned char sample;
    short duration;
} EffectStep;

OSErr NextEffectCommand(void);

void ServiceSound(void);

/* The Sound Manager returns this marker when the queued sample ends. */
pascal void FinishCommand(SndChannelPtr channel, SndCommand command)
{
    if (command.param2 == endMarker)
        channel->userInfo = sampleComplete;
}

/* Format one has a list of six-byte synthesizer records before the
   command count. Main tests only the first command, even if count
   exceeds one. The offset is relative to the resource start. */
long SoundHeaderOffset(Handle sound)
{
    enum { synthesizerBytes = 6 };
    short *p;
    short count;
    long offset = 0;

    if (sound) {
        p = (short *)*sound;
        if (p) {
            if (*p == firstSoundFormat) {
                count = p[1];
                p = (short *)((Ptr)p + 4 + count * synthesizerBytes);
            } else
                p = (short *)((Ptr)p + 4);
            count = *p;
            p = (short *)((Ptr)p + sizeof(short));
            while (count > 0) {
                switch ((unsigned short)*p) {
                case dataOffsetFlag | soundCmd:
                case dataOffsetFlag | bufferCmd:
                    offset = ((SndCommand *)p)->param2;
                    count = 0;
                    break;
                default:
                    count--;
                    break;
                }
            }
        }
    }
    return offset;
}

void StopEffect(void)
{
    CloseSoundChannel();
    effectCount = 0;
}

/* A sequence step selects a sample and plays it at a given pitch for
   the stated duration. Pitch zero means a rest and 255 ends the list. */
OSErr NextEffectCommand(void)
{
    enum { endOfSequence = 255, sequenceDone = 5000 };
    OSErr error = noErr;
    EffectStep *steps;
    unsigned char pitch;
    Handle sound;
    SndCommand command;

    steps = (EffectStep *)*effectResource;
    pitch = steps[effectIndex].pitch;
    if (steps[effectIndex].pitch == endOfSequence)
        return sequenceDone;
    if (steps[effectIndex].sample != soundResource) {
        UnlockEffectResource();
        soundResource = steps[effectIndex].sample;
        sound = GetResource('snd ', sampleBase + soundResource);
        MoveHHi(sound);
        HLock(sound);
        command.cmd = soundCmd;
        command.param1 = 0;
        command.param2 = (long)(*sound + SoundHeaderOffset(sound));
        error = SndDoCommand(soundChannel, &command, false);
        if (error)
            return error;
    }
    command.param1 = steps[effectIndex].duration;
    if (pitch == 0 || !effectsEnabled) {
        /* The quiet and rest commands use only the command and
           duration fields. Leave the unused longword alone. */
        command.cmd = quietCmd;
        error = SndDoCommand(soundChannel, &command, false);
        command.cmd = restCmd;
    } else {
        command.cmd = freqDurationCmd;
        command.param2 = 0xff000000L + pitch;
    }
    if (!error)
        error = SndDoCommand(soundChannel, &command, false);
    /* A failed sample change returns above without consuming the
       record. A failure here still advances it. The completion lets
       ServiceSound submit the next record on a later event. */
    effectIndex++;
    if (!error)
        error = QueueCompletion();
    return error;
}

/* PlayEffect starts an idle channel immediately. QueueEffect always
   defers playback to ServiceSound. Both discard requests beyond eight. */
void PlayEffect(short id)
{
    if (effectsEnabled && soundChannel) {
        if (!soundChannel->userInfo)
            PlayResourceEffect(id);
        else if (effectCount < effectLimit)
            queuedEffects[effectCount++] = id;
    }
}

void QueueEffect(short id)
{
    if (effectCount < effectLimit)
        queuedEffects[effectCount++] = id;
}

/* Put the marker behind the sound commands so the callback signals the
   end of this effect. */
OSErr QueueCompletion(void)
{
    SndCommand command;
    OSErr error;

    command.cmd = callBackCmd;
    command.param1 = 0;
    command.param2 = endMarker;
    error = SndDoCommand(soundChannel, &command, false);
    return error;
}

/* Service completed sounds during normal event handling. A sequence
   takes priority over queued resources until its last step finishes. */
void ServiceSound(void)
{
    short i;

    if (!effectSequence) {
        if (soundChannel && (soundChannel->userInfo == sampleComplete || !soundChannel->userInfo)) {
            if (soundChannel->userInfo == sampleComplete)
                CloseSoundChannel();
            if (effectCount) {
                PlayEffect(queuedEffects[0]);
                effectCount--;
                for (i = 0; i < effectCount; i++) {
                    queuedEffects[i] = queuedEffects[i + 1];
                }
            }
        }
    } else if (soundChannel && soundChannel->userInfo == sampleComplete) {
        soundChannel->userInfo = playingSample;
        if (NextEffectCommand() != noErr)
            CloseSoundChannel();
    }
}

/* Save the resource handle state so the completion path can restore it
   after playback. */
void PlayResourceEffect(short id)
{
    OSErr error;

    effectResource = GetResource('snd ', id);
    if (!effectResource || !soundChannel)
        error = 1;
    else {
        resourceState = HGetState(effectResource);
        error = SndNewChannel(&soundChannel, 0, 0, FinishCommand);
        if (!error) {
            soundChannel->userInfo = playingSample;
            error = SndPlay(soundChannel, effectResource, true);
        }
        if (!error)
            error = QueueCompletion();
    }
    if (error)
        StopEffect();
}

/* Silence an active channel before disposing it and its pending
   commands. */
void CloseSoundChannel(void)
{
    SndCommand command;
    OSErr error;

    if (soundChannel && soundChannel->userInfo) {
        command.cmd = quietCmd;
        command.param1 = 0;
        command.param2 = 0;
        error = SndDoImmediate(soundChannel, &command);
        error = SndDisposeChannel(soundChannel, true);
        soundChannel->userInfo = 0;
        HSetState(effectResource, resourceState);
    }
    UnlockEffectResource();
    effectSequence = false;
}

/* Release the sample lock after playback and mark the channel as having
   no current sample. */
void UnlockEffectResource(void)
{
    Handle resource;

    if (soundResource != -1) {
        resource = GetResource('snd ', sampleBase + soundResource);
        if (resource)
            HUnlock(resource);
        soundResource = -1;
    }
}
