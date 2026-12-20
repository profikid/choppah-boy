/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY on Linux handhelds (PortMaster; made for the R36 Ultra's 720x720 panel) and desktops.
 *
 * A native SDL2 program over the CHOPPAH SDK: the SDK plays (the break, the pads, the effects), instrument/ is what the
 * keys, buttons and knobs do to it and what SAVE keeps, and the files here are the handheld around that: the window,
 * the sound card, a gamepad in place of the keys and knobs, the screen (an adaptive layout: draw.c, view.c), save slots
 * and autosave (saves.c), and a sample editor that cuts your own breaks into the pack (editor.c, bank.c).
 *
 * One translation unit: the screen reaches the instrument's state directly. */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include <SDL.h>
#include <errno.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <strings.h>
#include <stdarg.h>
#include <unistd.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define R36_VERSION "0.7"

/* ------------------------------------------------------------------------------------------------- shared --- */
static char g_dir[1024];                 /* data: state, saves, samples' work (CHOPPAH_DATA, else ./data) */
static char g_samples[1024];             /* where the sample editor looks first (CHOPPAH_SAMPLES) */
static char g_self[1024];                /* this binary, for a restart */
static char g_bank[1100];                /* the built-in breaks: breaks.bank beside it (CHOPPAH_BANK) */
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

/* -------------------------------------------------------------------------------------------- the instrument --- */
#include "instrument/panel.c"
#include "instrument/storage.c"
#include "instrument/settings.c"
#include "instrument/patterns.c"
#include "instrument/breaks.c"
#include "instrument/midi_map.c"
#include "instrument/fx.c"
#include "instrument/pads.c"
#include "instrument/keys.c"
#include "instrument/global.c"
#include "instrument/arp.c"
#include "instrument/seq.c"
#include "instrument/recorder.c"
#include "instrument/edit.c"
#include "instrument/mixer.c"
#include "instrument/controls.c"
#include "instrument/sound.c"
#include "instrument/start.c"

/* ------------------------------------------------------------------------------------------------- audio --- */
/* the instrument's blocks go into a ring here (sound_run), the sound card's callback takes them. The sample
 * editor's audition voice is mixed in on the way (editor_mix). */
#define RING 16384u                      /* frames */
#define SND_BLOCK 128u                   /* rendered at a time: what the controls do lands within 3 ms */
static int16_t ring[RING * 2];
static volatile uint32_t ring_w, ring_r;
static SDL_AudioDeviceID g_adev;
static uint32_t g_target = 1024;         /* frames kept ahead (CHOPPAH_LATENCY): ~23 ms */
static uint32_t g_underruns;
static void editor_mix(int32_t *blk, uint32_t n);
/* the instrument plays in a thread of its own that keeps the ring full (the screen's present and its vsync wait never
 * hold the sound up); everything that touches its state, the main loop's input and drawing too, holds g_lock */
static SDL_mutex *g_lock;
static SDL_atomic_t g_snd_run;
static volatile uint64_t g_snd_busy;     /* performance-counter ticks spent playing (the load in the log) */

static uint32_t ring_fill(void) { return ring_w - __atomic_load_n(&ring_r, __ATOMIC_ACQUIRE); }
static void out_rec_write(const int16_t *lr, uint32_t n);
static void sound_run(void)              /* a block more into the ring: the patterns' turns, then the sound */
{
    static int32_t mix[2 * APP_BLOCK];
    uint32_t k, n = SND_BLOCK;
    rc_poll();
    sound_block(mix, n);

    editor_mix(mix, n);
    for (k = 0; k < 2u * n; k++) {
        int32_t v = (mix[k] + 128) >> 8;             /* 24 bits -> 16 */
        ring[(ring_w * 2u + k) % (RING * 2u)] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    if (RING - ring_w % RING >= n)       /* (a block never wraps: RING is a multiple of it) */
        out_rec_write(&ring[ring_w % RING * 2u], n);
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

/* ------------------------------------------------------------------------------------------- the panel, named --- */
static const char *const BTN_NAME[NB] = {"FX", "SEL", "TAP", "MIXER", "EDIT", "GLOBAL", "HOME", "SAVE", "ARP", "SEQ",
                                         "PLAY", "REC", "OCT-", "OCT+"};
static const char *const ENC_NAME[NE] = {"SELECT", "BREAK", "PRESETS", "K1", "K2", "K3", "K4"};

static int draw_frame(void);
static uint32_t draw_sig_last;
#include "input.c"
#include "midi.c"
#include "saves.c"
#include "wav_out.c"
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
    if (getenv("CHOPPAH_BANK"))
        snprintf(g_bank, sizeof g_bank, "%s", getenv("CHOPPAH_BANK"));
    else {
        char *b = SDL_GetBasePath();
        snprintf(g_bank, sizeof g_bank, "%sbreaks.bank", b ? b : "");
        SDL_free(b);
    }
}

static int sound_thread(void *u)
{
    (void)u;
    while (SDL_AtomicGet(&g_snd_run)) {
        int i;
        uint64_t t0;
        SDL_LockMutex(g_lock);
        t0 = SDL_GetPerformanceCounter();
        for (i = 0; i < 8 && ring_fill() < g_target; i++)
            sound_run();
        g_snd_busy += SDL_GetPerformanceCounter() - t0;
        SDL_UnlockMutex(g_lock);
        SDL_Delay(i ? 0 : 1);                            /* (filled: rest a millisecond; more due: again at once) */
    }
    return 0;
}

#include "self_tests.c"

int main(int argc, char **argv)
{
    int i;
    g_argv = argv;
    {
        char *me = realpath(argv[0], 0);
        snprintf(g_self, sizeof g_self, "%s", me ? me : argv[0]);
        free(me);
    }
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
    r36_log("CHOPPAH BOY %s, data %s, samples %s", R36_VERSION, g_dir, g_samples);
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
        g_win = SDL_CreateWindow("CHOPPAH", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, g_w, g_h,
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

    /* what the last run kept, then the instrument's start with it */
    storage_init();
    state_load();
    if (power_on(g_bank)) {
        fprintf(stderr, "no memory for the sound engine\n");
        return 1;
    }
    if (argc > 1 && !strcmp(argv[1], "--self-test"))
        return self_test();
    audio_open();
    if (g_adev == 0)
        r36_log("no sound card: playing on the clock, silent");

    {
        uint32_t last = SDL_GetTicks(), owed = 0, test_end = envi("CHOPPAH_SECONDS", 0) * 1000u;
        const char *script = getenv("CHOPPAH_SCRIPT");
        SDL_Thread *th = 0;
        g_lock = SDL_CreateMutex();
        if (g_adev) {
            SDL_AtomicSet(&g_snd_run, 1);
            th = SDL_CreateThread(sound_thread, "sound", 0);
            if (!th)
                r36_log("no sound thread: %s", SDL_GetError());
        }
        while (!g_quit) {
            SDL_Event e;
            int present;
            SDL_LockMutex(g_lock);
            g_tick = SDL_GetTicks();
            while (SDL_PollEvent(&e))
                pad_event(&e);
            midi_poll();
            if (script)
                test_script(script);
            input_update();
            instrument_frame();
            if (g_adev && !th) {                         /* (no thread: as far as the sound card wants) */
                for (i = 0; i < 100 && ring_fill() < g_target; i++)
                    sound_run();
            } else if (!g_adev) {                        /* (no sound: by the clock; the ring just drained) */
                uint32_t now = SDL_GetTicks(), n = now - last > 100u ? 100u : now - last;
                last = now;
                for (owed += n * 441u / 10u; owed >= SND_BLOCK; owed -= SND_BLOCK)
                    sound_run();
                ring_r = ring_w;
            }
            editor_update();
            state_poll();
            autosave_poll();
            present = draw_frame();
            SDL_UnlockMutex(g_lock);
            wav_out_poll();
            if (present)
                SDL_RenderPresent(g_ren);                /* (the vsync wait: the sound thread runs on meanwhile) */
            else
                SDL_Delay(4);                            /* nothing new to show: the CPU rests (battery, heat) */
            if (test_end && g_tick >= test_end)
                g_quit = 1;
            {   /* every 10 s: the sound's health and its load, in log.txt */
                static uint32_t log_t, und_seen;
                static uint64_t busy_seen;
                if (!log_t)
                    log_t = g_tick;
                else if (g_tick - log_t >= 10000u) {
                    double load = (double)(g_snd_busy - busy_seen) / (double)SDL_GetPerformanceFrequency() /
                                  ((g_tick - log_t) / 1000.0) * 100.0;
                    r36_log("[audio] underruns %u (+%u), load %.1f%% of a core, ring %u frames", g_underruns,
                            g_underruns - und_seen, load, ring_fill());
                    log_t = g_tick, und_seen = g_underruns, busy_seen = g_snd_busy;
                }
            }
        }
        SDL_AtomicSet(&g_snd_run, 0);
        if (th)
            SDL_WaitThread(th, 0);
    }
    r36_log("quitting: %u underruns", g_underruns);
    wav_out_stop(0);
    autosave_now("ON QUIT", 1);
    state_resume_save();
    if (g_adev)
        SDL_CloseAudioDevice(g_adev);
    prefs_save();
    SDL_Quit();
    if (g_restart) {                                     /* a fresh start: a slot or a pack loaded */
        r36_log("restart");
        execv(g_self, g_argv);
        r36_log("restart failed: %s", strerror(errno));
    }
    return 0;
}
