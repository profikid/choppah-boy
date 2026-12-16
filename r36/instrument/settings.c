/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the settings, as they are saved (0.5's layout, which only grows at its end), and into the engine.
 * (Part of main.c's unity build.) */
#include <stddef.h>
/* ------------------------------------------------------------------ settings --- */
#define NPFX 11u                         /* the ARP page's black keys: an effect slot each */
#define SET_MAGIC 0x37504843u            /* "CHP7" (the soundboard gone, the drums and patterns in): another magic
                                          * loads defaults */
/* From CHP7 on the settings only grow at the end: a shorter save (an older firmware's) loads into the front and the
 * fields after it keep their defaults (SET_SIZE_MIN: CHP7's size; an append keeps it). A change that isn't an append
 * needs a new magic (and loses the saves). */
typedef struct {
    uint32_t magic;
    uint16_t tempo_x10;                  /* 400..3000 */
    int8_t pitch;                        /* semitones */
    uint8_t swing;                       /* 50..75 % */
    brk_gen_t gen;
    brk_fx_t fx;
    uint8_t brk;                         /* the break: 0 the synthesised one, 1.. the bank's slots */
    uint8_t clk_in;                      /* MIDI clock in: 0 off, 1 follow (the tempo, start / stop) */
    uint8_t clk_out;                     /* MIDI clock out: 0 off, 1 on (24 a beat while playing, start / stop) */
    uint8_t ble_off;                     /* Bluetooth MIDI: 0 on (the default), 1 off */
    uint8_t midi_to;                     /* where MIDI goes: 0 USB and Bluetooth, 1 USB, 2 Bluetooth */
    uint8_t pitch_keep;                  /* pitch: 1 KEEP LENGTH (granular; the default), 2 SPEED (repitch) */
    uint8_t grain_ms;                    /* its grains, 10..80 ms */
    uint8_t gate;                        /* how much of each slice sounds, 5..100 % (100: off) */
    uint8_t snap;                        /* where a key lands while playing: SNAP_SL index + 1 */
    uint8_t brk_level;                   /* the MIXER's BREAK fader, 0..100 % */
    uint8_t drums_chain;                 /* (the drums' route through the FX chain or around it: gone with them, the
                                          * lanes playing the break itself; unused) */
    uint8_t pattern;                     /* the pattern playing, 0..NPAT-1 (patterns: their own store object) */
    uint8_t bta_on;                      /* (Bluetooth audio out's on byte, PRD A-72: gone 21 Nov 2026, kept so older
                                          * saves keep their size; unused) */
    uint8_t bta_rsv;                     /* (the SBC coding's byte: it was a knob once, but the knob is gone; the byte
                                          * stays, so older saves keep their size) */
    uint8_t click;                       /* the metronome's click (TAP K4): its level, 0 (off) .. 100 %, on each beat
                                          * while playing (was a spare byte: older saves have it off) */
    uint8_t rsv;
    brk_padset_t pads;                   /* the pads' own settings (K1-K4 while a pad is held) */
    brk_keyset_t keys[BRK_KEYS];         /* each white key's loop: length, pitch, start, mode (K1-K4 while held) */
    brk_slicefx_t slx[BRK_KEYS];         /* each slice's own effect and level (a key held, FX: its other layer) */
    uint8_t rsv_kick[136];               /* (the synthesised kick's settings, PRD K-*: gone with MATHCORE M0, 22 Nov
                                          * 2026; their bytes kept, older saves still load, never read) */
    uint8_t rsv_perc[52];                /* (the synthesised snare's and hat's, PRD K-10: the same) */
    uint8_t rsv2[8];                     /* (v0.52's fills, gone; their bytes kept: older saves still load) */
    uint8_t rsv3[20];                    /* (3 Nov 2026's overlay effects, PRD B-52, gone 8 Nov 2026: their bytes kept) */
    /* (appended 4 Nov 2026: MB COMP's detail per FX slot, PRD A-49a; it moves with its slot) */
    brk_mbc_t mbc[BRK_FX_SAVED];
    /* (appended 4 Nov 2026: every slot's extras, its MORE and MOD pages, PRD A-49b; they move with their slot) */
    brk_fxx_t fxx[BRK_FX_SAVED];
    /* (appended 8 Nov 2026: the ARP page's black keys, each an effect slot, PRD B-55) */
    brk_fxslot_t pfx[NPFX];
    brk_fxx_t pfxx[NPFX];
    /* (appended 13 Nov 2026: GLOBAL's CHANNEL part, PRD A-72..A-74, A-77; 0 = OMNI, nothing out: older saves too) */
    uint8_t midi_ch;                     /* the channel notes, CC and program changes come in on (and go out on):
                                          * 0 any (out: 1), 1..16 that one */
    uint8_t midi_out;                    /* MO_*: what goes out besides the clock */
    uint8_t rsv4[2];
    /* (appended 21 Nov 2026: the split, PRD S-030, GLOBAL's SPLIT part; 0 = off, older saves too) */
    uint8_t split;                       /* 1: the break is two: bar 1 of break A (brk), bar 2 of break B */
    uint8_t split_b;                     /* break B: its number + 1 (0: the break after A) */
    uint8_t split_bars;                  /* bit 0: A's second bar, bit 1: B's second bar (0: their first) */
    uint8_t rsv5;
    /* (appended 22 Nov 2026) */
    uint8_t lane_level;                  /* the MIXER's OVERLAY fader, 0..100 % (24 Nov 2026, PRD_PACKS PO-003; the LANES
                                          * fader of the first MATHCORE build before: its byte, its default 100) */
    uint8_t ov_route;                    /* the overlay through the FX chain (0) or around it (1) (PO-005) */
    uint8_t rsv_mc[2];
    uint8_t rsv_mc2[4];                  /* (MATHCORE's macros until 6 Dec 2026; reserved) */
    /* (appended 26 Nov 2026: the layer; older saves get the defaults) */
    uint8_t ly_lv;                       /* GLOBAL's LAYER: loop voices, 1..2 (LY-053: 1, the fallback) */
    uint8_t ly_sv;                       /* shot voices, 1..4 (3) */
    uint8_t shot_level;                  /* the MIXER's SEL + K2: the shots' level, 0..100 % */
    uint8_t ly_hold;                     /* a loop key held this long (x 10 ms) plays while held; shorter: a tap */
    /* (appended 30 Nov 2026: the split's MODE and break B's own settings, PRD S-035..S-040; older saves: BAR, B
     * fitted as before, at 0 st and 0 dB) */
    uint8_t split_mode;                  /* SPM_*: how A and B share the loop, with the split on (0 BAR: as 1.5) */
    uint8_t split_opt;                   /* the mode's option (SEL + K1): BEAT's grid, ROLES' roles, PHRASE's bars,
                                          * ROULETTE's every n bars */
    uint8_t split_tempo;                 /* SPT_*: B fitted to A's bar (0), keeping its pitch, the middle, B leading */
    int8_t split_pitch;                  /* B's pitch, -12..12 semitones */
    int8_t split_gain;                   /* B's level, -12..6 dB; SPG_AUTO: matched to A's */
    uint8_t split_rsv[3];
    uint8_t transition_fill;             /* selected CUT one-shot for break transitions; 0xFF: no fill */
    /* (appended 1 Dec 2026 for 2.0's fills, removed 6 Dec 2026: their bytes kept, as they were laid out, so older
     * saves still load) */
    uint32_t rsv_fill_id;
    uint8_t rsv_fills[4];
    /* (appended 1 Dec 2026, 1.10: HALF SPEED's MODE and the GLITCH pad, PRD 8.1a; older saves: HALF, GLITCH at 1/8
     * over a bar, 60 %, pattern 1) */
    uint8_t half_mode;                    /* HALF SPEED: 0 HALF, 1 DOUBLE (the pads' dbl_ settings) */
    uint8_t glt_grid;                     /* GLITCH's parts: 0 1/16, 1 1/8, 2 1/4 */
    uint8_t glt_bars;                     /* its pattern: 0 one bar, 1 two */
    uint8_t glt_amount;                   /* the parts treated, 0..100 % */
    uint8_t glt_var;                      /* the pattern, 1..99 */
    int8_t half_pitch;                    /* HALF SPEED's HALF-mode pitch, -12..+12 semitones (was reserved) */
    uint8_t glt_rsv[2];                    /* the remaining reserved GLITCH bytes */
    /* (appended 2 Dec 2026: the chain's slots 5 and 6, PRD A-49i, each with its MB COMP detail and its extras; older
     * saves: both empty) */
    brk_fxslot_t fx_ext[BRK_FX_SLOTS - BRK_FX_SAVED];
    brk_mbc_t mbc_ext[BRK_FX_SLOTS - BRK_FX_SAVED];
    brk_fxx_t fxx_ext[BRK_FX_SLOTS - BRK_FX_SAVED];
    /* (appended 2 Dec 2026: RANDOM's MODE, PRD 8.1a; older saves: SHUFFLE, DRIFT +-2, TWIST 50 %) */
    uint8_t rnd_mode;                    /* RND_*: SHUFFLE, DRIFT, TWIST */
    uint8_t rnd_range;                   /* DRIFT's RANGE: +-1 .. +-BRK_RND_RANGE slices */
    uint8_t rnd_twist;                   /* TWIST's chance a rolled step is twisted, 0..100 % */
    uint8_t rnd_rsv;
    /* (appended 2 Dec 2026: ROUTE, PRD 8.5, LFO's second part; older saves: everything in at slot 1, LOOPS and SHOTS
     * at WET 100 % or 0 % as GROOVE's OVL ROUTE had them, no sends, the DJ filter on BREAK) */
    uint8_t rt_at[BRK_SRC];              /* each source's slot, 0..5: BREAK, (FILLS: unused), LOOPS, SHOTS */
    uint8_t rt_wet[BRK_SRC];             /* its share through the chain, 0..100 % (0: AROUND) */
    uint8_t rt_send[BRK_SRC];            /* its throw into the chain's DELAY and REVERB, 0..100 % */
    uint8_t rt_dj;                       /* bit s: source s through the DJ filter */
    uint8_t rsv_fill_level;              /* (the MIXER's FILLS fader until 6 Dec 2026: the fills are gone) */
    uint8_t pads_level;                  /* MASTER's PADS: the black keys' effects, 0..100 % */
    int8_t out_db;                       /* MASTER's OUT: a trim into the limiter, -12 .. +6 dB */
    /* (appended 7 Dec 2026: EDIT's REC item; older saves: what was recorded before, the
     * panel and MIDI, a new take, every lane, no count-in) */
    uint8_t rec_src;                     /* RS_*: what is recorded: BOTH, the PANEL, MIDI (the rest still plays) */
    uint8_t rec_mode;                    /* RM_*: NEW (a take), MERGE (overdub adds), REPLACE (overdub replaces) */
    uint8_t rec_lanes;                   /* RL_ALL, RL_FOCUS (EDIT's lane in focus), or one lane (RL_FOCUS + lane) */
    uint8_t rec_count;                   /* the count-in: 0 none, 1 or 2 bars of clicks */
    /* (appended 7 Dec 2026: GLOBAL's LINK, another CHOPPAH over Bluetooth; older saves: none, no reconnecting) */
    uint8_t link_auto;                   /* reconnect to link_name at power-on and when the link is lost */
    char link_name[15];                  /* the device last linked to, as it advertises (cut to 14) */
    /* (appended 7 Dec 2026: CLOCK IN x2, PRD M-008; older saves: the clock as it comes) */
    uint8_t clk_x2;                      /* an outside clock followed twice as fast */
} settings_t;
#define SET_SIZE_MIN offsetof(settings_t, rsv2)   /* the shortest save that loads: CHP7's first size */
_Static_assert(offsetof(settings_t, rsv2) == 524u && offsetof(settings_t, mbc) == 552u && sizeof(settings_t) <= 3840u,
               "the settings' layout is the save format: 0.5's saves load into the same places");
static settings_t set;
/* chain slot k (0..BRK_FX_SLOTS-1) in the settings, its MB COMP detail and its extras: the first four where they
 * always were, 5 and 6 at the settings' end (A-49i) */
static brk_fxslot_t *chs(uint32_t k)
{
    k %= BRK_FX_SLOTS;
    return k < BRK_FX_SAVED ? &set.fx.slot[k] : &set.fx_ext[k - BRK_FX_SAVED];
}
static brk_mbc_t *chm(uint32_t k)
{
    k %= BRK_FX_SLOTS;
    return k < BRK_FX_SAVED ? &set.mbc[k] : &set.mbc_ext[k - BRK_FX_SAVED];
}
static brk_fxx_t *chx(uint32_t k)
{
    k %= BRK_FX_SLOTS;
    return k < BRK_FX_SAVED ? &set.fxx[k] : &set.fxx_ext[k - BRK_FX_SAVED];
}
static uint8_t set_dirty;                /* changed since SAVE */
static uint32_t glt_word(void)           /* GLITCH's settings as the engine's word (brk_glitch) */
{
    return (uint32_t)(set.glt_grid % BRK_GLT_GRIDS) |
           (uint32_t)(set.glt_amount > 100u ? 100u : set.glt_amount) << 16 |
           (uint32_t)(set.glt_var ? set.glt_var : 1u) << 24;
}
static uint32_t rnd_word(void)           /* RANDOM's MODE as the engine's word (brk_random) */
{
    uint32_t r = set.rnd_range;
    return (uint32_t)(set.rnd_mode % BRK_RND_MODES) | (r < 1u ? 1u : r > BRK_RND_RANGE ? BRK_RND_RANGE : r) << 8 |
           (uint32_t)(set.rnd_twist > 100u ? 100u : set.rnd_twist) << 16;
}
static void settings_defaults(void)
{
    uint32_t k;
    uint8_t *z = (uint8_t *)&set;
    for (k = 0; k < sizeof set; k++)     /* (every field: no leftovers from a save that didn't load) */
        z[k] = 0u;
    set.magic = SET_MAGIC;
    set.tempo_x10 = 1700u;               /* jungle tempo */
    set.swing = 50u;
    set.gen.anchor = 0.7f;
    set.gen.roll = 0.3f;
    set.gen.fill = 0.5f;
    set.gen.phrase_bars = 4u;
    brk_fx_defaults(&set.fx);
    {   /* the chain and the DUB pad as 0.5 had them (the SDK's own start empty and louder): four effects ready, bypassed.
         * A take keeps only what differs from these, so they don't change */
        static const uint8_t CHAIN[BRK_FX_SAVED] = {FXT_CRUNCH, FXT_FILTER, FXT_FLANGER, FXT_RING};
        for (k = 0; k < BRK_FX_SAVED; k++)
            brk_fx_slot_defaults(&set.fx.slot[k], CHAIN[k]);
        set.fx.dub_fb = 0.6f, set.fx.dub_tone = 0.5f, set.fx.dub_mix = 0.6f;
    }
    set.pitch_keep = 1u;
    set.grain_ms = 30u;
    set.gate = 100u;
    set.snap = 5u;                       /* 1 slice */
    set.brk_level = 100u;
    set.drums_chain = 1u;
    set.lane_level = 100u;
    set.ly_lv = 1u;
    set.ly_sv = 3u;
    set.shot_level = 100u;
    set.ly_hold = 25u;
    set.transition_fill = 0xFFu;
    set.half_mode = 0u;
    set.glt_grid = 1u;
    set.glt_bars = 0u;
    set.glt_amount = 60u;
    set.glt_var = 1u;
    set.rnd_mode = RND_SHUFFLE;
    set.rnd_range = 2u;
    set.rnd_twist = 50u;
    for (k = 0; k < BRK_SRC; k++)        /* ROUTE: all in at slot 1, all through (as before ROUTE) */
        set.rt_wet[k] = 100u;
    set.rt_dj = 3u;                      /* (the DJ filter on the break and its fills, as before) */
    set.pads_level = 100u;
    brk_padset_defaults(&set.pads);
    for (k = 0; k < BRK_KEYS; k++) {
        brk_keyset_defaults(&set.keys[k]);
        brk_slicefx_defaults(&set.slx[k]);
    }
    for (k = BRK_FX_SAVED; k < BRK_FX_SLOTS; k++)   /* 5 and 6: empty */
        brk_fx_slot_defaults(chs(k), FXT_EMPTY);
    for (k = 0; k < BRK_FX_SLOTS; k++) {
        brk_mbc_defaults(chm(k));
        brk_fxx_defaults(chx(k), chs(k)->type);
    }
    {   /* the ARP page's keys: three filters (low, band, high), crunch, drive, ring mod, flanger, a gate, an EQ (the lows up, the highs off),
         * a delay and a reverb throw */
        static const uint8_t T[NPFX] = {FXT_FILTER, FXT_FILTER, FXT_FILTER, FXT_CRUNCH, FXT_DRIVE, FXT_RING,
                                        FXT_FLANGER, FXT_TREMOLO, FXT_EQ, FXT_DELAY, FXT_REVERB};
        static const float P[NPFX][4] = {{0.40f, 0.55f, 0.0f, 1.0f}, {0.62f, 0.40f, 1.0f, 1.0f},
                                         {0.60f, 0.70f, 0.5f, 1.0f}, {0.75f, 0.60f, 0.3f, 1.0f},
                                         {0.60f, 0.50f, 0.6f, 1.0f}, {0.45f, 0.30f, 0.0f, 1.0f},
                                         {0.45f, 0.80f, 0.85f, 1.0f}, {0.60f, 1.00f, 0.0f, 1.0f},
                                         {0.75f, 0.50f, 0.25f, 0.5f}, {2.0f / 7.0f, 0.60f, 0.5f, 0.8f},
                                         {0.75f, 0.40f, 0.25f, 0.6f}};
        for (k = 0; k < NPFX; k++) {
            brk_fx_slot_defaults(&set.pfx[k], T[k]);
            set.pfx[k].on = 1u;
            set.pfx[k].p[0] = P[k][0];
            set.pfx[k].p[1] = P[k][1];
            set.pfx[k].p[2] = P[k][2];
            set.pfx[k].mix = P[k][3];
            brk_fxx_defaults(&set.pfxx[k], T[k]);
        }
    }
}
static int pitch_keeps(void) { return set.pitch_keep != 2u; }   /* KEEP LENGTH unless SPEED was chosen */
/* the snap: where a white key pressed while playing lands, in slices (GLOBAL, second half, K3) */
#define SNAPS 7u
static const float SNAP_SL[SNAPS] = {0.0f, 0.125f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f};
static const char *const SNAP_NAME[SNAPS] = {"OFF", "1/8 SLICE", "1/4 SLICE", "1/2 SLICE", "1 SLICE", "2 SLICES",
                                             "4 SLICES"};
static const char *const SNAP_SHORT[SNAPS] = {"OFF", "1/8 SL", "1/4 SL", "1/2 SL", "1 SL", "2 SL", "4 SL"};
static uint32_t snap_index(void) { return set.snap && set.snap <= SNAPS ? set.snap - 1u : 4u; }
static int8_t slot_pitch;                /* the break playing's own pitch and swing (its pack's), on top of the global ones */
static uint8_t slot_swing;
static void settings_apply(void)
{
    brk_tempo_ctx(eng, (float)set.tempo_x10 * 0.1f);
    brk_pitch_ctx(eng, (float)(set.pitch + slot_pitch));
    brk_swing_ctx(eng, (float)(slot_swing ? slot_swing : set.swing) * 0.01f);
    brk_gen_ctx(eng, &set.gen);
    brk_fx_set_ctx(eng_fx, &set.fx);
    {
        uint32_t k;
        for (k = 0; k < BRK_FX_SLOTS; k++) {
            if (k >= BRK_FX_SAVED)
                brk_fx_set_ext_ctx(eng_fx, k, chs(k));
            brk_fx_set_mbc_ctx(eng_fx, k, chm(k));
            brk_fx_set_fxx_ctx(eng_fx, k, chx(k));
        }
    }
    brk_fx_tempo_ctx(eng_fx, (float)set.tempo_x10 * 0.1f);
    brk_padset_ctx(eng, &set.pads);
    brk_half_mode_ctx(eng, set.half_mode == 1u);
    if (set.half_pitch < -12 || set.half_pitch > 12)
        set.half_pitch = 0;
    brk_half_pitch_ctx(eng, set.half_pitch);
    brk_glitch_ctx(eng, glt_word());
    brk_random_ctx(eng, rnd_word());
    brk_pitch_mode_ctx(eng, pitch_keeps(), (float)(set.grain_ms ? set.grain_ms : 30u));
    brk_gate_ctx(eng, (float)(set.gate ? set.gate : 100u) * 0.01f);
    brk_snap_ctx(eng, SNAP_SL[snap_index()]);
    {
        uint32_t k;
        for (k = 0; k < BRK_KEYS; k++) {
            brk_keyset_ctx(eng, k, &set.keys[k]);
            brk_slicefx_ctx(eng, k, &set.slx[k]);
        }
    }
    dub_push();
}
static void changed(void)
{
    set_dirty = 1u;
    settings_apply();
}
