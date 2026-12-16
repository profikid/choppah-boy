/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the black-key pads: their own settings (K1-K4 while held) and their animations. (Part of main.c's
 * unity build.) */

/* -------------------------------------------------- the pads' own settings --- */
/* what K1-K4 tune while a pad is held, by pad (brk.h PAD_*); 0: that knob does nothing for it */
static const char *const PAD_KNOB[BRK_NPADS][4] = {
    {"RATE", "DECAY", "PITCH", "LEVEL"}, {"RATE", "DECAY", "PITCH", "LEVEL"}, {"RATE", "DECAY", "PITCH", "LEVEL"},
    {"SPEED", 0, 0, 0}, {"GRID", "LENGTH", "AMOUNT", "PATTERN"}, {"MODE", "SPEED", 0, "PITCH"}, {"MODE", "STOP", "SPIN UP", 0},
    {"RATE", "LENGTH", 0, 0}, {"MODE", "AMOUNT", "PITCH", 0}, {"TARGET", "RESO", "SPEED", 0},
    {"TIME", "FEEDBACK", "TONE", "MIX"}};
static const char *const DBL_MODE_NAME[BRK_DBL_MODES] = {"CHOP", "SPEED"};   /* DOUBLE: the pitch kept, or higher */
static const char *const STOP_MODE_NAME[BRK_STOP_MODES] = {"TAPE", "SCRATCH"};
static const char *const RND_MODE_NAME[BRK_RND_MODES] = {"SHUFFLE", "DRIFT", "TWIST"};
static const char *const RND_K4[BRK_RND_MODES] = {0, "RANGE", "TWIST"};   /* RANDOM's K4, by its MODE */
static const char *const HALF_MODE_NAME[2] = {"HALF", "DOUBLE"};
static const char *const DBL_KNOB[4] = {"MODE", "RATE", "STYLE", "PITCH"};   /* HALF SPEED in DOUBLE */
static const char *const GLT_GRID_NAME[BRK_GLT_GRIDS] = {"1/16", "1/8", "1/4"};
static int doubling(void) { return set.half_mode == 1u; }                    /* HALF SPEED is DOUBLE */
static const char *pad_knob_name(int pad, int k)   /* what K1-K4 tune (HALF SPEED's: by its MODE) */
{
    if (pad < 0 || pad >= BRK_NPADS || k < 0 || k > 3)
        return 0;
    if (pad == PAD_RANDOM && k == 3)
        return RND_K4[set.rnd_mode % BRK_RND_MODES];
    return pad == PAD_HALF && doubling() ? DBL_KNOB[k] : PAD_KNOB[pad][k];
}
/* -1..1 as the DJ filter's frequency: "LP 340HZ" / "HP 1.2K" */
static void dj_text(float dj, char *t)
{
    float hz;
    t[0] = 0;
    if (dj > -0.01f && dj < 0.01f) {
        text_cat(t, "OFF");
        return;
    }
    hz = dj > 0.0f ? 20.0f * brk_exp2f(dj * 8.2f) : 18000.0f * brk_exp2f(dj * 7.8f);
    text_cat(t, dj > 0.0f ? "HP " : "LP ");
    if (hz >= 1000.0f) {
        tenths_text((int32_t)(hz / 100.0f), t + 3);
        text_cat(t, "K");
    } else {
        int_text((int32_t)hz, t + 3);
        text_cat(t, "HZ");
    }
}
/* the roll's decay: "DOWN 20%" each repeat quieter, "UP 20%" a swell, "OFF" */
static void roll_decay_text(float dc, char *t)
{
    char v[8];
    t[0] = 0;
    if (dc > -0.01f && dc < 0.01f) {
        text_cat(t, "OFF");
        return;
    }
    text_cat(t, dc > 0.0f ? "DOWN " : "UP ");
    pct_text(dc > 0.0f ? dc : -dc, v);
    text_cat(t, v);
}
static void pad_knob_value(int pad, int k, char *t)
{
    const brk_padset_t *p = &set.pads;
    const brk_fx_t *f = &set.fx;
    t[0] = 0;
    switch (pad <= PAD_ROLL32 ? 0 : pad) {
    case 0:
        if (k == 0) text_cat(t, BRK_ROLL_DIV_NAME[p->roll_div[pad] % BRK_ROLL_DIVS]);
        else if (k == 1) roll_decay_text(p->roll_decay, t);
        else if (k == 2) signed_tenths(p->roll_pitch, "ST", t);
        else pct_text((float)(p->roll_level ? p->roll_level : 100u) * 0.01f, t);
        break;
    case PAD_REVERSE: times_text(p->rev_speed, t); break;
    case PAD_GLITCH:
        if (k == 0) text_cat(t, GLT_GRID_NAME[set.glt_grid % BRK_GLT_GRIDS]);
        else if (k == 1) text_cat(t, set.glt_bars ? "2 BARS" : "1 BAR");
        else if (k == 2) pct_text((float)set.glt_amount * 0.01f, t);
        else int_text((int32_t)(set.glt_var ? set.glt_var : 1u), t);
        break;
    case PAD_HALF:
        if (k == 0) text_cat(t, HALF_MODE_NAME[doubling()]);
        else if (!doubling() && k == 1) times_text(p->half_speed, t);
        else if (!doubling()) signed_tenths((float)set.half_pitch, "ST", t);
        else if (k == 1) { t[0] = 'x'; int_text((int32_t)(2u + p->dbl_rate % BRK_DBL_RATES), t + 1); }
        else if (k == 2) text_cat(t, DBL_MODE_NAME[p->dbl_mode % BRK_DBL_MODES]);
        else signed_tenths(p->dbl_pitch, "ST", t);
        break;
    case PAD_TAPESTOP:
        if (k == 0) {
            text_cat(t, STOP_MODE_NAME[p->stop_mode % BRK_STOP_MODES]);
            break;
        }
        if (k == 1)
            signed_tenths(p->stop_beats, " BT", t);
        else
            signed_tenths(p->spin_steps, " ST", t);
        if (t[0] == '+') {               /* (no sign: always positive) */
            uint32_t j = 0;
            do
                t[j] = t[j + 1];
            while (t[j++]);
        }
        break;
    case PAD_GATE:
        if (k == 0) text_cat(t, BRK_GATE_DIV_NAME[p->gate_div % BRK_GATE_DIVS]);
        else pct_text(p->gate_len, t);
        break;
    case PAD_RANDOM:
        if (k == 0) text_cat(t, RND_MODE_NAME[set.rnd_mode % BRK_RND_MODES]);
        else if (k == 1) pct_text(p->rnd_amount, t);
        else if (k == 2) { int_text((int32_t)p->rnd_pitch, t); text_cat(t, "ST"); }
        else if (set.rnd_mode % BRK_RND_MODES == RND_DRIFT) {
            int_text((int32_t)(set.rnd_range ? set.rnd_range : 1u), t);
            text_cat(t, " SLICES");
        } else pct_text((float)set.rnd_twist * 0.01f, t);
        break;
    case PAD_FILTER:
        if (k == 0) dj_text(f->flt_target, t);
        else if (k == 1) pct_text(f->flt_res, t);
        else pct_text(f->flt_speed, t);
        break;
    case PAD_DUB:                        /* with a DELAY in the chain, the pad throws into it: its settings */
        if (delay_slot() >= 0) fx_value((uint32_t)delay_slot(), k, t);
        else if (k == 0) text_cat(t, BRK_DUB_DIV_NAME[f->dub_div % BRK_DUB_DIVS]);
        else pct_text(k == 1 ? f->dub_fb : k == 2 ? f->dub_tone : f->dub_mix, t);
        break;
    default: break;
    }
}
static void pad_knob_turn(int pad, int k, int32_t d)
{
    brk_padset_t *p = &set.pads;
    brk_fx_t *f = &set.fx;
    char t[16];
    if (!pad_knob_name(pad, k))
        return;
    switch (pad <= PAD_ROLL32 ? 0 : pad) {
    case 0:
        if (k == 0) p->roll_div[pad] = (uint8_t)clamp((int32_t)p->roll_div[pad] + d, 0, BRK_ROLL_DIVS - 1);
        else if (k == 1) p->roll_decay = knob_f(p->roll_decay, d, 0.02f, -0.9f, 0.9f);
        else if (k == 2) {               /* 0.1 a detent, 0.5 turned fast (a run of detents < 40 ms apart) */
            static uint32_t last, run;
            uint32_t now = now_ms();
            float v;
            run = now - last < 40u ? run + 1u : 0u;
            last = now;
            v = knob_f(p->roll_pitch, d, run >= 3u || d > 2 || d < -2 ? 0.5f : 0.1f, -12.0f, 12.0f);
            p->roll_pitch = (float)(int32_t)(v * 10.0f + (v < 0.0f ? -0.5f : 0.5f)) * 0.1f;   /* (on the tenth) */
        }
        else p->roll_level = (uint8_t)clamp((int32_t)(p->roll_level ? p->roll_level : 100u) + d * 5, 5, 100);
        break;
    case PAD_REVERSE: p->rev_speed = knob_f(p->rev_speed, d, 0.05f, 0.5f, 2.0f); break;
    case PAD_GLITCH:                     /* (the next part plays the new pattern) */
        if (k == 0) set.glt_grid = (uint8_t)clamp((int32_t)(set.glt_grid % BRK_GLT_GRIDS) + d, 0, BRK_GLT_GRIDS - 1);
        else if (k == 1) set.glt_bars = d > 0 ? 1u : 0u;
        else if (k == 2) set.glt_amount = (uint8_t)clamp((int32_t)set.glt_amount + d * 5, 0, 100);
        else set.glt_var = (uint8_t)clamp((int32_t)(set.glt_var ? set.glt_var : 1u) + d, 1, 99);
        break;
    case PAD_HALF:                       /* (MODE: the next press is the new mode's) */
        if (k == 0) set.half_mode = d > 0 ? 1u : 0u;
        else if (!doubling() && k == 1) p->half_speed = knob_f(p->half_speed, d, 0.05f, 0.25f, 0.75f);
        else if (!doubling()) set.half_pitch = (int8_t)clamp((int32_t)set.half_pitch + d, -12, 12);
        else if (k == 1) p->dbl_rate = (uint8_t)clamp((int32_t)(p->dbl_rate % BRK_DBL_RATES) + d, 0, BRK_DBL_RATES - 1);
        else if (k == 2) p->dbl_mode = (uint8_t)clamp((int32_t)(p->dbl_mode % BRK_DBL_MODES) + d, 0, BRK_DBL_MODES - 1);
        else p->dbl_pitch = knob_f(p->dbl_pitch, d, 1.0f, -12.0f, 12.0f);
        break;
    case PAD_TAPESTOP:                   /* (MODE: the next press is the new mode's) */
        if (k == 0) p->stop_mode = (uint8_t)clamp((int32_t)(p->stop_mode % BRK_STOP_MODES) + d, 0, BRK_STOP_MODES - 1);
        else if (k == 1) p->stop_beats = knob_f(p->stop_beats, d, 0.25f, 0.25f, 4.0f);
        else p->spin_steps = knob_f(p->spin_steps, d, 0.25f, 0.25f, 8.0f);
        break;
    case PAD_GATE:
        if (k == 0) p->gate_div = (uint8_t)clamp((int32_t)p->gate_div + d, 0, BRK_GATE_DIVS - 1);
        else p->gate_len = knob_f(p->gate_len, d, 0.05f, 0.1f, 0.9f);
        break;
    case PAD_RANDOM:
        if (k == 0) set.rnd_mode = (uint8_t)clamp((int32_t)(set.rnd_mode % BRK_RND_MODES) + d, 0, BRK_RND_MODES - 1);
        else if (k == 1) p->rnd_amount = knob_f(p->rnd_amount, d, 0.05f, 0.0f, 1.0f);
        else if (k == 2) p->rnd_pitch = knob_f(p->rnd_pitch, d, 1.0f, 0.0f, 12.0f);
        else if (set.rnd_mode % BRK_RND_MODES == RND_DRIFT)
            set.rnd_range = (uint8_t)clamp((int32_t)(set.rnd_range ? set.rnd_range : 1u) + d, 1, BRK_RND_RANGE);
        else set.rnd_twist = (uint8_t)clamp((int32_t)set.rnd_twist + d * 5, 0, 100);
        break;
    case PAD_FILTER:
        if (k == 0) f->flt_target = knob_f(f->flt_target, d, 0.04f, -1.0f, 1.0f);
        else if (k == 1) f->flt_res = knob_f(f->flt_res, d, 0.02f, 0.0f, 0.95f);
        else f->flt_speed = knob_f(f->flt_speed, d, 0.02f, 0.0f, 1.0f);
        break;
    case PAD_DUB:
        if (delay_slot() >= 0) {         /* the DELAY slot's own settings */
            fx_knob_turn((uint32_t)delay_slot(), k, d);
            return;
        }
        if (k == 0) f->dub_div = (uint8_t)clamp((int32_t)f->dub_div + d, 0, BRK_DUB_DIVS - 1);
        else if (k == 1) f->dub_fb = knob_f(f->dub_fb, d, 0.02f, 0.0f, 1.16f);   /* (over 100 %: it runs away,
                                                                                    * held by the loop's clip) */
        else if (k == 2) f->dub_tone = knob_f(f->dub_tone, d, 0.02f, 0.0f, 1.0f);
        else f->dub_mix = knob_f(f->dub_mix, d, 0.02f, 0.0f, 1.0f);
        break;
    default: break;
    }
    pad_knob_value(pad, k, t);
    say(pad_knob_name(pad, k), t);
    changed();
}
static uint32_t fx_hash(uint32_t x)      /* a stable pseudo-random number from x (the screen's dice) */
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    return x ^ (x >> 16);
}
