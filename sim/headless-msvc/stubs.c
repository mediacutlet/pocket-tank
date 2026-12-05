/* link-level stubs for the headless --snapshot build (no SDL, no LLM worker) */
#include <SDL3/SDL.h>
#include "advisor.h"
Uint64 SDL_GetTicks(void) { return 0; } void SDL_Delay(Uint32 ms) { (void)ms; } const char *SDL_GetError(void) { return "stub"; }
bool SDL_SetHint(const char *n, const char *v) { (void)n; (void)v; return false; }
Uint64 SDL_GetPerformanceCounter(void) { return 0; } Uint64 SDL_GetPerformanceFrequency(void) { return 1; }
bool SDL_Init(SDL_InitFlags f) { (void)f; return false; } bool SDL_InitSubSystem(SDL_InitFlags f) { (void)f; return false; } bool SDL_PollEvent(SDL_Event *e) { (void)e; return false; }
SDL_AudioStream *SDL_OpenAudioDeviceStream(Uint32 d, const SDL_AudioSpec *s, SDL_AudioStreamCallback cb, void *u) { (void)d; (void)s; (void)cb; (void)u; return 0; }
bool SDL_PutAudioStreamData(SDL_AudioStream *s, const void *b, int n) { (void)s; (void)b; (void)n; return false; } bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *s) { (void)s; return false; }
bool SDL_LockAudioStream(SDL_AudioStream *s) { (void)s; return false; } bool SDL_UnlockAudioStream(SDL_AudioStream *s) { (void)s; return false; }
const bool *SDL_GetKeyboardState(int *n) { static bool k[SDL_SCANCODE_COUNT]; (void)n; return k; } Uint32 SDL_GetMouseState(float *x, float *y) { *x = *y = 0; return 0; }
SDL_DisplayID SDL_GetPrimaryDisplay(void) { return 0; } bool SDL_GetDisplayUsableBounds(SDL_DisplayID d, SDL_Rect *r) { (void)d; (void)r; return false; }
bool SDL_CreateWindowAndRenderer(const char *t, int w, int h, Uint64 f, SDL_Window **win, SDL_Renderer **ren) { (void)t; (void)w; (void)h; (void)f; *win = 0; *ren = 0; return false; }
SDL_Texture *SDL_CreateTexture(SDL_Renderer *r, Uint32 f, int a, int w, int h) { (void)r; (void)f; (void)a; (void)w; (void)h; return 0; }
bool SDL_SetTextureScaleMode(SDL_Texture *t, int m) { (void)t; (void)m; return false; }
bool SDL_SetRenderDrawColor(SDL_Renderer *r, Uint8 a, Uint8 b, Uint8 c, Uint8 d) { (void)r; (void)a; (void)b; (void)c; (void)d; return false; }
bool SDL_SetWindowFullscreen(SDL_Window *w, bool f) { (void)w; (void)f; return false; } bool SDL_SyncWindow(SDL_Window *w) { (void)w; return false; }
bool SDL_GetWindowSize(SDL_Window *w, int *x, int *y) { (void)w; *x = *y = 0; return false; } float SDL_GetWindowPixelDensity(SDL_Window *w) { (void)w; return 1; }
bool SDL_GetCurrentRenderOutputSize(SDL_Renderer *r, int *w, int *h) { (void)r; (void)w; (void)h; return false; }
bool SDL_RenderCoordinatesFromWindow(SDL_Renderer *r, float x, float y, float *ox, float *oy) { (void)r; *ox = x; *oy = y; return false; }
bool SDL_UpdateTexture(SDL_Texture *t, const SDL_Rect *r, const void *p, int n) { (void)t; (void)r; (void)p; (void)n; return false; }
bool SDL_RenderClear(SDL_Renderer *r) { (void)r; return false; } bool SDL_RenderPresent(SDL_Renderer *r) { (void)r; return false; }
bool SDL_RenderTexture(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *a, const SDL_FRect *b) { (void)r; (void)t; (void)a; (void)b; return false; }
bool advisor_llm_narrate;
bool advisor_llm_init(const char *m, const char *t) { (void)m; (void)t; return false; }
goal_t advisor_llm(const tank_t *t, int i, bool r) { (void)r; return advisor_rules(t, i, true); }
void advisor_llm_debug(const tank_t *t, int i) { (void)t; (void)i; }
/* selftest-only POSIX bits; the snapshot path never reaches them */
int setenv(const char *k, const char *v, int o) { (void)o; return _putenv_s(k, v); }
int truncate(const char *p, long long n) { (void)p; (void)n; return -1; }
int __builtin_popcount(unsigned v) { int n = 0; while (v) { n += v & 1; v >>= 1; } return n; }
