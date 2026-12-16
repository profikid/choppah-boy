/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the pattern sequencer (SEQ), the drum lanes and REC. (Part of main.c's unity build.) */

/* ---- the pattern sequencer (SEQ) and the drum lanes (each hit a slice of its role: the Slice Map), REC */
enum { SL_BREAK1, SL_BREAK2, SL_KICK, SL_SNARE, SL_HAT, SL_SHOTS, NSEQL };
static const char *const SEQ_LANE_NAME[NSEQL] = {"HITS 1-16", "HITS 17-32", "KICK", "SNARE", "HAT", ""};
static const char *const LANE_NAME[NLANES] = {"KICK", "SNARE", "HAT"};
#define EDIT_SNAP 136u                   /* an edit snapshot's bytes: the largest target (an FX slot) */
typedef struct {
    brk_fxslot_t slot;
    brk_mbc_t mbc;
    brk_fxx_t fxx;
} undo_fx_t;
typedef struct {
    uint8_t valid, kind, index, side, swapped;
    uint16_t size;
    uint32_t when, what;
    uint8_t bytes[EDIT_SNAP];
} edit_snapshot_t;
/* Bounded snapshots: one target at a time, never sample buffers or the whole settings bank. */
static edit_snapshot_t undo_edit, ab_edit;
static pat_t *pat_now(void) { return &pats.p[set.pattern % NPAT]; }
static int seq_drum(void) { return ui.seq_lane >= SL_KICK && ui.seq_lane <= SL_HAT; }
static int ab_matches(uint8_t kind, uint8_t index)
{
    if (!ab_edit.valid)
        return 0;
    return ab_edit.kind == kind && ab_edit.index == index;
}
static void snapshot_swap(edit_snapshot_t *snap, uint8_t kind, uint8_t index, void *target, uint32_t size)
{
    uint32_t i;
    for (i = 0; i < size; i++) {
        uint8_t tmp = ((uint8_t *)target)[i];
        ((uint8_t *)target)[i] = snap->bytes[i];
        snap->bytes[i] = tmp;
    }
    snap->kind = kind;
    snap->index = index;
    snap->size = (uint16_t)size;
}
static void undo_mark_target(uint32_t what, uint8_t kind, uint8_t index, const void *src, uint32_t size)
{
    uint32_t now = now_ms(), i;
    if (size > sizeof undo_edit.bytes)
        return;
    if (!undo_edit.valid || undo_edit.kind != kind || undo_edit.index != index ||
        undo_edit.what != what || !undo_edit.when || now - undo_edit.when > 1500u) {
        for (i = 0; i < size; i++)
            undo_edit.bytes[i] = ((const uint8_t *)src)[i];
        undo_edit.valid = 1u;
        undo_edit.kind = kind;
        undo_edit.index = index;
        undo_edit.size = (uint16_t)size;
        undo_edit.what = what;
    }
    undo_edit.when = now;
    if (ab_matches(kind, index) && !ab_edit.swapped)
        ab_edit.side = 1u;              /* before the first swap, edits create B; later edits stay on their active side */
}
static void undo_mark_fx(uint32_t what, uint32_t slot)
{
    undo_fx_t x;
    uint8_t *p = (uint8_t *)&x;
    uint32_t i, now = now_ms();
    if (!undo_edit.valid || undo_edit.kind != SNAP_FX || undo_edit.index != (slot % BRK_FX_SLOTS) ||
        undo_edit.what != what || !undo_edit.when || now - undo_edit.when > 1500u) {
        x.slot = (*chs(slot % BRK_FX_SLOTS));
        x.mbc = (*chm(slot % BRK_FX_SLOTS));
        x.fxx = (*chx(slot % BRK_FX_SLOTS));
        for (i = 0; i < sizeof x; i++)
            undo_edit.bytes[i] = p[i];
        undo_edit.valid = 1u;
        undo_edit.kind = SNAP_FX;
        undo_edit.index = (uint8_t)(slot % BRK_FX_SLOTS);
        undo_edit.size = (uint16_t)sizeof x;
        undo_edit.what = what;
    }
    undo_edit.when = now_ms();
    if (ab_matches(SNAP_FX, (uint8_t)(slot % BRK_FX_SLOTS)) && !ab_edit.swapped)
        ab_edit.side = 1u;
}
static void undo_mark(uint32_t what)
{
    undo_mark_target(what, SNAP_PATTERN, (uint8_t)(set.pattern % NPAT), pat_now()->lane, sizeof pat_now()->lane);
}
static void undo_swap(void)
{
    uint32_t i;
    char detail[24];
    detail[0] = 0;
    if (!undo_edit.valid) {
        say_warn("UNDO", "NOTHING YET");
        return;
    }
    if (undo_edit.kind == SNAP_FX) {
        undo_fx_t x;
        x.slot = (*chs(undo_edit.index));
        x.mbc = (*chm(undo_edit.index));
        x.fxx = (*chx(undo_edit.index));
        for (i = 0; i < sizeof x; i++) {
            uint8_t t = ((uint8_t *)&x)[i];
            ((uint8_t *)&x)[i] = undo_edit.bytes[i];
            undo_edit.bytes[i] = t;
        }
        (*chs(undo_edit.index)) = x.slot;
        (*chm(undo_edit.index)) = x.mbc;
        (*chx(undo_edit.index)) = x.fxx;
        settings_apply();
        text_cat(detail, "FX SLOT ");
        int_text((int32_t)undo_edit.index + 1, detail + 8);
    } else {
        void *target = 0;
        uint32_t size = undo_edit.size;
        if (undo_edit.kind == SNAP_PATTERN && undo_edit.index < NPAT)
            target = pats.p[undo_edit.index].lane;   /* (a pattern's lanes: its recording isn't undone) */
        if (!target || size > sizeof undo_edit.bytes) {
            say_warn("UNDO", "NOT AVAILABLE");
            return;
        }
        snapshot_swap(&undo_edit, undo_edit.kind, undo_edit.index, target, size);
        if (undo_edit.kind == SNAP_PATTERN) {
            if (undo_edit.index == set.pattern % NPAT)
                pat_apply();
            text_cat(detail, "PATTERN ");
            int_text((int32_t)undo_edit.index + 1, detail + 8);
        }
    }
    undo_edit.when = 0u;
    ab_invalidate();                     /* the compare snapshot may no longer describe the restored edit state */
    set_dirty = 1u;
    say("UNDO", detail);
}
static int ab_swap_target(uint8_t kind, uint8_t index, void *target, uint32_t size)
{
    uint32_t i;
    if (size > sizeof ab_edit.bytes)
        return -1;
    if (!ab_edit.valid || ab_edit.kind != kind || ab_edit.index != index || ab_edit.size != size) {
        for (i = 0; i < size; i++)
            ab_edit.bytes[i] = ((uint8_t *)target)[i];
        ab_edit.valid = 1u;
        ab_edit.kind = kind;
        ab_edit.index = index;
        ab_edit.side = 0u;
        ab_edit.swapped = 0u;
        ab_edit.size = (uint16_t)size;
        undo_edit.when = 0u;
        return 0;
    }
    snapshot_swap(&ab_edit, kind, index, target, size);
    ab_edit.swapped = 1u;
    ab_edit.side ^= 1u;
    undo_edit.when = 0u;
    if (kind == SNAP_PATTERN)
        pat_apply();
    set_dirty = 1u;
    return ab_edit.side ? 2 : 1;
}
static void ab_invalidate(void)
{
    ab_edit.valid = 0u;
}
static int ab_swap_fx(uint32_t slot)
{
    undo_fx_t x;
    uint8_t *p = (uint8_t *)&x;
    uint32_t i, k = slot % BRK_FX_SLOTS;
    x.slot = (*chs(k));
    x.mbc = (*chm(k));
    x.fxx = (*chx(k));
    if (!ab_edit.valid || ab_edit.kind != SNAP_FX || ab_edit.index != k || ab_edit.size != sizeof x) {
        for (i = 0; i < sizeof x; i++)
            ab_edit.bytes[i] = p[i];
        ab_edit.valid = 1u;
        ab_edit.kind = SNAP_FX;
        ab_edit.index = (uint8_t)k;
        ab_edit.side = 0u;
        ab_edit.swapped = 0u;
        ab_edit.size = (uint16_t)sizeof x;
        undo_edit.when = 0u;
        return 0;
    }
    for (i = 0; i < sizeof x; i++) {
        uint8_t t = p[i];
        p[i] = ab_edit.bytes[i];
        ab_edit.bytes[i] = t;
    }
    (*chs(k)) = x.slot;
    (*chm(k)) = x.mbc;
    (*chx(k)) = x.fxx;
    settings_apply();
    ab_edit.swapped = 1u;
    ab_edit.side ^= 1u;
    undo_edit.when = 0u;
    set_dirty = 1u;
    return ab_edit.side ? 2 : 1;
}
static void lane_toggle(uint32_t l, uint32_t i)
{
    pat_t *p = pat_now();
    undo_mark(UNDO_LANE_TOGGLE);
    p->lane[l] ^= (uint16_t)(1u << i);
    pat_lanes_out();
    say_int(p->lane[l] >> i & 1u ? LANE_NAME[l] : "OFF", (int32_t)i + 1, "");
    set_dirty = 1u;
}
static int playing_now(void)
{
    brk_status_t st;
    brk_status_ctx(eng, &st);
    return st.playing;
}
/* K1-K4 on a drum lane (SEQ): FILL n hits spread evenly (Euclidean, from the downbeat), ROTATE it a step,
 * CLEAR (left) or four on the floor (right), COPY the previous pattern's lane */
static void lane_knob(int i, int32_t d)
{
    static const char *const NAME[4] = {"FILL", "ROTATE", "LANE", "COPY"};
    uint32_t l = ui.seq_lane - SL_KICK, m = pat_now()->lane[l], n = 0u, k;
    char t[16];
    undo_mark(UNDO_LANE + (uint32_t)i);
    if (i == 0) {
        for (k = m; k; k >>= 1)
            n += k & 1u;
        n = (uint32_t)clamp((int32_t)n + (d > 0 ? 1 : -1), 0, 16);
        for (m = 0u, k = 0u; k < 16u; k++)
            if (k * n % 16u < n)
                m |= 1u << k;
    } else if (i == 1)                   /* right: later */
        m = (d > 0 ? m << 1 | m >> 15 : m >> 1 | m << 15) & 0xFFFFu;
    else if (i == 2)
        m = d > 0 ? 0x1111u : 0u;
    else
        m = pats.p[(set.pattern + NPAT - 1u) % NPAT].lane[l];
    pat_now()->lane[l] = (uint16_t)m;
    pat_lanes_out();
    set_dirty = 1u;
    seq_value(i, t);
    say(NAME[i], i == 2 ? (m ? "4X4" : "CLEARED") : t);
}
static void pattern_go(int32_t want)      /* pattern want (playing: at the loop's end); a program change out */
{
    if (playing_now())
        pat_next = (int8_t)want;         /* (rc_poll turns to it at the end of the one playing) */
    else {
        set.pattern = (uint8_t)want;
        pat_apply();
        set_dirty = 1u;
    }
    say_int(playing_now() ? "NEXT PATTERN" : "PATTERN", want + 1, "");
}
static void pattern_pick(int32_t d)      /* PRESETS: the next or previous pattern */
{
    int32_t cur = pat_next >= 0 ? pat_next : set.pattern;
    pattern_go((cur + (d > 0 ? 1 : (int32_t)NPAT - 1)) % (int32_t)NPAT);
}
