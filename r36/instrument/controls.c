/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the controls (part of main.c's unity build): what each key, button and knob does on each page, and the
 * four knobs' names and values as the screen shows them. */
/* ------------------------------------------------- HOME's parts (88..191) --- */
/* HOME is the main screen: under the waveform a slim row of its five parts (the one open lit; a part in use, its
 * name amber: the split on, a pack break's loop; SPLIT's B part named), then the part open, with
 * the rest of the screen to itself: PERFORM and GENERATOR the 16 slice blocks. SELECT walks the parts and their
 * items (SPLIT's MAIN and B); HOME again the next part; ALGORITHM the break */
#define HS_N 4u                          /* HOME's parts */
static const uint8_t HS_PG[HS_N] = {PG_HOME, PG_SPLIT, PG_GEN, PG_LOOP};
static uint32_t home_sec(void)
{
    uint32_t s;
    for (s = 0; s < HS_N - 1u && HS_PG[s] != ui.page; s++)
        ;
    return s;
}

/* tap tempo : SEL tapped in time, on any page. The tempo follows from the second tap on, the mean of the
 * last eight taps; a pause of 2 s starts a new run, and a tap far off the run's pace (under 0.7 or over 1.4 of it)
 * starts one from the tap before. A SEL that is part of a combination (SEL + ALGORITHM, + EDIT, + a knob ...) is no
 * tap: the tap counts when SEL comes up alone, at the time it went down */
static void tap_tempo(uint32_t t)
{
    char a[12], v[16];
    uint32_t n, span;
    if (ui.ntaps && t - ui.taps[(ui.ntaps - 1u) % TAPS] > 2000u)
        ui.ntaps = 0u;                   /* a pause starts a new run */
    if (ui.ntaps >= 3u) {                /* far off the run's pace: a new run from the last tap */
        uint32_t last = ui.taps[(ui.ntaps - 1u) % TAPS], m = ui.ntaps < TAPS ? ui.ntaps : TAPS;
        uint32_t avg = (last - ui.taps[(ui.ntaps - m) % TAPS]) / (m - 1u), iv = t - last;
        if (iv * 10u < avg * 7u || iv * 10u > avg * 14u) {
            ui.taps[0] = last;
            ui.ntaps = 1u;
        }
    }
    ui.taps[ui.ntaps % TAPS] = t;
    ui.ntaps++;
    ui.tap_last = t | 1u;
    a[0] = 0;
    text_cat(a, "TAP ");
    int_text((int32_t)(ui.ntaps < 99u ? ui.ntaps : 99u), a + 4);
    if (ui.ntaps < 2u) {
        say(a, "AGAIN IN TIME");
        return;
    }
    n = ui.ntaps < TAPS ? ui.ntaps : TAPS;
    span = t - ui.taps[(ui.ntaps - n) % TAPS];
    if (!span)
        return;
    n = (n - 1u) * 600000u / span;       /* BPM x 10 */
    set.tempo_x10 = (uint16_t)(n < 400u ? 400u : n > 3000u ? 3000u : n);
    changed();
    tenths_text(set.tempo_x10, v);
    text_cat(v, " BPM");
    say(a, v);
}
static void tap_or_ext(uint32_t now)     /* a tap (ENV on TAP, a white key on TAP); an outside clock has the tempo */
{
    if (ext_active())
        say("TEMPO", "EXT CLOCK");
    else
        tap_tempo(now);
}
static void tap_knob(int k, int32_t d)   /* TAP: K1 the tempo, K2 finer, K3 half or double */
{
    char t[16];
    int32_t v = set.tempo_x10;
    if (k != EN_K4 && ext_active()) {
        say("TEMPO", "EXT CLOCK");
        return;
    }
    if (k == EN_K1)
        v += d * 10;
    else if (k == EN_K2)
        v += d;
    else if (k == EN_K3)
        v = d > 0 ? v * 2 : v / 2;
    else {                               /* K4: the metronome's click, its level: 0 off .. 100 % */
        set.click = (uint8_t)clamp((int32_t)set.click + d * 5, 0, 100);
        changed();
        if (set.click)
            say_int("CLICK", set.click, "%");
        else
            say("CLICK", "OFF");
        return;
    }
    set.tempo_x10 = (uint16_t)clamp(v, 400, 3000);
    changed();
    tenths_text(set.tempo_x10, t);
    say("BPM", t);
}
static void knob_turn(int k, int32_t d)
{
    brk_fx_t *f = &set.fx;
    if (ui.page == PG_ARP) {             /* the shown black key's effect */
        fx_knob_turn(fxk(), k - EN_K1, d);
        return;
    }
    if (ui.page == PG_TAP) {
        tap_knob(k, d);
        return;
    }
    if (ui.page == PG_GLOBAL) {
        global_turn(k - EN_K1, d);
        return;
    }
    if (ui.page == PG_SPLIT) {
        split_turn(k - EN_K1, d);
        return;
    }
    if (ui.page == PG_LOOP) {
        loop_turn(k - EN_K1, d);
        return;
    }
    if (ui.page == PG_SEQ) {
        seq_turn(k - EN_K1, d);
        return;
    }
    if (ui.page == PG_EDIT) {
        ed_turn(k - EN_K1, d);
        return;
    }
    if (ui.page == PG_MIX) {             /* mixer sections; SEL edits the selected route row */
        if (ui.btn & 1u << B_SEL)
            rt_turn(k - EN_K1, d);
        else if (ui.mpage == 2u) {
            if (k != EN_K1)
                return;
            set.swing = (uint8_t)clamp((int32_t)set.swing + d, 50, 75);
            say_int("SWING", set.swing, "%");
            changed();
        }
        else if (k == EN_K4 || (k == EN_K2 && !ly_nl) || (k == EN_K3 && !ly_ns))
            return;                      /* (K4: nothing; no loops, no shots in the pack) */
        else {                           /* a source's fader (ROUTE's LEVEL): K1 BREAK, K2 LOOPS, K3 SHOTS */
            uint32_t r = RT_VIS[k - EN_K1];
            uint8_t *lv = rt_level(r);
            *lv = (uint8_t)clamp((int32_t)*lv + d * 2, 0, 100);
            say_int(RT_NAME[r], *lv, "%");
        }
    } else if (ui.page == PG_HOME) {
        if (k == EN_K1) {                /* the gate: how much of every slice sounds (complexity: GENERATOR) */
            set.gate = (uint8_t)clamp((int32_t)(set.gate ? set.gate : 100u) + d * 5, 5, 100);
            if (set.gate >= 100u)
                say("GATE", "OFF");
            else
                say_int("GATE", set.gate, "%");
        } else if (k == EN_K2) {         /* the break's DJ filter: left low-pass, right high-pass */
            f->dj = knob_f(f->dj, d, 0.02f, -1.0f, 1.0f);
            {
                char v[16];
                knob_value(k - EN_K1, v); /* speak the same LP / HP / OFF state the footer shows */
                say("DJ FILTER", v);
            }
        } else if (k == EN_K3) {         /* FX: the MIXER's, here to ride */
            f->wet = knob_f(f->wet, d, 0.02f, 0.0f, 1.0f);
            say_int("FX", (int32_t)(f->wet * 100.0f + 0.5f), "%");
        } else {                         /* COMPLEXITY: the GENERATOR's */
            set.gen.complexity = knob_f(set.gen.complexity, d, 0.02f, 0.0f, 1.0f);
            say_int("COMPLEXITY", (int32_t)(set.gen.complexity * 100.0f), "%");
        }
    } else if (ui.page == PG_GEN) {
        float *p = k == EN_K1 ? &set.gen.complexity : k == EN_K2 ? &set.gen.anchor : k == EN_K3 ? &set.gen.roll
                 : &set.gen.fill;
        static const char *const N[4] = {"COMPLEXITY", "ANCHOR", "ROLL", "FILL"};
        *p = knob_f(*p, d, 0.02f, 0.0f, 1.0f);
        {
            char v[16];
            knob_value(k - EN_K1, v); /* ROLL / FILL speak OFF at zero, like the footer */
            say(N[k - EN_K1], v);
        }
    } else {                             /* FX: the focused slot's three settings and its mix; CHAIN: each slot's
                                          * mix */
        if (ui.fx_chain)                 /* (SEL + K1, K2: slots 5 and 6, A-49i) */
            fx_knob_turn(chain_k((uint32_t)(k - EN_K1) & 3u), 3, d);
        else
            fx_knob_turn(fxk(), k - EN_K1, d);
        return;
    }
    changed();
}
/* a break change: its name at once, the break itself at the next bar (break_poll, sound.c); stopped: at once */
static void break_ask(uint32_t i)
{
    set.brk = (uint8_t)i;                /* turning on fast just moves the target */
    brk_next = (int32_t)i;
    set_dirty = 1u;
    say(playing_now() ? "NEXT BREAK" : "BREAK", break_name(i));
}
/* ALGORITHM's break on every page. A split's : the break of the half looping
 * alone, B with bar 2 latched, else A; in at the next bar, as any break change */
static void break_turn(int32_t d)
{
    uint32_t step = d > 0 ? 1u : n_breaks - 1u;
    if (!n_breaks)
        return;
    if (set.split && brk_get_half_ctx(eng) == 1) {
        set.split_b = split_b_step(d);
        break_ask(set.brk);
        say(playing_now() ? "NEXT BREAK B" : "BREAK B", break_name(split_b_of(set.brk)));
    } else
        break_ask((set.brk + step) % n_breaks);
}
/* SELECT on HOME: d stops along its parts and their items (SPLIT: MAIN, B), top to bottom; the list stops at its
 * ends */
static void home_walk(int32_t d)
{
    int32_t n = d < 0 ? -d : d, dir = d < 0 ? -1 : 1;
    uint32_t s;
    if (n > 16)
        n = 16;
    while (n--) {
        s = home_sec();
        if (s == 1u && (dir > 0 ? !sp_part : sp_part)) {
            sp_part ^= 1u;
            continue;
        }
        if (dir > 0 ? s >= HS_N - 1u : !s)
            break;
        s = (uint32_t)((int32_t)s + dir);
        ui.page = HS_PG[s];
        sp_part = (uint8_t)(dir < 0 && s == 1u);   /* (into SPLIT from below: its B) */
    }
    page_say();
}
/* GLOBAL's RESET ALL: every setting and pattern to the start, saved */
static void reset_all(void)
{
    settings_defaults();                 /* (the bank's first break) */
    pat_defaults();
    mq_defaults();
    break_ask(set.brk);
    settings_apply();
    pat_apply();
    pat_next = -1;
    (void)store_save(OBJ_SETTINGS, &set, sizeof set);
    rc_dirty = 1u;
    (void)rc_store();
    mq_saved = 0u;                       /* (written whatever it was) */
    (void)mq_save();
    set_dirty = 0u;
    say_warn("ALL CLEARED", "");
}
static int save_all(void)                /* SAVE: 1 saved, 0 failed */
{
    int saved;
    rc_yours(1);                         /* (a take playing back: your own settings are the ones saved) */
    saved = store_save(OBJ_SETTINGS, &set, sizeof set) == 0;
    rc_yours(0);
    saved = saved && rc_store() == 0 && mq_save() == 0;
    if (saved)
        set_dirty = 0u;
    return saved;
}
/* white keys held into a page where they don't play slices: let the engine's loops go */
static void slices_let_go(uint32_t keys)
{
    uint32_t i;
    if (!slices_page())
        return;
    for (i = 0; i < 16u; i++)
        if (keys >> WHITE_K[i] & 1u)
            brk_key_ctx(eng, (int)i, 0);
}
/* the split : a white key pressed latches its half, the loop rounding that bar alone from the next bar line;
 * SEL + a key, both halves again. A key pressed while one of the other half is held layers and leaves the
 * latch as it is */
static void split_key(uint32_t i, uint32_t keys, uint32_t btn)
{
    const brk_break_t *b = brk_get_break_ctx(eng);
    uint32_t k;
    int h;
    if (!b || !b->split)
        return;
    h = i >= b->split;
    if (btn & 1u << B_SEL) {
        ui.tap_combo = 1u;               /* (not SEL's card) */
        if (brk_get_half_ctx(eng) >= 0) {
            rc_half(-1);
            say("LOOP", "A AND B");
        }
        return;
    }
    for (k = 0; k < 16u; k++)
        if (k != i && keys >> WHITE_K[k] & 1u && (int)(k >= b->split) != h)
            return;                      /* a layer: the latch stays */
    if (brk_get_half_ctx(eng) != h) {
        rc_half(h);
        say("LOOP", h ? "B" : "A");
    }
}
static void ab_toggle(void)
{
    int rc = -1;
    if (ui.page == PG_SEQ)
        rc = ab_swap_target(SNAP_PATTERN, (uint8_t)(set.pattern % NPAT), pat_now()->lane, sizeof pat_now()->lane);
    else if (ui.page == PG_FX)
        rc = ab_swap_fx(ui.fx_focus);
    if (rc < 0)
        say_warn("COMPARE", "USE SEQ OR FX");
    else if (!rc)
        say("COMPARE", "A STORED");
    else
        say("COMPARE", rc == 1 ? "A ACTIVE" : "B ACTIVE");
}
static uint32_t pad_by_midi;             /* the black keys held by MIDI notes alone (REC's SOURCE) */
static void input(void)
{
    uint32_t keys = held_keys, btn = held_btn, now = now_ms(), i;
    uint32_t kdn, kup, bdn = btn & ~ui.btn;
    int k;
    fx_cc_frame();
    for (i = 0; i < 11u; i++)            /* MIDI notes 64..74: the black keys, as if pressed on the panel */
        if ((midi_pad_held | midi_pad_down) >> i & 1u) {
            if (!(keys >> BLACK_K[i] & 1u))
                pad_by_midi |= 1u << i;  /* (REC's SOURCE: this pad is MIDI's) */
            keys |= 1u << BLACK_K[i];
        }
    midi_pad_down = 0u;
    kdn = keys & ~ui.keys;
    kup = ui.keys & ~keys;
    arp_keys(&kdn, &kup, btn, now);      /* the ARP page's keys (ARP held: any page) */
    for (i = 0; i < 16u; i++) {          /* white keys: slices, or a page's own */
        if (ui.page == PG_TAP) {         /* the TAP page: every white key taps */
            if (kdn >> WHITE_K[i] & 1u)
                tap_or_ext(now);
            continue;
        }
        if (ui.page == PG_SEQ) {         /* the SEQ page: a break step to edit, or a drum lane's steps */
            if (kdn >> WHITE_K[i] & 1u)
                seq_key(i);
            continue;
        }
        if (ed_keys()) {                 /* EDIT: the level's items (recording: the slices, as everywhere) */
            if (kdn >> WHITE_K[i] & 1u)
                ed_key(i, 1);
            if (kup >> WHITE_K[i] & 1u)
                ed_key(i, 0);
            continue;
        }
        if (kdn >> WHITE_K[i] & 1u) {
            split_key(i, keys, btn);     /* a split: the key's half latched (SEL + key: both again) */
            rc_key((int)i, 1);           /* (REC: recorded as played, recorder.c) */
            ui.key_focus = (int8_t)i;    /* the engine loops the key pressed last */
            ui.key_since = now;
            ui.key_turned = 0u;
        }
        if (kup >> WHITE_K[i] & 1u)
            rc_key((int)i, 0);
    }
    if (ui.key_focus >= 0 && (!slices_page() || !(keys >> WHITE_K[ui.key_focus] & 1u))) {
        ui.key_focus = -1;               /* let go: the lowest key still held loops (as in the engine), or none */
        if (slices_page())
            for (i = 16u; i-- > 0u;)
                if (keys >> WHITE_K[i] & 1u) {
                    ui.key_focus = (int8_t)i;
                    ui.key_since = now;
                }
    }
    for (i = 0; i < 11u; i++) {          /* black keys: the pads, held; the last one pressed has the screen (ARP: its own) */
        rc_from_midi = (uint8_t)(pad_by_midi >> i & 1u);
        if (kdn >> BLACK_K[i] & 1u && pads_page()) {
            rc_pad((int)i, 1);           /* (SCRATCH held: the engine takes it as the fader; the record keeps the screen) */
            if (!(ui.pad_focus == PAD_TAPESTOP && set.pads.stop_mode == STOP_SCRATCH && i != PAD_TAPESTOP)) {
                ui.pad_focus = (int8_t)i;
                ui.pad_since = now;
            }
        }
        if (kup >> BLACK_K[i] & 1u) {
            rc_pad((int)i, 0);
            pad_by_midi &= ~(1u << i);
        }
        rc_from_midi = 0u;
    }
    if (ui.pad_focus >= 0 && !(keys >> BLACK_K[ui.pad_focus] & 1u)) {   /* let go: another pad still held, or none */
        ui.pad_focus = -1;
        for (i = 0; i < 11u; i++)
            if (keys >> BLACK_K[i] & 1u && pads_page())
                ui.pad_focus = (int8_t)i;
    }
    if (midi_play_ask) {                 /* PLAY from MIDI (CC 44, MMC play / stop): as the button */
        brk_status_t st;
        brk_status_ctx(eng, &st);
        if (midi_play_ask == 1u || (midi_play_ask == 2u) != (st.playing != 0))
            bdn |= 1u << B_PLAY;
        midi_play_ask = 0u;
    }
    if (bdn & 1u << B_PLAY) {
        brk_status_t st;
        brk_status_ctx(eng, &st);
        if (btn & 1u << B_HOME) {        /* HOME + PLAY: back to bar 1 */
            transport(st.playing, 1);
            say("RESET", "");
            ui.home_combo = 1u;          /* (not HOME's next part) */
        } else {
            if (!st.playing)
                rc_play_pressed();       /* (a recording's take: its state in place first) */
            transport(!st.playing, 0);
        }
    }
    if (bdn & 1u << B_HOME) {            /* HOME: PERFORM; again (let go alone), SPLIT, GENERATOR, LOOP, and back */
        if (home_page()) {
            ui.home_hold = 1u;
            ui.home_combo = 0u;
        } else {
            ui.page = PG_HOME;
            page_say();
        }
    }
    if (ui.home_hold && !(btn & 1u << B_HOME)) {
        ui.home_hold = 0u;
        if (!ui.home_combo && home_page()) {
            ui.page = ui.page == PG_HOME ? PG_SPLIT : ui.page == PG_SPLIT ? PG_GEN : ui.page == PG_GEN ? PG_LOOP
                        : PG_HOME;
            sp_part = 0u;
            page_say();
        }
    }
    if (bdn & 1u << B_GLO)               /* GLOBAL: CONNECT; again, PLAY; again, SYSTEM (its accordion's sections) */
        global_button();
    if (bdn & 1u << B_EDIT) {            /* EDIT: the session editor (ui/edit.c); again: zoom in, SEL + EDIT: out */
        if (ui.page == PG_EDIT) {
            ui.tap_combo |= (uint8_t)!!(btn & 1u << B_SEL);
            ed_zoom(!!(btn & 1u << B_SEL));
        } else {
            slices_let_go(keys);
            ed_open();
            page_say();
        }
    }
    if (bdn & 1u << B_LFO && btn & 1u << B_SEL) {   /* SEL + LFO: save A, then swap A/B in SEQ or FX */
        ui.tap_combo = 1u;
        ab_toggle();
    } else if (bdn & 1u << B_LFO) {    /* LFO opens the mixer, then walks its accordion sections */
        if (ui.page == PG_MIX)
            ui.mpage = (uint8_t)((ui.mpage + 1u) % 3u);
        else {
            ui.mpage = 0u;
            ui.page = PG_MIX;
        }
        page_say();
    }
    if (bdn & 1u << B_ENV) {             /* ENV: TAP TEMPO, the whole screen; again: a tap */
        if (ui.page == PG_TAP)
            tap_or_ext(now);
        else {
            slices_let_go(keys);
            ui.page = PG_TAP;
            page_say();
        }
    }
    if (bdn & 1u << B_SEQ) {             /* SEQ: the pattern's steps and lanes; again, the next lane */
        if (ui.page != PG_SEQ) {
            slices_let_go(keys);
            if (ui.seq_lane >= SL_SHOTS)
                ui.seq_lane = SL_BREAK1;
        } else
            ui.seq_lane = (uint8_t)((ui.seq_lane + 1u) % SL_SHOTS);
        ui.page = PG_SEQ;
        page_say();
    }
    if (bdn & 1u << B_REC && btn & 1u << B_SEL) {   /* SEL + REC: clear (on SEQ its lane; else the pattern); on EDIT
                                          * a punch on what is framed (ui/edit.c) */
        if (ui.page == PG_EDIT)
            ed_punch();
        else
            seq_clear(ui.page == PG_SEQ);
    } else if (bdn & 1u << B_REC) {      /* REC: record the keys and MIDI notes into the pattern while playing */
        rc_rec_button();                 /* (recorder.c: armed, or the take ended) */
    }
    if (bdn & 1u << B_ARP && btn & 1u << B_SEL) {   /* SEL + ARP: the loop's slices shuffled (the generator itself is
                                          * HOME's third part); not kept: the next pattern, or the break again, puts
                                          * the loop back as the break has it (record it to keep it) */
        brk_randomize_ctx(eng);
        say("RANDOMIZE", "");
    } else if (bdn & 1u << B_ARP) {      /* ARP: the black keys' effects; again, the shown key's next part; held on
                                          * another page: its keys while held, let go alone: the page */
        if (ui.page == PG_ARP)
            arp_next_part();
        else {
            arp_mom = 1u;
            arp_used = 0u;
        }
    }
    if (arp_mom && !(btn & 1u << B_ARP)) {
        arp_mom = 0u;
        if (!arp_used) {
            ui.page = PG_ARP;
            page_say();
        }
    }
    if (bdn & 1u << B_FX && key_tuned() >= 0) {   /* FX with a key held: its knobs, loop <-> slice effect */
        ui.key_layer ^= 1u;
        ui.key_turned = 1u;
        say("KEY", ui.key_layer ? "SLICE FX" : "LOOP");
    } else if (bdn & 1u << B_FX && btn & 1u << B_SEL && ui.page == PG_ARP) {
        ui.tap_combo = 1u;               /* SEL + FX on ARP's pad: its TARGET  */
        pad_target_step();
    } else if (bdn & 1u << B_FX && btn & 1u << B_SEL && ui.page == PG_FX) {   /* SEL + FX: the slot on or bypassed:
                                          * it opens or folds with it (A-49c), the cursor on its head */
        brk_fxslot_t *sl = chs(ui.fx_focus % BRK_FX_SLOTS);
        if (ui.fx_chain)
            say("FX", "CHAIN");
        else if (sl->type == FXT_EMPTY)
            say("EMPTY", "PRESETS");
        else {
            sl->on ^= 1u;
            ui.fx_page = 0u;
            say(BRK_FXT_NAME[sl->type], sl->on ? "ON" : "BYPASS");
            changed();
        }
    } else if (bdn & 1u << B_FX) {       /* FX: the chain's page; again (let go alone): the next slot's head */
        if (ui.page == PG_FX) {
            ui.fx_hold = 1u;
            ui.fx_turned = 0u;
        }
        ui.page = PG_FX;
        page_say();
    }
    if (ui.fx_hold && !(btn & 1u << B_FX)) {   /* FX let go: alone, the next slot; with SELECT turned, a move */
        ui.fx_hold = 0u;
        if (!ui.fx_turned && ui.page == PG_FX)
            fx_next_slot();
    }
    if (bdn & 1u << B_SEL && key_tuned() >= 0) {   /* SEL while a key is held: its loop back to the defaults */
        if (ui.key_layer)
            brk_slicefx_defaults(&set.slx[key_tuned()]);
        else
            brk_keyset_defaults(&set.keys[key_tuned()]);
        ui.key_turned = 1u;
        changed();
        say(ui.key_layer ? "SLICE FX" : "KEY", "RESET");
    } else if (bdn & 1u << B_SEL) {      /* a press, if it comes up alone (below) */
        ui.tap_pend = 1u;
        ui.tap_t = now;
        ui.tap_combo = (uint8_t)((btn & ~(1u << B_SEL)) != 0u);   /* (another button already held: a combination) */
    }
    if (ui.tap_pend && (btn & 1u << B_SEL) && (bdn & ~(1u << B_SEL)))
        ui.tap_combo = 1u;               /* another button with SEL held */
    if (ui.tap_pend && !(btn & 1u << B_SEL)) {   /* SEL up alone, quickly: a tap of the tempo */
        ui.tap_pend = 0u;
        if (!ui.tap_combo && now - ui.tap_t < 250u)
            tap_or_ext(now);
    }
    if (bdn & 1u << B_SAVE && btn & 1u << B_SEL)   /* SEL + SAVE: undo (again: redo) */
        undo_swap();
    else if (bdn & 1u << B_SAVE) {
        int saved = save_all();
        say("SAVE", saved ? "DONE" : "FAILED");
        toast(saved ? "SAVED" : "COULD NOT SAVE");
    }
    /* OCT- / OCT+: pitch in semitones, repeating faster while held; both: back to 0 */
    if ((btn & (1u << B_OCTDN | 1u << B_OCTUP)) == (1u << B_OCTDN | 1u << B_OCTUP)) {
        if (bdn & (1u << B_OCTDN | 1u << B_OCTUP) && set.pitch) {
            set.pitch = 0;
            changed();
            say("PITCH", "0");
        }
    } else if (btn & (1u << B_OCTDN | 1u << B_OCTUP)) {
        int32_t dir = btn & 1u << B_OCTUP ? 1 : -1;
        if (bdn & (1u << B_OCTDN | 1u << B_OCTUP)) {
            ui.oct_t = now + 400u;
            ui.oct_rep = 0u;
        } else if (now >= ui.oct_t) {
            ui.oct_rep++;
            ui.oct_t = now + (ui.oct_rep < 4u ? 150u : 50u);
        } else
            dir = 0;
        if (dir) {
            set.pitch = (int8_t)clamp(set.pitch + dir, -24, 24);
            changed();
            say_int("PITCH", set.pitch, " ST");
        }
    }
    for (k = 0; k < NE; k++) {
        int32_t d = enc_acc[k];          /* the knob's turn, and CC 20..23's (K1..K4) with it */
        enc_acc[k] = 0;
        if (k >= EN_K1 && k < EN_K1 + 4) {
            d += midi_enc[k - EN_K1];
            midi_enc[k - EN_K1] = 0;
        }
        if (!d)
            continue;
        if (btn & 1u << B_SEL)
            ui.tap_combo = 1u;           /* (SEL + a knob is no tap) */
        if (ui.fx_hold)
            ui.fx_turned = 1u;           /* (FX + a knob: not the next slot) */
        if (k == EN_ALGO && ui.pad_focus == PAD_TAPESTOP && set.pads.stop_mode == STOP_SCRATCH)
            rc_jog(d);                   /* SCRATCH: ALGORITHM is the hand on the record */
        else if (k == EN_ALGO) {
            break_turn(d);               /* every page: the next / previous break, including under EXT clock */
        } else if (k == EN_SELECT) {     /* SELECT: the page's menu, what the page edits */
            if (ui.page == PG_FX && btn & 1u << B_FX)
                fx_algo(d, 1u);          /* FX held: the slot moves along the chain */
            else if (ui.page == PG_GLOBAL)   /* GLOBAL: its accordion's parts, CONNECT's to SYSTEM */
                global_walk(d);
            else if (ui.page == PG_EDIT && btn & 1u << B_SEL)
                ed_lane_turn(d);         /* EDIT: SEL + SELECT, the lane in focus; SELECT, the level's items */
            else if (ui.page == PG_EDIT)
                ed_walk(d);
            else if (ui.page == PG_SEQ) {   /* SEQ: the lane its keys edit */
                ui.seq_lane = (uint8_t)((ui.seq_lane + (d > 0 ? 1u : SL_SHOTS - 1u)) % SL_SHOTS);
                page_say();
            } else if (ui.page == PG_FX)
                fx_walk(d);              /* the list: CHAIN, each slot and its parts (A-49c) */
            else if (ui.page == PG_MIX)
                mix_walk(d);             /* the list: LEVELS, each route row, GROOVE */
            else if (ui.page == PG_ARP)  /* ARP: the black key shown (and edited) */
                arp_select(d);
            else if (home_page())        /* HOME: its parts and their items (SPLIT's MAIN, B) */
                home_walk(d);
            else if (ui.page == PG_TAP) { /* TAP has no SELECT menu; ALGORITHM selects the break */ }
        } else if (k == EN_PRESET && btn & 1u << B_SEL && ui.page == PG_ARP)
            fx_type_turn(d);             /* ARP, SEL held: the shown key's effect */
        else if (k == EN_PRESET && btn & 1u << B_SEL)
            pattern_pick(d);             /* SEL held: the pattern, on any other page */
        else if (k == EN_PRESET && ui.page == PG_FX)
            fx_type_turn(d);             /* the focused slot's effect */
        else if (k == EN_PRESET && ui.page == PG_MIX)
            rt_in_at(d);                 /* ROUTE: IN AT, the slot the row's source goes in at */
        else if (k == EN_PRESET)
            pattern_pick(d);             /* elsewhere: the pattern */
        else if (key_tuned() >= 0)       /* a white key held: K1-K4 tune its loop */
            key_knob_turn(key_tuned(), k - EN_K1, d);
        else if (ui.pad_focus >= 0)      /* a pad held: K1-K4 tune it */
            pad_knob_turn(ui.pad_focus, k - EN_K1, d);
        else
            knob_turn(k, d);
    }
    ui.keys = keys;
    ui.btn = btn;
}
/* ------------------------------------------------------------ slicer view --- */
static void knob_value(int i, char *t)  /* the page's knob i (0..3), as shown under its name */
{
    t[0] = 0;
    if (ui.page == PG_ARP) {
        fx_value(fxk(), i, t);
        return;
    }
    if (ui.page == PG_TAP) {
        if (i < 2)
            tenths_text(set.tempo_x10, t);
        else if (i == 2)
            text_cat(t, "L / R");
        else if (set.click) {
            int_text(set.click, t);
            text_cat(t, "%");
        } else
            text_cat(t, "OFF");
        return;
    }
    if (ui.page == PG_GLOBAL) {
        global_value(i, t);
        return;
    }
    if (ui.page == PG_SPLIT) {
        split_value(i, t);
        return;
    }
    if (ui.page == PG_LOOP) {
        loop_value((int)i, t);
        return;
    }
    if (ui.page == PG_SEQ) {
        seq_value(i, t);
        return;
    }
    if (ui.page == PG_EDIT) {
        ed_value(i, t);
        return;
    }
    if (ui.page == PG_MIX) {
        mix_value(0u, i, t);
        return;
    }
    if (ui.page == PG_HOME) {
        if (i == 0) {
            if (!set.gate || set.gate >= 100u)
                text_cat(t, "OFF");
            else {
                int_text(set.gate, t);
                text_cat(t, "%");
            }
        } else if (i == 1) {
            int32_t v = (int32_t)(set.fx.dj * 100.0f);
            if (v > -2 && v < 2)
                text_cat(t, "OFF");
            else {
                text_cat(t, v < 0 ? "LP " : "HP ");
                int_text(v < 0 ? -v : v, t + 3);
            }
        } else {
            int_text((int32_t)((i == 2 ? set.fx.wet : set.gen.complexity) * 100.0f + (i == 2 ? 0.5f : 0.0f)), t);
            text_cat(t, "%");
        }
    } else if (ui.page == PG_GEN) {
        float v = i == 0 ? set.gen.complexity : i == 1 ? set.gen.anchor : i == 2 ? set.gen.roll : set.gen.fill;
        /* ROLL and FILL at zero are inactive. Report OFF so the shared footer dims their label and value
         * together, while leaving the knobs editable to re-enable them. COMPLEXITY and ANCHOR have no OFF state. */
        if (i >= 2 && v < 0.005f)
            text_cat(t, "OFF");
        else {
            int_text((int32_t)(v * 100.0f), t);
            text_cat(t, "%");
        }
    } else
        fx_value(fxk(), i, t);
}
static const char *const SEQL[NSEQL] = {"1-16", "17-32", "KICK", "SNARE", "HAT", ""}; /* SL_SHOTS: sentinel */
/* knob i's name, and its value into t, as the foot shows them (0: no knob there) */
static const char *foot_knob(uint32_t i, char *t)
{
    static const char *const KN[NPAGES][4] = {{"GATE", "FILTER", "FX", "CMPLX"},
                                              {"CMPLX", "ANCHOR", "ROLL", "FILL"},
                                              {"P1", "P2", "P3", "MIX"},
                                              {"CLOCK IN", "CHANNEL", "", ""},
                                              {"", "", "", ""},
                                              {"BREAK", "LOOPS", "SHOTS", ""},
                                              {"SLICE", "NUDGE", "QUANT", "DELETE"},
                                              {"LENGTH", "FROM", "PITCH", "GAIN"},
                                              {"TEMPO", "FINE", "HALF / X2", "CLICK"},
                                              {"P1", "P2", "P3", "MIX"},
                                              {"MODE", "BREAK B", "BAR A", "BAR B"}};
    static const char *const KN_PITCH[4] = {"PITCH", "GRAIN", "SNAP", ""};
    static const char *const KN_SYS[4] = {"", "", "", "RESET ALL"};
    static const char *const KN_MIX_GROOVE[4] = {"SWING", "", "", ""};
    static const char *const KN_LANE[4] = {"FILL", "ROTATE", "CLR / 4X4", "COPY"};
    const char *name = ui.page == PG_MIX && ui.mpage == 2u && !(ui.btn & 1u << B_SEL) ? KN_MIX_GROOVE[i]
                       : ui.page == PG_GLOBAL && ui.gpage == GP_SYS ? KN_SYS[i]
                       : ui.page == PG_GLOBAL && ui.gpage == GP_PITCH ? KN_PITCH[i] : ui.page == PG_MIX && (ui.btn & 1u << B_SEL)
                       ? rt_knob((int)i) : KN[ui.page][i];
    t[0] = 0;
    if (ui.shown >= 100 && key_tuned() >= 0) {   /* a white key held: its loop, or its slice's effect (the split view
                                                  * with none held: the page's knobs, as they turn) */
        if (ui.key_layer)
            slx_knob_value(ui.shown - 100, (int)i, t);
        else
            key_knob_value(ui.shown - 100, (int)i, t);
        return ui.key_layer ? SLX_KNOB[i] : KEY_KNOB[i];
    }
    if (ui.shown >= 0 && ui.shown < 100) {   /* a pad held: its own settings */
        name = pad_knob_name(ui.shown, (int)i);
        if (!name)
            return 0;
        if (ui.shown == PAD_DUB && delay_slot() >= 0)
            name = fx_param_name((uint32_t)delay_slot(), (int)i);   /* (TIME FEEDBK TONE SEND) */
        pad_knob_value(ui.shown, (int)i, t);
        return name;
    }
    if (ui.page == PG_FX && ui.fx_chain) {   /* CHAIN: each slot's MIX ("2 MIX", "4 SEND"; SEL: "5 MIX") */
        static char cn[16];
        uint32_t c = chain_k(i), ty = (*chs(c)).type % BRK_NFXT;
        cn[0] = 0;
        text_cat(cn, (*chs(c)).type == FXT_EMPTY ? "EMPTY" : BRK_FXT_NAME[ty]);
        if ((*chs(c)).type != FXT_EMPTY)
            mix_text(c, t);
        else
            t[0] = 0;
        return cn;
    } else if (ui.page == PG_FX || ui.page == PG_ARP)   /* the focused slot's effect: its settings, then MIX */
        name = fx_param_name(fxk(), (int)i);
    else if (ui.page == PG_SEQ && seq_drum())
        name = KN_LANE[i];
    else if (ui.page == PG_EDIT)
        name = ed_knob(i);
    else if (ui.page == PG_SPLIT && sp_b()) {   /* B (or SEL held): the mode's option, B's own */
        static const char *const KN_SPSEL[4] = {"OPTION", "B TEMPO", "B PITCH", "B LEVEL"};
        split_sel_value((int)i, t);
        return KN_SPSEL[i];
    }
    knob_value((int)i, t);
    return name;
}
/* A single state contract for the four contextual foot controls. OFF and NONE remain editable;
 * BYPASS remains editable too; only UNAVAILABLE is rejected by the owning input handler. */
enum { FOOT_ACTIVE, FOOT_OFF, FOOT_BYPASS, FOOT_NONE, FOOT_UNAVAILABLE };
static uint8_t foot_knob_state(uint32_t i, const char *value, int unavailable)
{
    if (unavailable)
        return FOOT_UNAVAILABLE;
    if (value[0] == 'N' && value[1] == 'O' && value[2] == 'N' && value[3] == 'E' && !value[4])
        return FOOT_NONE;
    if ((value[0] == 'O' && value[1] == 'F' && value[2] == 'F' && !value[3]) ||
        (value[0] == 'M' && value[1] == 'O' && value[2] == 'D' && value[3] == ' ' &&
         value[4] == 'O' && value[5] == 'F' && value[6] == 'F' && !value[7]))
        return FOOT_OFF;
    if (ui.shown < 0 && ui.page == PG_FX && ui.fx_chain) {
        uint32_t k = chain_k(i);
        return (*chs(k)).type == FXT_EMPTY ? FOOT_NONE : fx_open(k) ? FOOT_ACTIVE : FOOT_BYPASS;
    }
    if (ui.shown < 0 && (ui.page == PG_FX || ui.page == PG_ARP)) {
        if ((*chs(fxk())).type == FXT_EMPTY)
            return FOOT_NONE;
        if (!usl(fxk())->on)
            return FOOT_BYPASS;
    }
    return FOOT_ACTIVE;
}
