/* Force-included in every translation unit of the PS4 build: fills the gaps
 * between the framework's SDL 2.x usage and OpenOrbis' SDL 2.0.9. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <SDL.h>
#ifdef __cplusplus
extern "C" {
#endif
void arc4random_buf(void *buf, size_t n);

static inline uint64_t orbis_ticks64(void) { return (uint64_t)SDL_GetTicks(); }
#define SDL_GetTicks64 orbis_ticks64

typedef enum { SDL_ScaleModeNearest, SDL_ScaleModeLinear, SDL_ScaleModeBest } SDL_ScaleMode;
static inline int SDL_SetTextureScaleMode(SDL_Texture *t, SDL_ScaleMode m) { (void)t; (void)m; return 0; }
static inline int SDL_RenderSetVSync(SDL_Renderer *r, int v) { (void)r; (void)v; return -1; }
static inline SDL_bool SDL_GameControllerHasAxis(SDL_GameController *c, SDL_GameControllerAxis a)
{ (void)c; (void)a; return SDL_TRUE; }
#define SDL_CONTROLLER_BUTTON_MISC1 ((SDL_GameControllerButton)15)
#define SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE "SDL_JOYSTICK_HIDAPI_PS5_RUMBLE"
#define SDL_HINT_JOYSTICK_RAWINPUT "SDL_JOYSTICK_RAWINPUT"
#define SDL_LockSpinlock SDL_AtomicLock
#define SDL_UnlockSpinlock SDL_AtomicUnlock

int orbis_SDL_Init(Uint32 f);
int orbis_SDL_InitSubSystem(Uint32 f);
SDL_Window *orbis_SDL_CreateWindow(const char *t, int x, int y, int w, int h, Uint32 f);
SDL_Renderer *orbis_SDL_CreateRenderer(SDL_Window *w, int i, Uint32 f);
void orbis_SDL_RenderPresent(SDL_Renderer *r);
int orbis_SDL_NumJoysticks(void);
SDL_bool orbis_SDL_IsGameController(int i);
SDL_GameController *orbis_SDL_GameControllerOpen(int i);
void orbis_SDL_GameControllerClose(SDL_GameController *c);
SDL_GameController *orbis_SDL_GameControllerFromInstanceID(SDL_JoystickID id);
SDL_Joystick *orbis_SDL_GameControllerGetJoystick(SDL_GameController *c);
SDL_bool orbis_SDL_GameControllerGetAttached(SDL_GameController *c);
Uint8 orbis_SDL_GameControllerGetButton(SDL_GameController *c, SDL_GameControllerButton b);
Sint16 orbis_SDL_GameControllerGetAxis(SDL_GameController *c, SDL_GameControllerAxis a);
void orbis_SDL_GameControllerUpdate(void);
const char *orbis_SDL_GameControllerName(SDL_GameController *c);
Uint16 orbis_SDL_GameControllerGetVendor(SDL_GameController *c);
Uint16 orbis_SDL_GameControllerGetProduct(SDL_GameController *c);
int orbis_SDL_GameControllerRumble(SDL_GameController *c, Uint16 lo, Uint16 hi, Uint32 ms);
SDL_JoystickID orbis_SDL_JoystickGetDeviceInstanceID(int i);
SDL_JoystickID orbis_SDL_JoystickInstanceID(SDL_Joystick *j);
SDL_JoystickGUID orbis_SDL_JoystickGetGUID(SDL_Joystick *j);
SDL_JoystickGUID orbis_SDL_JoystickGetDeviceGUID(int i);
#ifdef __cplusplus
}
#endif

/* Window, renderer and pad go through port/orbis_sdl.c. */
#ifndef ORBIS_SDL_IMPL
#define SDL_Init orbis_SDL_Init
#define SDL_InitSubSystem orbis_SDL_InitSubSystem
#define SDL_CreateWindow orbis_SDL_CreateWindow
#define SDL_CreateRenderer orbis_SDL_CreateRenderer
#define SDL_RenderPresent orbis_SDL_RenderPresent
#define SDL_NumJoysticks orbis_SDL_NumJoysticks
#define SDL_IsGameController orbis_SDL_IsGameController
#define SDL_GameControllerOpen orbis_SDL_GameControllerOpen
#define SDL_GameControllerClose orbis_SDL_GameControllerClose
#define SDL_GameControllerFromInstanceID orbis_SDL_GameControllerFromInstanceID
#define SDL_GameControllerGetJoystick orbis_SDL_GameControllerGetJoystick
#define SDL_GameControllerGetAttached orbis_SDL_GameControllerGetAttached
#define SDL_GameControllerGetButton orbis_SDL_GameControllerGetButton
#define SDL_GameControllerGetAxis orbis_SDL_GameControllerGetAxis
#define SDL_GameControllerUpdate orbis_SDL_GameControllerUpdate
#define SDL_GameControllerName orbis_SDL_GameControllerName
#define SDL_GameControllerGetVendor orbis_SDL_GameControllerGetVendor
#define SDL_GameControllerGetProduct orbis_SDL_GameControllerGetProduct
#define SDL_GameControllerRumble orbis_SDL_GameControllerRumble
#define SDL_JoystickGetDeviceInstanceID orbis_SDL_JoystickGetDeviceInstanceID
#define SDL_JoystickInstanceID orbis_SDL_JoystickInstanceID
#define SDL_JoystickGetGUID orbis_SDL_JoystickGetGUID
#define SDL_JoystickGetDeviceGUID orbis_SDL_JoystickGetDeviceGUID
#endif
