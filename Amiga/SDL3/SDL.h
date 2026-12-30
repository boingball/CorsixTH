/* The part of SDL3 that CorsixTH uses, for machines that have no SDL3.
 * This version draws nothing: it is for measuring the game itself. */
#ifndef CTH_SDL3_SHIM_H
#define CTH_SDL3_SHIM_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
typedef uint8_t Uint8; typedef uint16_t Uint16; typedef uint32_t Uint32; typedef uint64_t Uint64;
typedef int8_t Sint8; typedef int16_t Sint16; typedef int32_t Sint32; typedef int64_t Sint64;
#define SDL_zero(x) memset(&(x), 0, sizeof(x))
#define SDLCALL
struct SDL_Rect { int x, y, w, h; };
struct SDL_FRect { float x, y, w, h; };
struct SDL_FPoint { float x, y; };
struct SDL_Color { Uint8 r, g, b, a; };
struct SDL_Window { int w, h; };
struct SDL_Renderer { int w, h; };
struct SDL_Texture { int w, h; Uint8 *px; bool solid, target, floor, kept; Uint8 alpha, r, g, b; Uint8 set; Sint16 *rows; SDL_Texture *mirror, *next, *conv; Uint32 serial, used; }; /* set: which colours; conv: the same in the screen's */
struct SDL_Surface { int w, h, pitch; void *pixels; };
struct SDL_Cursor;
struct SDL_Palette;
struct SDL_AudioStream; struct SDL_Thread;
struct SDL_IOStream { const Uint8 *base; Sint64 size, at; void *own; }; /* own: memory to free with it */
struct SDL_DisplayMode { int w, h; float pixel_density, refresh_rate; };
typedef Uint32 SDL_TimerID, SDL_PropertiesID, SDL_WindowID, SDL_DisplayID, SDL_MouseButtonFlags, SDL_Keycode, SDL_InitFlags, SDL_AudioDeviceID, SDL_BlendMode, SDL_MouseID;
typedef Uint64 SDL_WindowFlags; typedef Uint16 SDL_Keymod;
typedef int SDL_AudioFormat;
struct SDL_AudioSpec { SDL_AudioFormat format; int channels, freq; };
enum SDL_PixelFormat { SDL_PIXELFORMAT_UNKNOWN = 0, SDL_PIXELFORMAT_ABGR8888 = 1, SDL_PIXELFORMAT_ARGB8888, SDL_PIXELFORMAT_RGB24, SDL_PIXELFORMAT_RGBA32, SDL_PIXELFORMAT_XRGB8888, SDL_PIXELFORMAT_BGRA8888, SDL_PIXELFORMAT_RGBA8888 };
struct SDL_PixelFormatDetails { Uint8 bytes_per_pixel; SDL_PixelFormat format; };
enum SDL_TextureAccess { SDL_TEXTUREACCESS_STATIC, SDL_TEXTUREACCESS_STREAMING, SDL_TEXTUREACCESS_TARGET };
enum SDL_ScaleMode { SDL_SCALEMODE_NEAREST, SDL_SCALEMODE_LINEAR };
enum SDL_FlipMode { SDL_FLIP_NONE, SDL_FLIP_HORIZONTAL, SDL_FLIP_VERTICAL };
enum SDL_RendererLogicalPresentation { SDL_LOGICAL_PRESENTATION_DISABLED, SDL_LOGICAL_PRESENTATION_STRETCH, SDL_LOGICAL_PRESENTATION_LETTERBOX, SDL_LOGICAL_PRESENTATION_OVERSCAN, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE };
enum SDL_IOWhence { SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR, SDL_IO_SEEK_END };
enum { SDL_BLENDMODE_NONE, SDL_BLENDMODE_BLEND, SDL_BLENDMODE_ADD, SDL_BLENDMODE_MOD };
#define SDL_ALPHA_OPAQUE 255
#define SDL_ALPHA_TRANSPARENT 0
#define SDL_INIT_VIDEO 1u
#define SDL_INIT_AUDIO 2u
#define SDL_WINDOW_FULLSCREEN 1u
#define SDL_WINDOW_RESIZABLE 2u
#define SDL_WINDOW_MAXIMIZED 4u
#define SDL_WINDOW_MINIMIZED 8u
#define SDL_KMOD_SHIFT 3
#define SDL_KMOD_CTRL 0xc0
#define SDL_KMOD_ALT 0x300
#define SDL_KMOD_GUI 0xc00
#define SDL_KMOD_NUM 0x1000
#define SDL_AUDIO_F32 1
#define SDL_AUDIO_S16 2
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK 1
#define SDL_TOUCH_MOUSEID 0xffffffffu
#define SDL_PROP_WINDOW_CREATE_TITLE_STRING "t"
#define SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER "w"
#define SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER "h"
#define SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER "f"
#define SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN "b"
#define SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN "b"
#define SDL_PROP_WINDOW_CREATE_MAXIMIZED_BOOLEAN "b"
#define SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN "b"
#define SDL_PROP_RENDERER_CREATE_WINDOW_POINTER "p"
#define SDL_PROP_RENDERER_CREATE_PRESENT_VSYNC_NUMBER "v"
#define SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER "m"
enum { SDL_EVENT_QUIT = 0x100, SDL_EVENT_WINDOW_FOCUS_GAINED = 0x200, SDL_EVENT_WINDOW_FOCUS_LOST, SDL_EVENT_WINDOW_RESIZED, SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED, SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED, SDL_EVENT_WINDOW_MAXIMIZED, SDL_EVENT_WINDOW_RESTORED,
	SDL_EVENT_KEY_DOWN = 0x300, SDL_EVENT_KEY_UP, SDL_EVENT_TEXT_EDITING, SDL_EVENT_TEXT_INPUT, SDL_EVENT_MOUSE_MOTION = 0x400, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP, SDL_EVENT_MOUSE_WHEEL,
	SDL_EVENT_PINCH_BEGIN = 0x710, SDL_EVENT_PINCH_UPDATE, SDL_EVENT_PINCH_END, SDL_EVENT_USER = 0x8000 };
