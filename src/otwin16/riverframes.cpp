// ANIMATE.H. Sprite state used by RIVER.CPP.
#include "animate.h"

unsigned int AnimationObject::GetStatus() { return status; }
void AnimationObject::SetStatus(unsigned int s) { status = s; }
unsigned int AnimationObject::GetTotalFrames() { return total_frames; }
void AnimationObject::SetDepth(int d) { depth = d; }
void AnimationObject::SetTicDelta(unsigned int tic) { tic_delta = tic; }
void AnimationObject::SetId(unsigned int i) { id = i; }
