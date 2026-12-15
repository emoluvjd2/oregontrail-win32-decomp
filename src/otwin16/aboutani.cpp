// ANIMATE.H. Frame and bitmap accessors emitted with ABOUT.CPP.
#include "animate.h"

void AnimationObject::SetCurrentFrame(unsigned int frame) { current_frame = frame; }
void AnimationObject::SetBits(signed char huge *ptr) { bits = ptr; }
void AnimationObject::SetDirection(unsigned int dir) { direction = dir; }
void AnimationObject::SetTransparentColor(unsigned int color) { transparent_color = color; }
void AnimationObject::SetTotalFrames(unsigned int frames) { total_frames = frames; }
unsigned int AnimationObject::GetCurrentFrame() { return current_frame; }