enum SDL_MouseWheelDirection { SDL_MOUSEWHEEL_NORMAL, SDL_MOUSEWHEEL_FLIPPED };
union SDL_Event {
	Uint32 type;
	struct { Uint32 type; Uint64 timestamp; SDL_WindowID windowID; SDL_Keycode key; SDL_Keymod mod; bool down, repeat; } key;
	struct { Uint32 type; Uint64 timestamp; SDL_WindowID windowID; const char *text; } text;
	struct { Uint32 type; Uint64 timestamp; SDL_WindowID windowID; const char *text; Sint32 start, length; } edit;
	struct { Uint32 type; Uint64 timestamp; SDL_WindowID windowID; SDL_MouseID which; SDL_MouseButtonFlags state; float x, y, xrel, yrel; } motion;
	struct { Uint32 type; Uint64 timestamp; SDL_WindowID windowID; SDL_MouseID which; Uint8 button; bool down; Uint8 clicks; float x, y; } button;
	struct { Uint32 type; Uint64 timestamp; SDL_WindowID windowID; SDL_MouseID which; float x, y; SDL_MouseWheelDirection direction; float mouse_x, mouse_y; } wheel;
	struct { Uint32 type; Uint64 timestamp; float scale; } pinch;
	struct { Uint32 type; Uint64 timestamp; SDL_WindowID windowID; Sint32 data1, data2; } window;
	struct { Uint32 type; Uint64 timestamp; SDL_WindowID windowID; Sint32 code; void *data1, *data2; } user;
};
typedef Uint32 (*SDL_TimerCallback)(void *, SDL_TimerID, Uint32);
typedef int (*SDL_ThreadFunction)(void *);
typedef void (*SDL_AudioStreamCallback)(void *, SDL_AudioStream *, int, int);

