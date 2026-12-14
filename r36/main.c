/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: a PortMaster handheld redefinition of CHOPPAH, also available on desktop.
 *
 * The firmware itself runs unchanged: fm1-base's host simulator (base/host/plat_host.c, the whole app against a
 * simulated FM-1, as choppah.app's browser emulator runs it) is compiled in here with PLAT_WEB (no script, no main),
 * and this file is the FM-1 around it: an SDL2 window, the sound card, a gamepad in place of the keys, knobs and
 * buttons, and the flash kept in files. The device's clock follows the sound card: run_ms(1) is one millisecond of
 * the FM-1 (its 1 kHz tick, its 256-frame renders as they fall due, the UI every 16 ms), run as often as the audio
 * needs it. Around the FM-1's 240x240 screen the R36 shell adds an adaptive layout (panels.c), save slots and
 * autosave (saves.c), and a sample editor that cuts your own breaks into the engine's bank format (editor.c, bank.c).
 *
 * One translation unit (as the firmware's own unity build): the shell reaches the app's state directly. */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include <SDL.h>                         /* before plat_host.c: it defines __attribute__ away */
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <strings.h>
#include <stdarg.h>
#include <unistd.h>

#define PLAT_WEB 1                       /* plat_host.c as the browser's: no script, no main */
static void web_audio(const int32_t *blk, uint32_t n);
static void web_said(const uint8_t *p, uint32_t n) { (void)p, (void)n; }   /* (no screen reader on the handheld) */
#include "plat_host.c"
#undef __attribute__

#define R36_VERSION "0.5"

/* ------------------------------------------------------------------------------------------------- shared --- */
static char g_dir[1024];                 /* data: state, saves, samples' work (CHOPPAH_DATA, else ./data) */
static char g_samples[1024];             /* where the sample editor looks first (CHOPPAH_SAMPLES) */
static char g_self[1024];                /* this binary, for a restart */
static char **g_argv;
static int g_quit, g_restart;
static SDL_Window *g_win;
static SDL_Renderer *g_ren;
static int g_w = 720, g_h = 720;         /* the output, in pixels */
static uint32_t g_tick;                  /* SDL_GetTicks at this frame */
static int g_desktop;                    /* not on a handheld (no launcher): keyboard hints, a window */

static void r36_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "[r36] ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
}
static int envi(const char *k, int def)
{
    const char *v = getenv(k);
    return v && *v ? atoi(v) : def;
}
static void mkdirs(const char *p)
{
    char t[1024];
    size_t i;
    snprintf(t, sizeof t, "%s", p);
    for (i = 1; t[i]; i++)
        if (t[i] == '/') {
            t[i] = 0;
            mkdir(t, 0755);
            t[i] = '/';
        }
    mkdir(t, 0755);
}

/* the toast: a line over the panels for a moment */
static char g_toast[96];
static uint32_t g_toast_t;
static void toast(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_toast, sizeof g_toast, fmt, ap);
    va_end(ap);
    g_toast_t = SDL_GetTicks() + 2200u;
}

/* ------------------------------------------------------------------------------------------------- audio --- */
/* the FM-1's blocks go into a ring here (main thread, run_ms), the sound card's callback takes them. The sample
 * editor's audition voice is mixed in on the way (editor_mix). */
#define RING 16384u                      /* frames */
static int16_t ring[RING * 2];
static volatile uint32_t ring_w, ring_r;
static SDL_AudioDeviceID g_adev;
static uint32_t g_target = 1024;         /* frames kept ahead (CHOPPAH_LATENCY): ~23 ms */
static uint32_t g_underruns;
static void editor_mix(int32_t *blk, uint32_t n);
/* the FM-1 runs in a thread of its own that keeps the ring full (the screen's present and its vsync wait never hold
 * the sound up); everything that touches CHOPPAH's state, the main loop's input and drawing too, holds g_fm */
static SDL_mutex *g_fm;
static volatile int g_fm_run;
static volatile uint64_t g_fm_busy;      /* performance-counter ticks the FM-1 spent running (the load in the log) */

