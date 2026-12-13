/* PS4 video, pad and an on-screen frame rate for the SDL2 runtime. */
#define ORBIS_SDL_IMPL 1
#include <stdio.h>
#include <SDL.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include "orbis_compat.h"

/* orbis_compat.h is force-included before this file can define
 * ORBIS_SDL_IMPL, so drop the redirects here: we call the real SDL. */
#undef SDL_Init
#undef SDL_InitSubSystem
#undef SDL_CreateWindow
#undef SDL_CreateRenderer
#undef SDL_RenderPresent
#undef SDL_NumJoysticks
#undef SDL_IsGameController
#undef SDL_GameControllerOpen
#undef SDL_GameControllerClose
#undef SDL_GameControllerFromInstanceID
#undef SDL_GameControllerGetJoystick
#undef SDL_GameControllerGetAttached
#undef SDL_GameControllerGetButton
#undef SDL_GameControllerGetAxis
#undef SDL_GameControllerUpdate
#undef SDL_GameControllerName
#undef SDL_GameControllerGetVendor
#undef SDL_GameControllerGetProduct
#undef SDL_GameControllerRumble
#undef SDL_JoystickGetDeviceInstanceID
#undef SDL_JoystickInstanceID
#undef SDL_JoystickGetGUID
#undef SDL_JoystickGetDeviceGUID

extern uint64_t s_frame_count;          /* guest frames, debug_server.c */
void orbis_mark(const char *what);
void orbis_prof_report(uint64_t guest_frames);
int orbis_menu_show_fps(void);           /* port/orbis_menu.c */

#define STRIP (SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC)

static int s_pad = -1;
static void pad_init(void)
{
    int32_t user = 0;
    if (s_pad >= 0) return;
    sceUserServiceInitialize(NULL);
    scePadInit();
    sceUserServiceGetInitialUser(&user);
    s_pad = scePadOpen(user, 0, 0, NULL);
    printf("orbis: pad handle %d\n", s_pad);
}

int orbis_SDL_Init(Uint32 f)
{
    pad_init();
    orbis_mark("SDL_Init");
    int rc = SDL_Init(f & ~STRIP);
    orbis_mark(rc ? SDL_GetError() : "SDL_Init ok");
    if (rc) printf("orbis: SDL_Init %08X failed: %s\n", f, SDL_GetError());
    return rc;
}
int orbis_SDL_InitSubSystem(Uint32 f)
{
    if (!(f & ~STRIP)) { pad_init(); return 0; }
    int rc = SDL_InitSubSystem(f & ~STRIP);
    if (rc) printf("orbis: SDL_InitSubSystem %08X failed: %s\n", f, SDL_GetError());
    return rc;
}

SDL_Window *orbis_SDL_CreateWindow(const char *t, int x, int y, int w, int h, Uint32 f)
{
    (void)x; (void)y; (void)f;
    printf("orbis: window requested %dx%d\n", w, h);
    SDL_Window *win = SDL_CreateWindow(t, 0, 0, 1920, 1080, 0);
    orbis_mark(win ? "window ok" : SDL_GetError());
    return win;
}

SDL_Renderer *orbis_SDL_CreateRenderer(SDL_Window *w, int i, Uint32 f)
{
    (void)i; (void)f;
    SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    printf("orbis: renderer %p %s\n", (void *)r, r ? "" : SDL_GetError());
    orbis_mark(r ? "renderer ok" : SDL_GetError());
    return r;
}

/* 3x5 digits */
static const uint16_t DIGITS[10] = {
    0x7B6F,0x2C97,0x73E7,0x73CF,0x5BC9,0x79CF,0x79EF,0x7249,0x7BEF,0x7BCF };

static void number(SDL_Renderer *r, int x, int y, unsigned v)
{
    char s[12];
    snprintf(s, sizeof s, "%u", v);
    for (int k = 0; s[k]; k++, x += 32) {
        uint16_t g = DIGITS[s[k] - '0'];
        for (int i = 0; i < 15; i++)
            if (g & (1 << (14 - i))) {
                SDL_Rect q = { x + (i % 3) * 8, y + (i / 3) * 8, 8, 8 };
                SDL_RenderFillRect(r, &q);
            }
    }
}