/* shim.cpp */
bool SDL_PushEvent(SDL_Event *e); bool SDL_PollEvent(SDL_Event *e); bool SDL_WaitEvent(SDL_Event *e);
SDL_TimerID SDL_AddTimer(Uint32 ms, SDL_TimerCallback f, void *d); bool SDL_RemoveTimer(SDL_TimerID id);
Uint64 SDL_GetTicks(void);
bool shim_blit(SDL_Texture *t, int sx, int sy, int sw, int sh, int x, int y, int flip, bool half);
unsigned long shim_micros(void); unsigned long shim_memory(void); /* free, in bytes */
extern unsigned long shim_game_us, shim_draw_us, shim_sound_us, shim_event_us; /* for the line about 50 frames */
void shim_view(int x, int y); /* the place of the map in this picture */
bool shim_floor_start(void), shim_floor_again(void); void shim_floor_keep(void), shim_floor_check(bool after); /* the floor, kept between pictures */
bool shim_keep_start(void), shim_keep_again(unsigned); unsigned shim_keep_end(void); /* parts of windows, kept too */
/* A film: its picture, which of its bands of four lines changed (from x0 to x1), and where on the screen it goes (soft.cpp) */
void shim_film(const Uint8 *px, int w, int h, Uint8 (*pal)[3], bool newpal, const short *x0, const short *x1, bool fresh, int x, int y, int dw, int dh);
extern Uint8 (*shim_film_pal)[3]; extern const Uint8 *shim_film_px; extern int shim_film_h; extern const short *shim_film_x0, *shim_film_x1; extern bool shim_film_whole; extern bool shim_film_pal_new, shim_film_small, shim_no_small; bool shim_sound_open(void);
void shim_finish(void); extern int shim_nbox; extern short shim_box[64][4]; /* after it: the parts of the picture that changed */
extern unsigned long shim_draws, shim_fills, shim_textures; extern unsigned long shim_pixels;

