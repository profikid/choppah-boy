/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: the 16 patterns: their table (the length, what follows, the drum lanes) and the events recorded into
 * them, saved and loaded. (Part of main.c's unity build.) */
/* ------------------------------------------------------------------ patterns --- */
/* the patterns : 16 patterns, each a recording
 * of what was played over it (every slice key down and up, the pads, the layer, the knobs: ui/
 * rec.c) at the 16th's 1/120 (RC_TPS), and 16-step lanes for the kick, the snare and the hat. A take runs on from one
 * pattern into the next; its first pattern also holds how CHOPPAH was set when it began (its STATE), so it plays back
 * as it was played. The patterns' table is a store object (OBJ_PAT, magic PAT2); their events live in XDATA0 (an A/B
 * pair of copies: rc_save / rc_load), in memory while CHOPPAH runs. PRESETS picks a pattern: while playing it takes
 * over at the end of the one playing. (PAT1's 32 steps of slice, pitch and ratchet are gone with it: its lanes stay) */
#define NPAT 16u
#define PAT_STEPS 32u                    /* (the SEQ page's grid: 2 bars of 16ths) */
#define PAT_MAGIC 0x32544150u            /* "PAT2" */
#define PAT1_MAGIC 0x31544150u           /* "PAT1": 1.9's step patterns (their lanes kept) */
#define RC_TPS 120u                      /* ticks a 16th */
#define RC_SELF 0xFFu                    /* a pattern's next: itself */
#define PF_TAKE 1u                       /* a take begins in this pattern: its STATE at tick 0 */
#define RC_BARS_MAX 8u
enum { LANE_KICK, LANE_SNARE, LANE_HAT, NLANES };
typedef struct {
    uint16_t first, n;                   /* its events: rc_ev[first .. first + n), in time order */
    uint8_t bars;                        /* its length, 1..8 bars (0: nothing recorded: the break plays as it is) */
    uint8_t next;                        /* the pattern after it, 0..15, or RC_SELF (round again) */
    uint8_t flags;                       /* PF_TAKE */
    uint8_t quant;                       /* QUANT: 0..100 % of the way to the 16th, as it plays (the times stay) */
    uint16_t lane[NLANES];               /* bit n: the drum hits on step n of each bar */
    uint16_t rsv;
} pat_t;                                 /* 16 bytes */
static struct {
    uint32_t magic;
    uint32_t nev;                        /* the events in use (all patterns') */
    uint32_t ev_crc;                     /* their CRC-32 (the XDATA0 copy that goes with this table) */
    uint32_t rsv;
    pat_t p[NPAT];
} pats;
static int8_t pat_next = -1;             /* a pattern picked while playing: it starts at the end of the one playing */
/* an event: its tick in its pattern, what (RC_*), and its byte. A setting's change takes two or three slots (RC_SET8 /
 * RC_SET32, the offset's high bits in the op; then RC_CONT slots carrying the value in their tick field) */
typedef struct { uint16_t t; uint8_t op, a; } rc_ev_t;
enum { RC_CONT, RC_KEY_DN, RC_KEY_UP, RC_PAD_DN, RC_PAD_UP, RC_SHOT_DN, RC_SHOT_UP, RC_LOOP, RC_HALF, RC_JOG, RC_MC1,
       RC_MC2, RC_PFX, RC_ROLE, RC_CHROM_DN, RC_CHROM_UP, RC_NOPS,
       RC_SET8 = 0x80u, RC_SET32 = 0x90u };   /* (| the offset's bits 8..10) */
#define RC_SLOTS 1916u                   /* 7,664 B: one XDATA0 copy, two sectors less their 0xF00..0xFFF */
static rc_ev_t rc_ev[RC_SLOTS] __attribute__((aligned(4)));
static void pat_defaults(void)
{
    uint32_t i;
    pats.magic = PAT_MAGIC;
    pats.nev = 0u;
    pats.rsv = 0u;
    for (i = 0; i < NPAT; i++) {
        pat_t *p = &pats.p[i];
        p->first = p->n = 0u;
        p->bars = 0u;
        p->next = RC_SELF;
        p->flags = p->quant = 0u;
        p->lane[LANE_KICK] = p->lane[LANE_SNARE] = p->lane[LANE_HAT] = 0u;   /* the drums start empty */
        p->rsv = 0u;
    }
    pats.ev_crc = crc32_of((const uint8_t *)rc_ev, 0u);
}
static uint32_t rc_seq;                  /* the events' XDATA0 copy in use: its sequence number */
static void pat_load(void)               /* the table and its events; 1.9's PAT1: its lanes kept, its steps gone */
{
    int sz = store_size(OBJ_PAT);
    uint32_t i;
    if (sz == (int)sizeof pats && store_load(OBJ_PAT, &pats, sizeof pats) == sz && pats.magic == PAT_MAGIC &&
        pats.nev <= RC_SLOTS) {
        for (i = 0; i < NPAT; i++)       /* (each in range, or empty) */
            if (pats.p[i].first + pats.p[i].n > pats.nev || pats.p[i].bars > RC_BARS_MAX ||
                (pats.p[i].next >= NPAT && pats.p[i].next != RC_SELF))
                pats.p[i].first = pats.p[i].n = pats.p[i].bars = 0u, pats.p[i].next = RC_SELF;
        rc_load();
        return;
    }
    pat_defaults();
    if (sz == 4 + 16 * 136 && store_load(OBJ_PAT, rc_ev, sizeof rc_ev) == sz &&
        ((const uint32_t *)rc_ev)[0] == PAT1_MAGIC)
        for (i = 0; i < NPAT; i++) {     /* PAT1: 4 + 136 a pattern, its lanes at 128 */
            const uint8_t *q = (const uint8_t *)rc_ev + 4u + 136u * i + 128u;
            pats.p[i].lane[LANE_KICK] = (uint16_t)(q[0] | q[1] << 8);
            pats.p[i].lane[LANE_SNARE] = (uint16_t)(q[2] | q[3] << 8);
            pats.p[i].lane[LANE_HAT] = (uint16_t)(q[4] | q[5] << 8);
        }
    rc_seq = 0u;
}
static void pat_lanes_out(void)          /* the pattern's drum lanes: the engine plays their roles' slices */
{
    const pat_t *p = &pats.p[set.pattern % NPAT];
    brk_drum_lanes_ctx(eng, p->lane[LANE_KICK], p->lane[LANE_SNARE], p->lane[LANE_HAT]);
}
static void pat_apply(void)              /* the pattern playing to the engine: its lanes; the loop follows the break */
{
    uint32_t k;
    brk_step_t s;
    s.slice = BRK_NO_SLICE;
    s.on = 1u;
    s.pitch = 0;
    s.flags = 0u;
    s.ratchet = 1u;
    s.prob = 100u;
    s.rsv[0] = s.rsv[1] = 0u;
    for (k = 0; k < PAT_STEPS; k++)
        brk_step_set_ctx(eng, k, &s);
    pat_lanes_out();
}
/* the events in XDATA0: copy c (0, 1) is two sectors from 0x93000 + 0x2000 c, their bytes 0x000..0xEFF (0xF00..0xFFF
 * kept erased: the update loader's record, plat.h); the first sector's first 16 bytes its head: "REC1", a sequence
 * number, the bytes, their CRC-32. The newer copy whose CRC checks is the one; a save writes the other, its head last */
#define RC_MAGIC 0x31434552u             /* "REC1" */
#define RC_SEC_DATA 0xF00u
#define RC_COPY(c) (DATA_REC + 0x2000u * (c))
static uint32_t rc_at_byte(uint32_t c, uint32_t i)   /* byte i of copy c's events: its offset in the store */
{
    i += 16u;
    return RC_COPY(c) + (i < RC_SEC_DATA ? i : 0x1000u + (i - RC_SEC_DATA));
}
static int rc_copy_ok(uint32_t c, uint32_t *seq, uint32_t *n)
{
    const uint8_t *h = data_at(RC_COPY(c));
    uint32_t w[4], i, crc = ~0u;
    if (!h)
        return 0;
    for (i = 0; i < 16u; i++)
        ((uint8_t *)w)[i] = h[i];
    if (w[0] != RC_MAGIC || w[2] > sizeof rc_ev || (w[2] & 3u))
        return 0;
    for (i = 0; i < w[2]; i++) {         /* (crc32_of's, a byte at a time across the gap) */
        uint32_t k;
        crc ^= *data_at(rc_at_byte(c, i));
        for (k = 0; k < 8u; k++)
            crc = crc & 1u ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
    }
    if (~crc != w[3])
        return 0;
    *seq = w[1];
    *n = w[2];
    return 1;
}
static void rc_load(void)                /* boot: the events of the newer good copy, and they must be the table's */
{
    uint32_t s[2], n[2], ok[2], c, i;
    for (c = 0; c < 2u; c++)
        ok[c] = (uint32_t)rc_copy_ok(c, &s[c], &n[c]);
    c = ok[0] && ok[1] ? (s[1] - s[0] < 0x80000000u ? 1u : 0u) : ok[1] ? 1u : 0u;
    if (!ok[c] || n[c] / sizeof(rc_ev_t) != pats.nev) {
        pats.nev = 0u;
        for (i = 0; i < NPAT; i++)       /* (no events that go with the table: the recordings gone, the lanes kept) */
            pats.p[i].first = pats.p[i].n = pats.p[i].bars = 0u;
        rc_seq = ok[0] || ok[1] ? s[c] : 0u;
        return;
    }
    rc_seq = s[c];
    for (i = 0; i < n[c]; i++)
        ((uint8_t *)rc_ev)[i] = *data_at(rc_at_byte(c, i));
    if (crc32_of((const uint8_t *)rc_ev, n[c]) != pats.ev_crc) {
        pats.nev = 0u;
        for (i = 0; i < NPAT; i++)
            pats.p[i].first = pats.p[i].n = pats.p[i].bars = 0u;
    }
}
static uint8_t rc_dirty;                 /* the events changed since they were saved */
static int rc_save(void)                 /* SAVE: the events into the older copy, its head last (0: done) */
{
    uint32_t n = pats.nev * sizeof(rc_ev_t), c, k, w[4], a, b;
    if (!rc_dirty)
        return 0;
    c = rc_copy_ok(0u, &a, &b) && a == rc_seq ? 1u : 0u;   /* the one not in use */
    if (data_erase(RC_COPY(c)) || data_erase(RC_COPY(c) + 0x1000u))
        return -1;
    for (k = 0; k < n;) {                /* the events, up to each sector's 0xF00 */
        uint32_t at = rc_at_byte(c, k), room = RC_SEC_DATA - (at & 0xFFFu), m = n - k < room ? n - k : room;
        if (data_write(at, (const uint8_t *)rc_ev + k, m))
            return -1;
        k += m;
    }
    w[0] = RC_MAGIC;
    w[1] = rc_seq + 1u;
    w[2] = n;
    w[3] = crc32_of((const uint8_t *)rc_ev, n);
    if (data_write(RC_COPY(c), w, 16u) || !rc_copy_ok(c, &a, &b) || a != w[1])
        return -1;
    rc_seq = w[1];
    pats.ev_crc = w[3];
    rc_dirty = 0u;
    return 0;
}