static uint32_t ring_fill(void) { return ring_w - __atomic_load_n(&ring_r, __ATOMIC_ACQUIRE); }
static void web_audio(const int32_t *blk, uint32_t n)
{
    static int32_t mix[2 * APP_BLOCK];
    uint32_t k;
    memcpy(mix, blk, n * 2u * sizeof(int32_t));
    editor_mix(mix, n);
    for (k = 0; k < 2u * n; k++) {
        int32_t v = (mix[k] + 128) >> 8;             /* 24 bits -> 16 */
        ring[(ring_w * 2u + k) % (RING * 2u)] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    __atomic_store_n(&ring_w, ring_w + n, __ATOMIC_RELEASE);
}
static void audio_cb(void *u, Uint8 *stream, int len)
{
    int16_t *out = (int16_t *)stream;
    uint32_t n = (uint32_t)len / 4u, have = __atomic_load_n(&ring_w, __ATOMIC_ACQUIRE) - ring_r, k;
    (void)u;
    if (have < n) {
        g_underruns++;
        memset(stream, 0, (size_t)len);
        n = have;
    }
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r + k) % RING;
        out[2 * k] = ring[2 * i];
        out[2 * k + 1] = ring[2 * i + 1];
    }
    __atomic_store_n(&ring_r, ring_r + n, __ATOMIC_RELEASE);
}
static int audio_open(void)
{
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = 44100;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = (Uint16)envi("CHOPPAH_BLOCK", 512);
    want.callback = audio_cb;
    g_adev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_adev) {
        r36_log("audio: %s (running on the clock, silent)", SDL_GetError());
        return -1;
    }
    r36_log("audio: %d Hz, %d frames a buffer", have.freq, have.samples);
    if (have.freq != 44100)
        r36_log("audio: the card runs at %d Hz: CHOPPAH's pitch is off by %.1f%%", have.freq,
                100.0 * (have.freq - 44100) / 44100.0);
    g_target = (uint32_t)envi("CHOPPAH_LATENCY", (int)(have.samples * 2u > 1024u ? have.samples * 2u : 1024u));
    SDL_PauseAudioDevice(g_adev, 0);
    return 0;
}

/* --------------------------------------------------------------------------------------- the FM-1's panel --- */
static const uint8_t WHITE_K[16] = PLAT_WHITE_KEYS, BLACK_K[11] = PLAT_BLACK_KEYS;
static const char *const BTN_NAME[NB] = {"FX", "SEL", "TAP", "MIXER", "EDIT", "GLOBAL", "HOME", "SAVE", "ARP", "SEQ",
                                         "PLAY", "REC", "OCT-", "OCT+"};
static const char *const ENC_NAME[NE] = {"SELECT", "BREAK", "PRESETS", "K1", "K2", "K3", "K4"};

static int draw_frame(void);
static uint32_t draw_sig_last;
#include "input.c"
#include "midi.c"
#include "saves.c"
#include "bank.c"
#include "draw.c"
#include "view.c"
#include "editor.c"
#include "menu.c"
#include "mapping.c"

/* ------------------------------------------------------------------------------------------------- the loop --- */
static void on_signal(int s) { (void)s; g_quit = 1; }

static void paths(void)
{
    const char *d = getenv("CHOPPAH_DATA"), *s = getenv("CHOPPAH_SAMPLES");
    if (d && *d)
        snprintf(g_dir, sizeof g_dir, "%s", d);
    else {
        char *b = SDL_GetPrefPath("choppah", "choppah-r36");
        snprintf(g_dir, sizeof g_dir, "%s", b ? b : "./data");
        SDL_free(b);
        if (g_dir[0] && g_dir[strlen(g_dir) - 1] == '/')
            g_dir[strlen(g_dir) - 1] = 0;
    }
    mkdirs(g_dir);
    if (s && *s)
        snprintf(g_samples, sizeof g_samples, "%s", s);
    else
        snprintf(g_samples, sizeof g_samples, "%s/samples", g_dir);
    mkdirs(g_samples);
}

static int fm_thread(void *u)
{
    (void)u;
    while (g_fm_run) {
        int i;
        uint64_t t0;
        SDL_LockMutex(g_fm);
        t0 = SDL_GetPerformanceCounter();
        for (i = 0; i < 40 && ring_fill() < g_target; i++)
            run_ms(1);
        g_fm_busy += SDL_GetPerformanceCounter() - t0;
        SDL_UnlockMutex(g_fm);
        SDL_Delay(i ? 0 : 1);                            /* (filled: rest a millisecond; more due: again at once) */
    }
    return 0;
}