#define SHIM static inline
SHIM const char *SDL_GetError(void) { return "not in this build"; }
SHIM bool SDL_Init(SDL_InitFlags) { return true; }
SHIM void SDL_Quit(void) {}
SHIM SDL_PropertiesID SDL_CreateProperties(void) { return 1; }
SHIM void SDL_DestroyProperties(SDL_PropertiesID) {}
bool shim_set_loops(Sint64 n);
SHIM bool SDL_SetNumberProperty(SDL_PropertiesID, const char *k, Sint64 n) { return strcmp(k, "loops") ? true : shim_set_loops(n); }
SHIM bool SDL_SetBooleanProperty(SDL_PropertiesID, const char *, bool) { return true; }
void shim_music_file(void *);
void shim_texture_colours(const Uint32 *); bool shim_covered(void);
SHIM bool SDL_SetPointerProperty(SDL_PropertiesID, const char *name, void *p) { if (name[0] == 'i' && name[1] == 'o' && !name[2]) shim_music_file(p); return true; }
SHIM bool SDL_SetStringProperty(SDL_PropertiesID, const char *, const char *) { return true; }
SHIM Sint64 SDL_GetNumberProperty(SDL_PropertiesID, const char *, Sint64) { return 4096; }
SHIM SDL_PropertiesID SDL_GetRendererProperties(SDL_Renderer *) { return 1; }
extern SDL_Window shim_window; extern SDL_Renderer shim_renderer;
SHIM SDL_Window *SDL_CreateWindowWithProperties(SDL_PropertiesID) { return &shim_window; }
SHIM SDL_Renderer *SDL_CreateRendererWithProperties(SDL_PropertiesID) { return &shim_renderer; }
SHIM void SDL_DestroyWindow(SDL_Window *) {}
SHIM void SDL_DestroyRenderer(SDL_Renderer *) {}
SHIM const char *SDL_GetRendererName(SDL_Renderer *) { return "none"; }
SHIM SDL_WindowFlags SDL_GetWindowFlags(SDL_Window *) { return 0; }
SHIM bool SDL_SetWindowFullscreen(SDL_Window *, bool) { return true; }
SHIM bool SDL_SetWindowSize(SDL_Window *, int, int) { return true; }
SHIM bool SDL_GetWindowSize(SDL_Window *, int *w, int *h) { if (w) *w = 640; if (h) *h = 480; return true; }
SHIM bool SDL_SetWindowMinimumSize(SDL_Window *, int, int) { return true; }
SHIM bool SDL_GetWindowMinimumSize(SDL_Window *, int *w, int *h) { *w = *h = 0; return true; }
SHIM bool SDL_SetWindowTitle(SDL_Window *, const char *) { return true; }
SHIM bool SDL_SetWindowMouseGrab(SDL_Window *, bool) { return true; }
SHIM bool SDL_ShowWindow(SDL_Window *) { return true; }
SHIM bool SDL_SyncWindow(SDL_Window *) { return true; }
SHIM bool SDL_RaiseWindow(SDL_Window *) { return true; }
SHIM bool SDL_RestoreWindow(SDL_Window *) { return true; }
SHIM bool SDL_MaximizeWindow(SDL_Window *) { return true; }
SHIM float SDL_GetWindowDisplayScale(SDL_Window *) { return 1.0f; }
SHIM SDL_WindowID SDL_GetWindowID(SDL_Window *) { return 1; }
SHIM SDL_DisplayID SDL_GetDisplayForWindow(SDL_Window *) { return 1; }
SHIM const SDL_DisplayMode *SDL_GetDesktopDisplayMode(SDL_DisplayID) { static SDL_DisplayMode m = {640, 480, 1, 50}; return &m; }
SHIM bool SDL_GetDisplayUsableBounds(SDL_DisplayID, SDL_Rect *r) { r->x = r->y = 0; r->w = 640; r->h = 480; return true; }
SHIM bool SDL_StartTextInput(SDL_Window *) { return true; }
SHIM bool SDL_StopTextInput(SDL_Window *) { return true; }
SDL_Keymod SDL_GetModState(void);
const char *SDL_GetKeyName(SDL_Keycode);
SDL_MouseButtonFlags SDL_GetMouseState(float *x, float *y);
SHIM SDL_Window *SDL_GetMouseFocus(void) { return &shim_window; }
SHIM bool SDL_ShowCursor(void) { return true; }
SHIM bool SDL_HideCursor(void) { return true; }
/* pixels: r, g, b, a. NULL if this machine cannot show it. */
SDL_Cursor *SDL_CreateColorCursor(const Uint8 *rgba, int w, int h, int hot_x, int hot_y);
bool SDL_SetCursor(SDL_Cursor *); void SDL_DestroyCursor(SDL_Cursor *);
SHIM bool SDL_ConvertEventToRenderCoordinates(SDL_Renderer *, SDL_Event *) { return true; }
SHIM bool SDL_RenderCoordinatesFromWindow(SDL_Renderer *, float x, float y, float *rx, float *ry) { *rx = x; *ry = y; return true; }
SHIM const SDL_PixelFormatDetails *SDL_GetPixelFormatDetails(SDL_PixelFormat) { static SDL_PixelFormatDetails d = {4, SDL_PIXELFORMAT_ABGR8888}; return &d; }
SHIM void SDL_GetRGBA(Uint32 p, const SDL_PixelFormatDetails *, const SDL_Palette *, Uint8 *r, Uint8 *g, Uint8 *b, Uint8 *a) { *r = (Uint8)p; *g = (Uint8)(p >> 8); *b = (Uint8)(p >> 16); *a = (Uint8)(p >> 24); }
SHIM Uint32 SDL_MapRGBA(const SDL_PixelFormatDetails *, const SDL_Palette *, Uint8 r, Uint8 g, Uint8 b, Uint8 a) { return r | g << 8 | b << 16 | (Uint32)a << 24; }
SDL_Texture *SDL_CreateTexture(SDL_Renderer *, SDL_PixelFormat, SDL_TextureAccess, int w, int h);
void SDL_DestroyTexture(SDL_Texture *t);
bool SDL_UpdateTexture(SDL_Texture *, const SDL_Rect *, const void *, int);
SHIM bool SDL_SetTextureBlendMode(SDL_Texture *, SDL_BlendMode) { return true; }
SHIM bool SDL_SetTextureScaleMode(SDL_Texture *, SDL_ScaleMode) { return true; }
bool SDL_SetTextureAlphaMod(SDL_Texture *, Uint8);
bool SDL_SetTextureColorMod(SDL_Texture *, Uint8, Uint8, Uint8);
bool SDL_SetRenderTarget(SDL_Renderer *, SDL_Texture *);
bool SDL_SetRenderDrawColor(SDL_Renderer *, Uint8, Uint8, Uint8, Uint8);
SHIM bool SDL_SetRenderDrawBlendMode(SDL_Renderer *, SDL_BlendMode) { return true; }
bool SDL_SetRenderClipRect(SDL_Renderer *, const SDL_Rect *);
SHIM bool SDL_SetRenderViewport(SDL_Renderer *, const SDL_Rect *) { return true; }
SHIM bool SDL_GetRenderViewport(SDL_Renderer *, SDL_Rect *r) { r->x = r->y = 0; r->w = 640; r->h = 480; return true; }
SHIM bool SDL_GetRenderOutputSize(SDL_Renderer *, int *w, int *h) { *w = 640; *h = 480; return true; }
SHIM bool SDL_SetRenderLogicalPresentation(SDL_Renderer *, int, int, SDL_RendererLogicalPresentation) { return true; }
bool SDL_RenderClear(SDL_Renderer *);
bool SDL_RenderPresent(SDL_Renderer *);
bool SDL_RenderFillRect(SDL_Renderer *, const SDL_FRect *);
bool SDL_RenderLine(SDL_Renderer *, float, float, float, float);
bool SDL_RenderTexture(SDL_Renderer *, SDL_Texture *, const SDL_FRect *, const SDL_FRect *d);
bool SDL_RenderTextureRotated(SDL_Renderer *, SDL_Texture *, const SDL_FRect *, const SDL_FRect *d, double, const SDL_FPoint *, SDL_FlipMode);
SHIM SDL_Surface *SDL_RenderReadPixels(SDL_Renderer *, const SDL_Rect *) { return NULL; }
SHIM SDL_Surface *SDL_CreateSurface(int, int, SDL_PixelFormat) { return NULL; }
SHIM SDL_Surface *SDL_LoadPNG(const char *) { return NULL; }
SDL_Surface *SDL_LoadPNG_IO(SDL_IOStream *s, bool close); /* its pixels are colours of the palette already */
SHIM bool SDL_SavePNG(SDL_Surface *, const char *) { return false; }
SHIM void SDL_DestroySurface(SDL_Surface *s) { if (s) free(s->pixels); delete s; }
SHIM bool SDL_BlitSurface(SDL_Surface *, const SDL_Rect *, SDL_Surface *, const SDL_Rect *) { return true; }
SDL_Texture *SDL_CreateTextureFromSurface(SDL_Renderer *r, SDL_Surface *s);
SHIM void SDL_RectToFRect(const SDL_Rect *a, SDL_FRect *b) { b->x = (float)a->x; b->y = (float)a->y; b->w = (float)a->w; b->h = (float)a->h; }
SHIM SDL_IOStream *SDL_IOFromConstMem(const void *p, size_t n) { SDL_IOStream *s = new SDL_IOStream; s->base = (const Uint8 *)p; s->size = (Sint64)n; s->at = 0; s->own = NULL; return s; }
SHIM size_t SDL_ReadIO(SDL_IOStream *s, void *to, size_t n) { if ((Sint64)n > s->size - s->at) n = (size_t)(s->size - s->at); memcpy(to, s->base + s->at, n); s->at += n; return n; }
SHIM Sint64 SDL_SeekIO(SDL_IOStream *s, Sint64 o, SDL_IOWhence w) { o += w == SDL_IO_SEEK_CUR ? s->at : w == SDL_IO_SEEK_END ? s->size : 0; if (o < 0 || o > s->size) return -1; return s->at = o; }
SHIM bool SDL_CloseIO(SDL_IOStream *s) { free(s->own); delete s; return true; }
SHIM SDL_Thread *SDL_CreateThread(SDL_ThreadFunction f, const char *, void *d) { f(d); return (SDL_Thread *)&shim_window; }
SHIM void SDL_WaitThread(SDL_Thread *, int *) {}
SHIM bool SDL_LockAudioStream(SDL_AudioStream *) { return true; }
SHIM bool SDL_UnlockAudioStream(SDL_AudioStream *) { return true; }
SHIM int SDL_GetSilenceValueForFormat(SDL_AudioFormat) { return 0; }
#endif
