/* headless stub: just enough SDL3 for sim/main.c to compile; --snapshot never calls these */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
typedef uint8_t Uint8; typedef uint32_t Uint32; typedef uint64_t Uint64; typedef uint32_t SDL_InitFlags; typedef uint32_t SDL_DisplayID;
typedef struct SDL_AudioStream SDL_AudioStream; typedef struct SDL_Window SDL_Window; typedef struct SDL_Renderer SDL_Renderer; typedef struct SDL_Texture SDL_Texture;
typedef struct { int format; int channels; int freq; } SDL_AudioSpec;
typedef void (*SDL_AudioStreamCallback)(void *, SDL_AudioStream *, int, int);
typedef struct { int x, y, w, h; } SDL_Rect;
typedef struct { float x, y, w, h; } SDL_FRect;
typedef union { Uint32 type; Uint8 padding[128]; } SDL_Event;
#define SDL_AUDIO_S16 0x8010
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK ((Uint32)0xFFFFFFFFu)
#define SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES "SDL_AUDIO_DEVICE_SAMPLE_FRAMES"
#define SDL_INIT_AUDIO 0x10u
#define SDL_INIT_VIDEO 0x20u
#define SDL_EVENT_QUIT 0x100
#define SDL_BUTTON_LMASK 1u
#define SDL_WINDOW_RESIZABLE 0x20u
#define SDL_WINDOW_HIGH_PIXEL_DENSITY 0x2000u
#define SDL_PIXELFORMAT_RGB565 0x15151002u
#define SDL_TEXTUREACCESS_STREAMING 1
#define SDL_SCALEMODE_NEAREST 0
#define SDL_floorf floorf
typedef enum { SDL_SCANCODE_A = 4, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_E, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H,
       SDL_SCANCODE_I, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O, SDL_SCANCODE_P,
       SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_S, SDL_SCANCODE_T, SDL_SCANCODE_U, SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X,
       SDL_SCANCODE_Y, SDL_SCANCODE_Z, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6,
       SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_ESCAPE = 41, SDL_SCANCODE_COUNT = 512 } SDL_Scancode;
Uint64 SDL_GetTicks(void); void SDL_Delay(Uint32 ms); const char *SDL_GetError(void); bool SDL_SetHint(const char *, const char *);
Uint64 SDL_GetPerformanceCounter(void); Uint64 SDL_GetPerformanceFrequency(void);
bool SDL_Init(SDL_InitFlags); bool SDL_InitSubSystem(SDL_InitFlags); bool SDL_PollEvent(SDL_Event *);
SDL_AudioStream *SDL_OpenAudioDeviceStream(Uint32, const SDL_AudioSpec *, SDL_AudioStreamCallback, void *);
bool SDL_PutAudioStreamData(SDL_AudioStream *, const void *, int); bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *);
bool SDL_LockAudioStream(SDL_AudioStream *); bool SDL_UnlockAudioStream(SDL_AudioStream *);
const bool *SDL_GetKeyboardState(int *n); Uint32 SDL_GetMouseState(float *x, float *y);
SDL_DisplayID SDL_GetPrimaryDisplay(void); bool SDL_GetDisplayUsableBounds(SDL_DisplayID, SDL_Rect *);
bool SDL_CreateWindowAndRenderer(const char *, int, int, Uint64, SDL_Window **, SDL_Renderer **);
SDL_Texture *SDL_CreateTexture(SDL_Renderer *, Uint32, int, int, int); bool SDL_SetTextureScaleMode(SDL_Texture *, int);
bool SDL_SetRenderDrawColor(SDL_Renderer *, Uint8, Uint8, Uint8, Uint8); bool SDL_SetWindowFullscreen(SDL_Window *, bool); bool SDL_SyncWindow(SDL_Window *);
bool SDL_GetWindowSize(SDL_Window *, int *, int *); float SDL_GetWindowPixelDensity(SDL_Window *);
bool SDL_GetCurrentRenderOutputSize(SDL_Renderer *, int *, int *); bool SDL_RenderCoordinatesFromWindow(SDL_Renderer *, float, float, float *, float *);
bool SDL_UpdateTexture(SDL_Texture *, const SDL_Rect *, const void *, int); bool SDL_RenderClear(SDL_Renderer *);
bool SDL_RenderTexture(SDL_Renderer *, SDL_Texture *, const SDL_FRect *, const SDL_FRect *); bool SDL_RenderPresent(SDL_Renderer *);