int main(int argc, char **argv)
{
    int i;
    g_argv = argv;
    (void)argc;
    if (!realpath(argv[0], g_self))
        snprintf(g_self, sizeof g_self, "%s", argv[0]);
    g_desktop = !getenv("CHOPPAH_HANDHELD");
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    pad_native = pad_is_native();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_JOYSTICK | SDL_INIT_EVENTS |
                 (pad_native ? 0 : SDL_INIT_GAMECONTROLLER)) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    paths();
    r36_log("CHOPPAH BOY %s (FM-1 firmware %s), data %s, samples %s", R36_VERSION, CH_VERSION, g_dir, g_samples);
    prefs_load();

    /* the screen: the panel's own size on a handheld, a window on a desktop (CHOPPAH_RES=WxH: any size, to try) */
    {
        SDL_DisplayMode dm;
        const char *res = getenv("CHOPPAH_RES");
        int full = !g_desktop, have = SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 &&
                                        strcmp(SDL_GetCurrentVideoDriver(), "dummy");
        if (res && sscanf(res, "%dx%d", &g_w, &g_h) == 2)
            full = envi("CHOPPAH_FULLSCREEN", 0);
        else if (full && have)
            g_w = dm.w, g_h = dm.h;
        else if (have && dm.h < 820)
            g_w = g_h = dm.h * 85 / 100;
        g_win = SDL_CreateWindow("CHOPPAH BOY", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, g_w, g_h,
                                 SDL_WINDOW_SHOWN | (full ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_RESIZABLE));
        if (!g_win) {
            fprintf(stderr, "window: %s\n", SDL_GetError());
            return 1;
        }
        g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC |
                                                  SDL_RENDERER_TARGETTEXTURE);
        if (!g_ren)
            g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
        if (!g_ren) {
            fprintf(stderr, "renderer: %s\n", SDL_GetError());
            return 1;
        }
        SDL_GetRendererOutputSize(g_ren, &g_w, &g_h);
        SDL_ShowCursor(g_desktop ? SDL_ENABLE : SDL_DISABLE);
        r36_log("video: %s, output %dx%d", SDL_GetCurrentVideoDriver(), g_w, g_h);
    }
    pad_open();
    ui_init();

    /* the FM-1's flash from the last run, then its power-on */
    state_load();
    boot();
    audio_open();
    if (g_adev == 0)
        r36_log("no sound card: the FM-1 runs on the clock");

    {
        uint32_t last = SDL_GetTicks(), test_end = envi("CHOPPAH_SECONDS", 0) * 1000u;
        const char *script = getenv("CHOPPAH_SCRIPT");
        SDL_Thread *th = 0;
        g_fm = SDL_CreateMutex();
        if (g_adev) {
            g_fm_run = 1;
            th = SDL_CreateThread(fm_thread, "fm1", 0);
            if (!th)
                g_fm_run = 0, r36_log("no FM-1 thread: %s", SDL_GetError());
        }
        while (!g_quit) {
            SDL_Event e;
            int present;
            SDL_LockMutex(g_fm);
            g_tick = SDL_GetTicks();
            while (SDL_PollEvent(&e))
                pad_event(&e);
            midi_poll();
            if (script)
                test_script(script);
            input_update();
            if (g_adev && !th) {                         /* the FM-1 runs as far as the sound card wants */
                for (i = 0; i < 300 && ring_fill() < g_target; i++)
                    run_ms(1);
            } else if (!g_adev) {                                     /* (no sound: by the clock; the ring just drained) */
                uint32_t now = SDL_GetTicks(), n = now - last > 100u ? 100u : now - last;
                last = now;
                run_ms(n);
                ring_r = ring_w;
            }
            editor_update();
            state_poll();
            autosave_poll();
            present = draw_frame();
            SDL_UnlockMutex(g_fm);
            if (present)
                SDL_RenderPresent(g_ren);                /* (the vsync wait: the FM-1 thread runs on meanwhile) */
            else
                SDL_Delay(4);                            /* nothing new to show: the CPU rests (battery, heat) */
            if (test_end && g_tick >= test_end)
                g_quit = 1;
            {   /* every 10 s: the sound's health and the FM-1's load, in log.txt */
                static uint32_t log_t, und_seen;
                static uint64_t busy_seen;
                if (!log_t)
                    log_t = g_tick;
                else if (g_tick - log_t >= 10000u) {
                    double load = (double)(g_fm_busy - busy_seen) / (double)SDL_GetPerformanceFrequency() /
                                  ((g_tick - log_t) / 1000.0) * 100.0;
                    r36_log("[audio] underruns %u (+%u), FM-1 load %.1f%% of a core, ring %u frames", g_underruns,
                            g_underruns - und_seen, load, ring_fill());
                    log_t = g_tick, und_seen = g_underruns, busy_seen = g_fm_busy;
                }
            }
        }
        g_fm_run = 0;
        if (th)
            SDL_WaitThread(th, 0);
    }
    r36_log("quitting: %u underruns", g_underruns);
    autosave_now("ON QUIT", 1);
    state_resume_save();
    if (g_adev)
        SDL_CloseAudioDevice(g_adev);
#ifdef CHOPPAH_SDK_BACKEND
    ch_sdk_contexts_destroy();
#endif
    prefs_save();
    SDL_Quit();
    if (g_restart) {                                     /* a fresh FM-1 (its RAM forgotten): a slot or a pack loaded */
        r36_log("restart");
        execv(g_self, g_argv);
        r36_log("restart failed: %s", strerror(errno));
    }
    return 0;
}
