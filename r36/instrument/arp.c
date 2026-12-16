/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the ARP page (part of main.c's unity build). The white keys play slices as on HOME. Each of the 11 black
 * keys is an effect pad: a slot of the FX library (all but MB COMP) over the whole mix after the chain, on while it is
 * held; SEL + its key latches it (SEL + it again lets it go); latched ones play on on the other pages. The key pressed
 * last, or SELECT, picks the one the page shows: PRESETS its effect, K1-K4 its settings, ARP again its next part (MAIN,
 * MORE, MOD). The engine has BRK_PAD_V pad voices: a key pressed gets one (a free one, else the oldest let go, else the
 * oldest), a key let go keeps its voice while it fades or its tail rings. ARP held on another page gives its black keys
 * while held. */

static uint8_t arp_mom, arp_used;        /* ARP held on another page: its keys meanwhile; a key played meanwhile */
static void pfx_say(uint32_t i)
{
    char n[8] = "PAD ";
    int_text((int32_t)i + 1, n + 4);
    say(n, pfx_latched >> i & 1u ? "HOLD" : BRK_FXT_NAME[pfx_at(i)->type % BRK_NFXT]);
}
static uint32_t pfx_pick(uint32_t on, uint32_t busy)   /* the voice a key pressed gets */
{
    uint32_t v, pass, best = BRK_PAD_V;
    for (v = 0; v < BRK_PAD_V; v++)
        if (!pfx_owner[v] && !(busy >> v & 1u))
            return v;
    for (pass = 0; pass < 2u && best == BRK_PAD_V; pass++)   /* the oldest let go (its tail cut), else the oldest */
        for (v = 0; v < BRK_PAD_V; v++) {
            uint32_t o = pfx_owner[v];
            if (!pass && o && on >> (o - 1u) & 1u)
                continue;
            if (best == BRK_PAD_V || (int32_t)(pfx_age[v] - pfx_age[best]) < 0)
                best = v;
        }
    return best;
}
/* every input: voices for the keys just turned on, free ones back, each voice's key's effect to the engine */
static void pfx_update(uint32_t now)
{
    static uint32_t was;
    uint32_t on = pfx_on(), busy = brk_fx_pad_busy_ctx(eng_fx), v, i;
    for (v = 0; v < BRK_PAD_V; v++) {    /* a key let go whose voice is quiet: the voice free */
        i = pfx_owner[v];
        if (i && !(on >> (i - 1u) & 1u) && !(busy >> v & 1u)) {
            pfx_vox[i - 1u] = 0u;
            pfx_owner[v] = 0u;
        }
    }
    for (i = 0; i < NPFX; i++)           /* (only as a key turns on: a key that lost its voice waits for a press) */
        if ((on & ~was) >> i & 1u && !pfx_vox[i] && pfx_at(i)->type != FXT_EMPTY) {
            v = pfx_pick(on, busy);
            if (pfx_owner[v]) {          /* taken over: that key quiet (a latched one let go, so it shows) */
                pfx_vox[pfx_owner[v] - 1u] = 0u;
                pfx_latched &= (uint16_t)~(1u << (pfx_owner[v] - 1u));
            }
            pfx_owner[v] = (uint8_t)(i + 1u);
            pfx_vox[i] = (uint8_t)(v + 1u);
            pfx_age[v] = now;
        }
    was = on;
    for (v = 0; v < BRK_PAD_V; v++)
        if (pfx_owner[v]) {
            i = pfx_owner[v] - 1u;
            brk_fx_set_pad_ctx(eng_fx, v, pfx_at(i), on >> i & 1u);
            brk_fx_set_fxx_ctx(eng_fx, BRK_FX_SLOTS + v, pfxx_at(i));
        }
}
/* SEL + FX on ARP with an effect pad shown: what it works on : the whole MIX, the LAYER (the loops and the
 * shots alone) or the BREAK (all but the layer) */
static void pad_target_step(void)
{
    brk_fxslot_t *f = pfx_at(pfx_sel);
    char t[12] = "PAD ";
    f->rsv[0] = (uint8_t)((f->rsv[0] + 1u) % PAD_TO_N);
    int_text((int32_t)pfx_sel + 1, t + 4);
    text_cat(t, " ON");
    say(t, PAD_TO_NAME[f->rsv[0]]);
    pfx_update(now_ms());
    changed();
}
static const char *pfx_short(uint32_t i) /* the foot's label: the key's effect in three letters (FILTER its mode) */
{
    static const char *const FX3[BRK_NFXT] = {"-", "LP", "CRN", "DRV", "PCH", "FLG", "RNG", "TRM", "VRB", "DLY", "EQ",
                                              "TPE", "MB", "CLP", "BGT"};
    const brk_fxslot_t *s = pfx_at(i);
    if (s->type == FXT_FILTER)
        return s->p[2] < 0.33f ? "LP" : s->p[2] < 0.67f ? "BP" : "HP";
    return FX3[s->type % BRK_NFXT];
}
static void arp_select(int32_t d)        /* SELECT: the black key shown */
{
    pfx_sel = (uint8_t)clamp((int32_t)pfx_sel + d, 0, (int32_t)NPFX - 1);
    pfx_part = 0u;
    pfx_say(pfx_sel);
}
static void arp_next_part(void)          /* ARP again: the shown key's next part (MAIN, MORE, MOD) */
{
    uint32_t n = fx_npages(pfx_at(pfx_sel)->type);
    pfx_part = (uint8_t)((pfx_part + 1u) % (n ? n : 1u));
    say("ARP", FXPG ? fx_part_name() : "MAIN");
}
/* the black keys on ARP (or with ARP held, anywhere): their effects, held, or latched with SEL */
static void arp_keys(uint32_t *kdn, uint32_t *kup, uint32_t btn, uint32_t now)
{
    uint32_t i;
    for (i = 0; i < NPFX; i++) {
        uint32_t b = 1u << BLACK_K[i];
        uint16_t m = (uint16_t)(1u << i);
        if (*kdn & b && (ui.page == PG_ARP || arp_mom)) {
            *kdn &= ~b;                  /* (not the pads' press) */
            arp_used = 1u;
            pfx_sel = (uint8_t)i, pfx_part = 0u;
            if (btn & 1u << B_SEL) {
                pfx_latched ^= m;
                ui.tap_combo = 1u;
            } else
                pfx_held |= m;
            pfx_say(i);
        }
        if (*kup & b && pfx_held & m) {
            pfx_held &= (uint16_t)~m;
            *kup &= ~b;
        }
    }
    pfx_update(now);
}
