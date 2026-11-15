#ifndef _ZVIDEO_FSR_H_
#define _ZVIDEO_FSR_H_

#include <SDL3/SDL.h>

bool ZVideoFSR_Init(SDL_Renderer *renderer);
void ZVideoFSR_Shutdown();
bool ZVideoFSR_Render(SDL_Renderer *renderer, SDL_Texture *frame, int frame_w, int frame_h);

#endif