void orbis_SDL_RenderPresent(SDL_Renderer *r)
{
    static Uint32 mark;
    static uint64_t last_guest;
    static unsigned host_frames, host_fps, guest_fps, seconds;
    Uint32 now = SDL_GetTicks();
    host_frames++;
    static int first = 1;
    if (first) { first = 0; orbis_mark("first frame shown"); }
    if (!mark) mark = now;
    if (now - mark >= 1000) {
        guest_fps = (unsigned)((s_frame_count - last_guest) * 1000 / (now - mark));
        host_fps = host_frames * 1000 / (now - mark);
        last_guest = s_frame_count;
        host_frames = 0;
        mark = now;
        if (++seconds % 5 == 0)
            printf("orbis: guest %u fps, shown %u fps, frame %llu\n",
                   guest_fps, host_fps, (unsigned long long)s_frame_count);
    }
    /* top left: game frames per second (60 = full speed), below: shown */
    int lw = 0, lh = 0;
    SDL_RenderGetLogicalSize(r, &lw, &lh);
    if (lw) SDL_RenderSetLogicalSize(r, 0, 0);
    SDL_Rect box = { 16, 16, 120, 112 };
    if (orbis_menu_show_fps()) {
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderFillRect(r, &box);
    SDL_SetRenderDrawColor(r, 255, 255, 0, 255);
    number(r, 28, 28, guest_fps);
    SDL_SetRenderDrawColor(r, 160, 160, 160, 255);
    number(r, 28, 76, host_fps);
    }
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    if (lw) SDL_RenderSetLogicalSize(r, lw, lh);
    SDL_RenderPresent(r);
    static int sizes;
    if (!sizes) {
        int ow = 0, oh = 0;
        SDL_GetRendererOutputSize(r, &ow, &oh);
        printf("orbis: output %dx%d logical %dx%d\n", ow, oh, lw, lh);
        sizes = 1;
    }
    orbis_prof_report(s_frame_count);
}

/* ---- one DualShock 4 presented as SDL game controller 0 ------------------ */
static int s_token;
#define PAD_HANDLE ((SDL_GameController *)&s_token)

int orbis_SDL_NumJoysticks(void) { pad_init(); return 1; }
SDL_bool orbis_SDL_IsGameController(int i) { return i == 0 ? SDL_TRUE : SDL_FALSE; }
SDL_GameController *orbis_SDL_GameControllerOpen(int i) { pad_init(); return i == 0 ? PAD_HANDLE : NULL; }
void orbis_SDL_GameControllerClose(SDL_GameController *c) { (void)c; }
SDL_GameController *orbis_SDL_GameControllerFromInstanceID(SDL_JoystickID id) { return id == 0 ? PAD_HANDLE : NULL; }
SDL_Joystick *orbis_SDL_GameControllerGetJoystick(SDL_GameController *c) { return (SDL_Joystick *)c; }
SDL_bool orbis_SDL_GameControllerGetAttached(SDL_GameController *c) { return c ? SDL_TRUE : SDL_FALSE; }
void orbis_SDL_GameControllerUpdate(void) {}
const char *orbis_SDL_GameControllerName(SDL_GameController *c) { (void)c; return "DualShock 4"; }
Uint16 orbis_SDL_GameControllerGetVendor(SDL_GameController *c) { (void)c; return 0x054C; }
Uint16 orbis_SDL_GameControllerGetProduct(SDL_GameController *c) { (void)c; return 0x09CC; }
int orbis_SDL_GameControllerRumble(SDL_GameController *c, Uint16 lo, Uint16 hi, Uint32 ms)
{ (void)c; (void)lo; (void)hi; (void)ms; return -1; }
SDL_JoystickID orbis_SDL_JoystickGetDeviceInstanceID(int i) { return i == 0 ? 0 : -1; }
SDL_JoystickID orbis_SDL_JoystickInstanceID(SDL_Joystick *j) { (void)j; return 0; }
static SDL_JoystickGUID ds4_guid(void)
{
    SDL_JoystickGUID g = { { 3,0,0,0, 0x4C,0x05,0,0, 0xCC,0x09,0,0, 0,0,0,0 } };
    return g;
}
SDL_JoystickGUID orbis_SDL_JoystickGetGUID(SDL_Joystick *j) { (void)j; return ds4_guid(); }
SDL_JoystickGUID orbis_SDL_JoystickGetDeviceGUID(int i) { (void)i; return ds4_guid(); }

