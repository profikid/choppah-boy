/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: what a controller's MIDI plays when the MIDI MAPPING page hasn't learnt it (part of main.c's unity build):
 * notes 48-63 the slices, 64-74 the pads, 24-35 the breaks, the General MIDI drums the roles, CC 20-23 the knobs, the
 * clock and the transport (GLOBAL > MIDI > CLOCK IN). midi.c reads the port and hands each message to midi_in. */
#define MIDI_SLICE0 48u                  /* C3: slice 1 */
#define MIDI_PAD0 64u                    /* E4: black key 1 (to D5: black key 11) */
#define MIDI_BRK0 24u                    /* C1: break 1 (to B1: break 12) */
#define CC_K1 20u                        /* CC 20..23: K1..K4 turned (by as much as the value moves) */
#define CC_FX0 24u                       /* CC 24..39: the chain's slots 1..4, each SET 1, SET 2, SET 3, MIX */
#define CC_FX4 102u                      /* CC 102..109: slots 5 and 6, the same (A-49i: 40..47 were taken) */
/* for a controller whose encoders and buttons send CC only (issue #6: a JAMJUM JP-1's): */
#define CC_BRK 40u                       /* CC 40: the break by the value, 0..127 over the breaks */
#define CC_PAT 41u                       /* CC 41: the pattern, 0..127 over the 16 */
#define CC_BRK_STEP 42u                  /* CC 42 / 43: the next break / pattern (64..127) or the one before (0..63) */
#define CC_PAT_STEP 43u
#define CC_PLAY 44u                      /* CC 44: PLAY, pressed as the value goes to 64..127 */
#define CC_PAD0 50u                      /* CC 50..60: black keys 1..11, held while 64..127 */
static uint32_t midi_pad_held, midi_pad_down;   /* black keys by note (bit i: key i): held, and pressed since the
                                          * last frame (so a note shorter than a frame still presses the key) */
static int32_t midi_enc[4];              /* K1..K4 turned by CC 20..23 since the last frame */
static uint8_t cc_in[4];                 /* their last value + 1 (0: none yet) */
static uint8_t midi_play_ask;            /* PLAY from MIDI (CC 44, MMC), for input(): 1 pressed, 2 play, 3 stop */
static uint8_t cc_play_was;              /* CC 44's last value (a press is its rise past 64) */
static int midi_ch_ok(uint32_t st) { return !set.midi_ch || (st & 15u) + 1u == set.midi_ch; }
static void midi_cc(uint32_t c, uint32_t v)   /* a CC in: K1..K4 turned, or a chain slot's setting */
{
    if (c >= CC_K1 && c < CC_K1 + 4u) {
        uint32_t i = c - CC_K1;
        if (cc_in[i])                    /* (the first only says where the fader is) */
            midi_enc[i] += (int32_t)v - (int32_t)(cc_in[i] - 1u);
        cc_in[i] = (uint8_t)(v + 1u);
    } else if (c >= CC_FX0 && c < CC_FX0 + 16u)
        midi_fx_cc(c - CC_FX0, v);
    else if (c >= CC_FX4 && c < CC_FX4 + 4u * (BRK_FX_SLOTS - BRK_FX_SAVED))
        midi_fx_cc(16u + c - CC_FX4, v);
    else if (c == CC_BRK && n_breaks) {   /* (an encoder sweeping: only a change of break asks) */
        uint32_t i = v * n_breaks / 128u;
        if (i != set.brk)
            break_ask(i);
    } else if (c == CC_PAT) {
        int32_t want = (int32_t)(v * NPAT / 128u), cur = pat_next >= 0 ? pat_next : set.pattern;
        if (want != cur)
            pattern_go(want);
    } else if (c == CC_BRK_STEP)
        break_turn(v >= 64u ? 1 : -1);
    else if (c == CC_PAT_STEP)
        pattern_pick(v >= 64u ? 1 : -1);
    else if (c == CC_PLAY) {
        if (v >= 64u && cc_play_was < 64u)
            midi_play_ask = 1u;
        cc_play_was = (uint8_t)v;
    } else if (c >= CC_PAD0 && c < CC_PAD0 + 11u) {   /* the black keys, held as the notes 64..74 hold them */
        uint32_t b = 1u << (c - CC_PAD0);
        if (v >= 64u) {
            midi_pad_down |= b & ~midi_pad_held;
            midi_pad_held |= b;
        } else
            midi_pad_held &= ~b;
    }
}
static void midi_pc(uint32_t n)          /* program change in: 0..15 the pattern, 16..31 the break */
{
    if (n < NPAT)
        pattern_go((int32_t)n);
    else if (n - 16u < n_breaks && n >= 16u)
        break_ask(n - 16u);
}
static uint8_t rc_from_midi;             /* what is played now came in by MIDI (REC's SOURCE: recorder.c) */
static volatile uint8_t count_click;     /* REC's count-in: the metronome's level while it counts (0: set.click's) */
#define EXT_FIT 24u                     /* one beat: refresh tempo twice as often */
#define EXT_FIT0 12u                     /* the first tempo (none yet, or the clock was gone): from half a beat, so a
                                          * clock that only runs while its host plays is followed from the start */
static volatile uint32_t sync_n24, sync_t24;
static volatile uint8_t sync_c;
static uint8_t sync_seen;
static struct {
    uint8_t i;
    uint32_t last, n, prev24, anchor24;
    float bpm;
    uint16_t spp;
    uint8_t fit_n, run, cont, pend;
} ext;
/* Average one two-beat window from its first and last hardware timestamps. Phase is corrected
 * on the incoming tick itself, independent of when the main loop reads the MIDI queue. */
static int ext_fit(uint32_t t24, float *bpm, float *at)
{
    uint32_t elapsed = t24 - ext.anchor24;
    uint32_t intervals = (uint32_t)ext.fit_n - 1u;
    if (ext.fit_n < (ext.bpm > 0.0f ? EXT_FIT : EXT_FIT0) || !elapsed)
        return 0;
    *bpm = (float)intervals * 60000000.0f / (float)elapsed;
    *at = 0.0f;
    return 1;
}
static int ext_active(void)
{
    return set.clk_in && ext.i && now_ms() - ext.last < 500u;
}
static void transport(int on, int restart)   /* PLAY: with a clock already running, in on its next tick */
{
    if (!on)
        ext.pend = 0u;
    if (on && !restart && !ext.run && ext_active()) {
        ext.pend = 1u;
        return;
    }
    ext.pend = 0u;
    if (restart)
        brk_reset_ctx(eng);
    else
        brk_play_ctx(eng, on);
}
static void clock_start(void)
{
    ext.pend = 0u;
    ext.run = 1u;
    brk_play_ctx(eng, 0);
    brk_play_ctx(eng, 1);
}
static void clock_tick(uint32_t t)       /* one of the 24 a beat */
{
    float bpm, at;
    uint32_t t24 = ticks24();
    if (ext.i && (t24 - ext.prev24 > 250u * 24000u || t - ext.last > 2000u)) {
        ext.i = ext.fit_n = ext.run = ext.cont = 0u;
        ext.bpm = 0.0f;                  /* (the clock was gone: its tempo learnt again, quickly) */
    }
    if (!ext.fit_n)
        ext.anchor24 = t24;
    ext.prev24 = t24;
    ext.fit_n++;
    if (ext.i < 255u)
        ext.i++;
    ext.last = t;
    if (ext_fit(t24, &bpm, &at) && bpm >= 40.0f && bpm <= 300.0f) {
        float want;
        uint16_t tempo_x10;
        ext.fit_n = 0u;
        ext.bpm = ext.bpm > 0.0f ? ext.bpm + (bpm - ext.bpm) * 0.35f : bpm;
        want = set.clk_x2 ? ext.bpm * 2.0f : ext.bpm;
        tempo_x10 = (uint16_t)(want * 10.0f + 0.5f);
        if (tempo_x10 != set.tempo_x10) {
            brk_tempo_ctx(eng, want);
            brk_fx_tempo_ctx(eng_fx, want);
            set.tempo_x10 = tempo_x10;
        }
    } else if (ext.fit_n >= (ext.bpm > 0.0f ? EXT_FIT : EXT_FIT0))
        ext.fit_n = 0u;
    if (!ext.run && ext.i >= 2u) {       /* PLAY pressed while it ran: in here; playing already: from where it is */
        brk_status_t bs;
        brk_status_ctx(eng, &bs);
        if (ext.pend) {
            ext.n = ext.cont = 0u;
            clock_start();
        } else if (bs.playing && bs.steps) {
            ext.n = (bs.steps * 6u + (uint32_t)(bs.phase * 6.0f + 0.5f)) >> set.clk_x2;
            ext.run = 1u;
        }
    }
    if (ext.run) {
        if (ext.cont && ext.n % 6u == 0u)
            ext.cont--;
        sync_n24 = ext.n << set.clk_x2;  /* (the sound thread pulls the engine's clock to it: sound_block) */
        sync_t24 = t24;
        sync_c++;
        ext.n++;
    }
}
static void midi_in(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t kind = st & 0xF0u, on = kind == 0x90u && d2;
    if (st < 0x80u || (st < 0xF0u && !midi_ch_ok(st)))
        return;
    rc_from_midi = (uint8_t)(st < 0xF0u);   /* (what it plays is MIDI's, for REC's SOURCE) */
    if (kind == 0xB0u || kind == 0xC0u) {
        rc_midi_moves(0);
        if (kind == 0xB0u)
            midi_cc(d1, d2);
        else
            midi_pc(d1);
        rc_midi_moves(1);
    } else if (kind == 0x90u || kind == 0x80u) {
        if (on && d1 >= MIDI_BRK0 && d1 < MIDI_BRK0 + 12u && d1 - MIDI_BRK0 < n_breaks) {
            rc_midi_moves(0);
            break_ask(d1 - MIDI_BRK0);
            rc_midi_moves(1);
        }
        if (d1 >= MIDI_SLICE0 && d1 < MIDI_SLICE0 + 16u)
            rc_key_vel((int)(d1 - MIDI_SLICE0), (int)on, on ? (d2 * 16u + 126u) / 127u : 16u);
        else if (d1 >= MIDI_PAD0 && d1 < MIDI_PAD0 + 11u) {
            uint32_t b = 1u << (d1 - MIDI_PAD0);
            midi_pad_held = on ? midi_pad_held | b : midi_pad_held & ~b;
            midi_pad_down |= on ? b : 0u;
        } else if (on && d1 >= 36u && d1 <= 46u && (0x55Fu >> (d1 - 36u) & 1u))
            rc_role(d1 == 36u ? ROLE_KICK : d1 == 38u || d1 == 40u ? ROLE_SNARE
                    : d1 == 37u || d1 == 39u ? ROLE_PERC : ROLE_HAT);
    }
    rc_from_midi = 0u;
    if (!set.clk_in)
        return;
    if (st == 0xF8u)
        clock_tick(now_ms());
    else if (st == 0xF2u)
        ext.spp = (uint16_t)(d1 | d2 << 7);
    else if (st == 0xFAu || st == 0xFBu) {
        ext.n = st == 0xFBu ? ext.spp * 6u : 0u;
        ext.cont = (uint8_t)(st == 0xFBu && ext.spp ? 2u : 0u);
        if (st == 0xFAu)
            ext.spp = 0u;
        clock_start();
    } else if (st == 0xFCu) {
        ext.pend = ext.run = 0u;
        brk_play_ctx(eng, 0);
    }
}
