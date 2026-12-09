/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: MIDI in from a controller (part of main.c's unity build). Linux's raw MIDI device (/dev/snd/midiC*D*,
 * no ALSA library: the bytes as they come), looked for every 2 s while there is none, so a controller can be plugged
 * in at any time; CHOPPAH_MIDI_DEV names another file (a FIFO for tests). A message learnt on the MIDI MAPPING page
 * does its action (input.c's mm[]); every other one goes to CHOPPAH as the FM-1's USB MIDI, so its own map (GLOBAL >
 * MIDI: slices on notes 48-63, K1-K4 on CC 20-23, the clock, ...) works as on the FM-1. */
#include <fcntl.h>

static int midi_fd = -1;
static char midi_name[64] = "";
static uint32_t midi_scan_t;
static uint8_t midi_st, midi_d[2], midi_nd, midi_sx;   /* the parser: running status, data so far, in a SysEx */
static uint8_t midi_last[3];                          /* the last channel message (the page shows it) */
static uint32_t midi_last_t;

static int mp_learning(void);
static void mp_learned(int type, int ch, int num);

static void midi_close(void)
{
    if (midi_fd >= 0) {
        close(midi_fd);
        r36_log("[midi] %s gone", midi_name);
    }
    midi_fd = -1;
    midi_name[0] = 0;
}
static void midi_open(void)
{
    const char *env = getenv("CHOPPAH_MIDI_DEV");
    char p[64];
    int c, d;
    if (env && *env) {
        if (!strcmp(env, "none"))
            return;
        if ((midi_fd = open(env, O_RDONLY | O_NONBLOCK)) >= 0)
            snprintf(midi_name, sizeof midi_name, "%s", strrchr(env, '/') ? strrchr(env, '/') + 1 : env);
        return;
    }
    for (c = 0; c < 8 && midi_fd < 0; c++)
        for (d = 0; d < 4 && midi_fd < 0; d++) {
            snprintf(p, sizeof p, "/dev/snd/midiC%dD%d", c, d);
            if ((midi_fd = open(p, O_RDONLY | O_NONBLOCK)) >= 0) {
                FILE *f;
                char id[48] = "";
                snprintf(p, sizeof p, "/proc/asound/card%d/id", c);
                if ((f = fopen(p, "r"))) {
                    if (fgets(id, sizeof id, f))
                        id[strcspn(id, "\r\n")] = 0;
                    fclose(f);
                }
                snprintf(midi_name, sizeof midi_name, "%s", id[0] ? id : "USB MIDI");
                for (char *q = midi_name; *q; q++)
                    *q = (char)(*q >= 'a' && *q <= 'z' ? *q - 32 : *q);
            }
        }
    if (midi_fd >= 0)
        r36_log("[midi] in: %s", midi_name);
}

static void midi_to_choppah(uint8_t st, uint8_t d1, uint8_t d2)   /* the FM-1's USB MIDI in (plat_host.c's queue) */
{
    uint32_t cin = st >= 0xF0u ? 0x0Fu : st >> 4u;
    min_q[mi_w % MQ] = (cin | (uint32_t)st << 8 | (uint32_t)d1 << 16 | (uint32_t)d2 << 24) & ~0xF0u;
    min_port[mi_w++ % MQ] = PORT_USB;
}
static void midi_msg(uint8_t st, uint8_t d1, uint8_t d2)
{
    int i, type = 0, ch = st & 15, on = 0;
    if (st >= 0xF0u) {                   /* the clock, start, stop: CHOPPAH's */
        midi_to_choppah(st, d1, d2);
        return;
    }
    if ((st & 0xF0u) == 0x90u || (st & 0xF0u) == 0x80u)
        type = MM_NOTE, on = (st & 0xF0u) == 0x90u && d2;
    else if ((st & 0xF0u) == 0xB0u)
        type = MM_CC, on = d2 >= 64u;
    midi_last[0] = st, midi_last[1] = d1, midi_last[2] = d2;
    midi_last_t = SDL_GetTicks() | 1u;
    if (type && mp_learning()) {         /* the page listens: a note down or a CC moved is what it learns */
        if (type == MM_CC || on)
            mp_learned(type, ch, d1);
        return;
    }
    for (i = 0; type && i < n_mm; i++) {
        mmap_t *m = &mm[i];
        if (m->type != type || m->ch != ch || m->num != d1)
            continue;
        if (m->a.k == AK_ENC && !m->a.d) {   /* a knob that follows the CC: the change, in the encoder's steps */
            if (m->last >= 0 && d2 != m->last && !ui_mode)
                enc_step(m->a.a, (int)d2 - m->last);
            m->last = d2;
        } else if (on && !m->held) {
            m->held = 1;
            if (ui_mode && m->a.k != AK_MENU)
                return;
            act_down(m->a);
        } else if (!on && m->held) {
            m->held = 0;
            act_up(m->a);
        }
        return;
    }
    midi_to_choppah(st, d1, d2);
}
static void midi_byte(uint8_t b)
{
    static const uint8_t LEN[8] = {2, 2, 2, 2, 1, 1, 2, 0};   /* 8n..En's data bytes */
    if (b >= 0xF8u) {                    /* realtime: anywhere, even inside another message */
        midi_msg(b, 0, 0);
        return;
    }
    if (b == 0xF0u) {
        midi_sx = 1;
        return;
    }
    if (b >= 0x80u) {
        midi_sx = 0;
        midi_nd = 0;
        midi_st = b >= 0xF0u ? 0u : b;   /* (system common: not kept; F7 ends a SysEx) */
        return;
    }
    if (midi_sx || !midi_st)
        return;
    midi_d[midi_nd++] = b;
    if (midi_nd >= LEN[(midi_st >> 4) & 7u]) {
        midi_msg(midi_st, midi_d[0], midi_nd > 1 ? midi_d[1] : 0);
        midi_nd = 0;                     /* (running status: the next data bytes reuse it) */
    }
}
static void midi_poll(void)                       /* each pass of the main loop, the FM-1 held */
{
    uint8_t buf[256];
    ssize_t n, i;
    if (midi_fd < 0) {
        if (SDL_GetTicks() - midi_scan_t >= 2000u || !midi_scan_t) {
            midi_scan_t = SDL_GetTicks() | 1u;
            midi_open();
        }
        return;
    }
    while ((n = read(midi_fd, buf, sizeof buf)) > 0)
        for (i = 0; i < n; i++)
            midi_byte(buf[i]);
    if (n == 0 && getenv("CHOPPAH_MIDI_DEV"))
        return;                          /* (a FIFO with no writer: nothing yet) */
    if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
        midi_close();                    /* (unplugged) */
}
static void midi_test(const char *hex)            /* the test script's "midi=90 3C 7F" */
{
    char *e;
    long v;
    while (*hex && (v = strtol(hex, &e, 16), e != hex)) {
        midi_byte((uint8_t)v);
        hex = e;
    }
}
static const char *choppah_midi(int type, int num)  /* what CHOPPAH's own MIDI map does with it ("" nothing) */
{
    static char t[32];
    t[0] = 0;
    if (type == MM_NOTE) {
        if (num >= 48 && num <= 63)
            snprintf(t, sizeof t, "SLICE %d", num - 47);
        else if (num >= 64 && num <= 74)
            snprintf(t, sizeof t, "PAD %d", num - 63);
        else if (num == 36 || num == 38 || num == 42 || num == 39)
            snprintf(t, sizeof t, "%s", num == 36 ? "KICK" : num == 38 ? "SNARE" : num == 42 ? "HAT" : "PERC");
        else if (num >= 24 && num <= 35)
            snprintf(t, sizeof t, "BREAK %d", num - 23);
    } else if (type == MM_CC) {
        if (num >= 20 && num <= 23)
            snprintf(t, sizeof t, "K%d", num - 19);
        else if (num >= 24 && num <= 39)
            snprintf(t, sizeof t, "AN FX SLOT'S KNOB");
    }
    return t;
}