extern volatile uint32_t orbis_inject_mask;   /* port/orbis_video.c */

static OrbisPadData pad_state(void)
{
    OrbisPadData d;
    SDL_memset(&d, 0, sizeof d);
    d.leftStick.x = d.leftStick.y = d.rightStick.x = d.rightStick.y = 128;
    if (s_pad >= 0) scePadReadState(s_pad, &d);
    d.buttons |= orbis_inject_mask;
    return d;
}

Uint8 orbis_SDL_GameControllerGetButton(SDL_GameController *c, SDL_GameControllerButton b)
{
    static const uint32_t MAP[] = {
        [SDL_CONTROLLER_BUTTON_A] = ORBIS_PAD_BUTTON_CROSS,
        [SDL_CONTROLLER_BUTTON_B] = ORBIS_PAD_BUTTON_CIRCLE,
        [SDL_CONTROLLER_BUTTON_X] = ORBIS_PAD_BUTTON_SQUARE,
        [SDL_CONTROLLER_BUTTON_Y] = ORBIS_PAD_BUTTON_TRIANGLE,
        [SDL_CONTROLLER_BUTTON_BACK] = ORBIS_PAD_BUTTON_TOUCH_PAD,
        [SDL_CONTROLLER_BUTTON_START] = ORBIS_PAD_BUTTON_OPTIONS,
        [SDL_CONTROLLER_BUTTON_LEFTSTICK] = ORBIS_PAD_BUTTON_L3,
        [SDL_CONTROLLER_BUTTON_RIGHTSTICK] = ORBIS_PAD_BUTTON_R3,
        [SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = ORBIS_PAD_BUTTON_L1,
        [SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = ORBIS_PAD_BUTTON_R1,
        [SDL_CONTROLLER_BUTTON_DPAD_UP] = ORBIS_PAD_BUTTON_UP,
        [SDL_CONTROLLER_BUTTON_DPAD_DOWN] = ORBIS_PAD_BUTTON_DOWN,
        [SDL_CONTROLLER_BUTTON_DPAD_LEFT] = ORBIS_PAD_BUTTON_LEFT,
        [SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = ORBIS_PAD_BUTTON_RIGHT,
    };
    if (!c || (unsigned)b >= sizeof MAP / sizeof MAP[0] || !MAP[b]) return 0;
    return (pad_state().buttons & MAP[b]) != 0;
}

Sint16 orbis_SDL_GameControllerGetAxis(SDL_GameController *c, SDL_GameControllerAxis a)
{
    if (!c) return 0;
    OrbisPadData d = pad_state();
    switch (a) {
    case SDL_CONTROLLER_AXIS_LEFTX:  return (Sint16)((d.leftStick.x - 128) * 256);
    case SDL_CONTROLLER_AXIS_LEFTY:  return (Sint16)((d.leftStick.y - 128) * 256);
    case SDL_CONTROLLER_AXIS_RIGHTX: return (Sint16)((d.rightStick.x - 128) * 256);
    case SDL_CONTROLLER_AXIS_RIGHTY: return (Sint16)((d.rightStick.y - 128) * 256);
    case SDL_CONTROLLER_AXIS_TRIGGERLEFT:  return (Sint16)(d.analogButtons.l2 * 128);
    case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: return (Sint16)(d.analogButtons.r2 * 128);
    default: return 0;
    }
}
