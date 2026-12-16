/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH R36: what SAVE keeps in a file, save slots and autosave (part of main.c's unity build).
 *
 * state.bin is the store (instrument/storage.c): its objects (settings, patterns, the pack's state...) and the data area
 * (the pack's breaks, the recordings). It is written whenever either changes (SAVE, a pack coming in), so the next start
 * carries on with it. The format is 0.5's, both ways. Before this version first writes over a state.bin of 0.5's, a copy
 * of it is kept as state-0.5.bin; one that can't be read is put aside as state.bin.unreadable, never written over.
 *
 * A save (.chsave) is a snapshot of everything as it is now, unsaved changes too: what SAVE would write, taken
 * without SAVE's side effects (the store and what SAVE has to keep are left alone), plus the pack. Eight slots
 * are yours (SAVE TO SLOT); the autosaves are apart: every few minutes while something changed (the R36 menu sets
 * how often), and when CHOPPAH quits, each its own file, the newest AUTOSAVE_KEEP kept. Named like
 *     AUTOSAVE  TUE 08 DEC 2026  15:42
 * (the day, its month in letters, the year in full and a 24-hour clock: no one reads 08/12 the wrong way round).
 * Loading one restarts CHOPPAH with it. */

#define SAVE_MAGIC "CHR36SV1"
#define USER_SLOTS 8
#define AUTOSAVE_KEEP 12
static int pref_autosave_min = 5;        /* 0 off, else minutes */
static int pref_layout;                  /* 0 panels, 1 full screen */
static uint8_t g_state_frozen;           /* a load restarts: don't write the old store over the new */
static int pref_native;                  /* this version has written state.bin (0.5 leaves the mark out) */
static void prefs_save(void);
static int pref_quality = 22050;         /* the sample editor's pack: 22050, 16000 or 11025 Hz */
static uint32_t as_last_saved_t;         /* the last autosave (Unix time), for the status line */
static void autosave_now(const char *why, int force);

static uint32_t crc32_buf(uint32_t c, const uint8_t *p, size_t n)
{
    static uint32_t T[256];
    uint32_t k, i;
    if (!T[1])
        for (i = 0; i < 256; i++) {
            uint32_t v = i;
            for (k = 0; k < 8; k++)
                v = v >> 1 ^ (0xEDB88320u & (0u - (v & 1u)));
            T[i] = v;
        }
    c = ~c;
    while (n--)
        c = T[(c ^ *p++) & 0xFFu] ^ c >> 8;
    return ~c;
}
static void put32(uint8_t **p, uint32_t v)
{
    (*p)[0] = (uint8_t)v, (*p)[1] = (uint8_t)(v >> 8), (*p)[2] = (uint8_t)(v >> 16), (*p)[3] = (uint8_t)(v >> 24);
    *p += 4;
}
static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* ---------------------------------------------------------------------------------------- writing in the back --- */
/* a file written by a thread of its own (the sound never waits on the SD card): tmp, then renamed over */
typedef struct {
    char path[1100];
    uint8_t *buf;
    size_t n;
} job_t;
static SDL_atomic_t jobs_running;
static int write_file(const char *path, const uint8_t *buf, size_t n)
{
    char tmp[1200];
    FILE *f;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!(f = fopen(tmp, "wb")))
        return -1;
    if (fwrite(buf, 1, n, f) != n) {
        fclose(f);
        remove(tmp);
        return -1;
    }
    fflush(f);
    fsync(fileno(f));
    fclose(f);
    return rename(tmp, path);
}
static int job_run(void *u)
{
    job_t *j = u;
    if (write_file(j->path, j->buf, j->n))
        r36_log("could not write %s: %s", j->path, strerror(errno));
    free(j->buf);
    free(j);
    SDL_AtomicAdd(&jobs_running, -1);
    return 0;
}
static void write_later(const char *path, uint8_t *buf, size_t n)   /* takes buf */
{
    job_t *j = malloc(sizeof *j);
    SDL_Thread *t;
    if (!j) {
        free(buf);
        return;
    }
    snprintf(j->path, sizeof j->path, "%s", path);
    j->buf = buf, j->n = n;
    SDL_AtomicAdd(&jobs_running, 1);
    if ((t = SDL_CreateThread(job_run, "save", j)))
        SDL_DetachThread(t);
    else
        job_run(j);
}
static void jobs_wait(void)
{
    uint32_t t0 = SDL_GetTicks();
    while (SDL_AtomicGet(&jobs_running) > 0 && SDL_GetTicks() - t0 < 5000u)
        SDL_Delay(5);
}

static uint8_t *file_read(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    long len;
    uint8_t *b = 0;
    if (!f)
        return 0;
    fseek(f, 0, SEEK_END);
    len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len > 0 && (b = malloc((size_t)len)) && fread(b, 1, (size_t)len, f) != (size_t)len) {
        free(b);
        b = 0;
    }
    fclose(f);
    *n = b ? (size_t)len : 0;
    return b;
}

/* ------------------------------------------------------------------------------------------ the image itself --- */
/* the store's objects and the data area: OBJS u32, each object's length (0xFFFFFFFF: none) and bytes, the data
 * area's length and bytes */
#define DATA_BYTES (DATA_TOP - DATA_BASE)
static size_t image_size(void) { return 4u + OBJ_NOBJ * (4u + STORE_MAX) + 4u + DATA_BYTES; }
static uint8_t *image_put(uint8_t *p)
{
    uint32_t o;
    put32(&p, OBJ_NOBJ);
    for (o = 0; o < OBJ_NOBJ; o++) {
        put32(&p, store_len[o] < 0 ? 0xFFFFFFFFu : (uint32_t)store_len[o]);
        if (store_len[o] > 0) {
            memcpy(p, store[o], (size_t)store_len[o]);
            p += store_len[o];
        }
    }
    put32(&p, DATA_BYTES);
    memcpy(p, data_area, DATA_BYTES);
    return p + DATA_BYTES;
}
static int image_get(const uint8_t *p, size_t n)   /* into the store and the data area: 0, -1 bad (nothing changed) */
{
    const uint8_t *q = p, *end = p + n;
    uint32_t o, cnt, len;
    if (n < 8)
        return -1;
    cnt = get32(q), q += 4;
    if (cnt > 64)
        return -1;
    for (o = 0; o < cnt; o++) {                 /* (checked whole first) */
        if (q + 4 > end)
            return -1;
        len = get32(q), q += 4;
        if (len != 0xFFFFFFFFu) {
            if (len > STORE_MAX || q + len > end)
                return -1;
            q += len;
        }
    }
    if (q + 4 > end || get32(q) != DATA_BYTES || q + 4 + DATA_BYTES > end)
        return -1;
    q = p + 4;
    for (o = 0; o < OBJ_NOBJ; o++)
        store_len[o] = -1;
    for (o = 0; o < cnt; o++) {
        len = get32(q), q += 4;
        if (len == 0xFFFFFFFFu)
            continue;
        if (o < OBJ_NOBJ) {
            memcpy(store[o], q, len);
            store_len[o] = len ? (int)len : -1;
        }
        q += len;
    }
    memcpy(data_area, q + 4, DATA_BYTES);
    return 0;
}

/* ---------------------------------------------------------------------------------------- state.bin: the store --- */
static uint32_t st_writes_seen, st_changed_t;
static void state_path(char *p, size_t n) { snprintf(p, n, "%s/state.bin", g_dir); }
static void state_load(void)
{
    char p[1100];
    FILE *f;
    long n;
    uint8_t *b;
    state_path(p, sizeof p);
    if (!(f = fopen(p, "rb"))) {
        r36_log("no state.bin yet: a first start");
        return;
    }
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = malloc((size_t)n);
    if (b && fread(b, 1, (size_t)n, f) == (size_t)n && n > 12 && !memcmp(b, "CHR36ST1", 8) &&
        crc32_buf(0, b + 8, (size_t)n - 12) == get32(b + n - 4) && !image_get(b + 8, (size_t)n - 12))
        r36_log("state.bin loaded");
    else {
        char q[1200];
        snprintf(q, sizeof q, "%s.unreadable", p);
        r36_log("state.bin unreadable: put aside as %s", q);
        rename(p, q);
    }
    free(b);
    fclose(f);
    st_writes_seen = store_writes + data_writes;
}
static void state_keep_05(void)          /* the state.bin 0.5 left, once, before this version's first write over it */
{
    char p[1100], q[1100];
    uint8_t *b;
    size_t n;
    if (pref_native)
        return;
    snprintf(q, sizeof q, "%s/state-0.5.bin", g_dir);
    state_path(p, sizeof p);
    if (access(q, F_OK) && (b = file_read(p, &n))) {
        if (write_file(q, b, n))
            r36_log("could not write %s", q);
        free(b);
    }
    pref_native = 1;
    prefs_save();
}
static void state_save(int now)
{
    char p[1100];
    size_t n = 8 + image_size() + 4;
    uint8_t *b, *e;
    if (g_state_frozen)
        return;
    state_keep_05();
    if (!(b = malloc(n)))
        return;
    memcpy(b, "CHR36ST1", 8);
    e = image_put(b + 8);
    put32(&e, crc32_buf(0, b + 8, (size_t)(e - b - 8)));
    state_path(p, sizeof p);
    if (now) {
        if (write_file(p, b, (size_t)(e - b)))
            r36_log("could not write %s", p);
        free(b);
    } else
        write_later(p, b, (size_t)(e - b));
}
static void state_poll(void)                    /* the store changed: into the file, once it settles */
{
    uint32_t w = store_writes + data_writes;
    if (w != st_writes_seen) {
        st_writes_seen = w;
        st_changed_t = SDL_GetTicks() | 1u;
    } else if (st_changed_t && SDL_GetTicks() - st_changed_t > 700u) {
        st_changed_t = 0;
        state_save(0);
    }
}

/* ------------------------------------------------------------------------------------------------ a snapshot --- */
/* everything as it is: what SAVE would write (the settings as yours, the recordings, the pack's state), taken into
 * the image, then the store and the app's own bookkeeping put back exactly as they were */
static uint8_t *snap_store_bak, *snap_data_bak;
static uint8_t *snapshot(size_t *len, const char *name)
{
    size_t n = 8 + 4 + 4 + 64 + 64 + image_size() + 4;
    uint8_t *b = malloc(n), *e;
    int store_len_bak[OBJ_NOBJ];
    uint32_t sw = store_writes, dw = data_writes, rs = rc_seq, ec = pats.ev_crc, ms = mq_saved;
    uint8_t rd = rc_dirty;
    char note[64];
    time_t now = time(0);
    if (!b)
        return 0;
    if (!snap_store_bak)
        snap_store_bak = malloc(sizeof store), snap_data_bak = malloc(DATA_BYTES);
    if (!snap_store_bak || !snap_data_bak) {
        free(b);
        return 0;
    }
    memcpy(snap_store_bak, store, sizeof store);
    memcpy(store_len_bak, store_len, sizeof store_len);
    memcpy(snap_data_bak, data_area, DATA_BYTES);
    rc_dirty = 1u;                               /* (SAVE's three objects, as save_all writes them) */
    (void)rc_save();
    rc_yours(1);
    (void)store_save(OBJ_SETTINGS, &set, sizeof set);
    rc_yours(0);
    (void)store_save(OBJ_PAT, &pats, sizeof pats);
    (void)store_save(OBJ_MQ, &mq, sizeof mq);

    memcpy(b, SAVE_MAGIC, 8);
    e = b + 8;
    put32(&e, 1u);
    put32(&e, (uint32_t)now);
    memset(e, 0, 128);
    snprintf((char *)e, 64, "%s", name);
    snprintf(note, sizeof note, "%s  %u.%u BPM", break_name(set.brk), set.tempo_x10 / 10u, set.tempo_x10 % 10u);
    snprintf((char *)e + 64, 64, "%s", note);
    e = image_put(e + 128);
    put32(&e, crc32_buf(0, b, (size_t)(e - b)));
    *len = (size_t)(e - b);

    memcpy(store, snap_store_bak, sizeof store);   /* the store and the app as they were */
    memcpy(store_len, store_len_bak, sizeof store_len);
    memcpy(data_area, snap_data_bak, DATA_BYTES);
    store_writes = sw, data_writes = dw;
    rc_seq = rs, pats.ev_crc = ec, mq_saved = ms, rc_dirty = rd;
    return b;
}
/* on quit: CHOPPAH as you leave it (as if you'd pressed SAVE), so the next start carries on where you were */
static void state_resume_save(void)
{
    size_t n, k;
    uint8_t *s, *b;
    char p[1100];
    jobs_wait();
    if (g_state_frozen || !(s = snapshot(&n, "RESUME")))
        return;
    k = n - 144 - 4;                             /* the image alone */
    if ((b = malloc(8 + k + 4))) {
        uint8_t *e = b + 8;
        memcpy(b, "CHR36ST1", 8);
        memcpy(e, s + 144, k);
        e += k;
        put32(&e, crc32_buf(0, b + 8, k));
        state_keep_05();
        state_path(p, sizeof p);
        if (write_file(p, b, (size_t)(e - b)))
            r36_log("could not write %s", p);
        free(b);
    }
    free(s);
}
typedef struct {
    char file[256], name[64], note[64];
    uint32_t time;
    int ok;
} save_info_t;
static int save_info(const char *path, save_info_t *si)
{
    FILE *f = fopen(path, "rb");
    uint8_t h[8 + 8 + 128];
    memset(si, 0, sizeof *si);
    if (!f)
        return -1;
    if (fread(h, 1, sizeof h, f) == sizeof h && !memcmp(h, SAVE_MAGIC, 8)) {
        si->time = get32(h + 12);
        memcpy(si->name, h + 16, 63);
        memcpy(si->note, h + 80, 63);
        si->ok = 1;
    }
    fclose(f);
    return si->ok ? 0 : -1;
}

/* "TUE 08 DEC 2026  15:42" */
static void fmt_time(char *out, size_t n, uint32_t t)
{
    static const char *const D[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static const char *const M[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    time_t tt = (time_t)t;
    struct tm tm;
    localtime_r(&tt, &tm);
    snprintf(out, n, "%s %02d %s %04d  %02d:%02d", D[tm.tm_wday], tm.tm_mday, M[tm.tm_mon], tm.tm_year + 1900,
             tm.tm_hour, tm.tm_min);
}

static void saves_dir(char *p, size_t n) { snprintf(p, n, "%s/saves", g_dir); }
static void slot_path(char *p, size_t n, int slot) { snprintf(p, n, "%s/saves/slot%d.chsave", g_dir, slot + 1); }

static int slot_save(int slot)
{
    char p[1100], nm[64];
    size_t n;
    uint8_t *b;
    saves_dir(p, sizeof p);
    mkdirs(p);
    snprintf(nm, sizeof nm, "SLOT %d", slot + 1);
    if (!(b = snapshot(&n, nm)))
        return -1;
    slot_path(p, sizeof p, slot);
    write_later(p, b, n);
    toast("SAVED TO SLOT %d", slot + 1);
    return 0;
}

/* a save in: the store becomes it and CHOPPAH starts again (main's restart) */
static int save_load(const char *path)
{
    size_t n;
    uint8_t *b = file_read(path, &n);
    int rc = -1;
    if (b && n > 8 + 8 + 128 + 4 && !memcmp(b, SAVE_MAGIC, 8) && crc32_buf(0, b, n - 4) == get32(b + n - 4)) {
        autosave_now("BEFORE LOAD", 0);            /* (what was playing, kept: a load is never a loss) */
        jobs_wait();
        if (!image_get(b + 8 + 8 + 128, n - 8 - 8 - 128 - 4)) {
            state_save(1);
            g_state_frozen = 1;
            g_restart = g_quit = 1;
            rc = 0;
        }
    }
    free(b);
    if (rc)
        toast("THAT SAVE IS DAMAGED");
    return rc;
}

/* ------------------------------------------------------------------------------------------------- autosave --- */
static uint32_t as_last_t, as_last_crc;
static int as_cmp(const void *a, const void *b) { return strcmp(*(char *const *)b, *(char *const *)a); }
static int autosave_list(char ***out)            /* the autosaves' file names, the newest first */
{
    char p[1100];
    DIR *d;
    struct dirent *de;
    char **v = 0;
    int n = 0, cap = 0;
    saves_dir(p, sizeof p);
    if (!(d = opendir(p))) {
        *out = 0;
        return 0;
    }
    while ((de = readdir(d))) {
        if (strncmp(de->d_name, "auto_", 5) || !strstr(de->d_name, ".chsave"))
            continue;
        if (n == cap)
            v = realloc(v, (size_t)(cap = cap ? cap * 2 : 16) * sizeof *v);
        v[n++] = strdup(de->d_name);
    }
    closedir(d);
    if (n)
        qsort(v, (size_t)n, sizeof *v, as_cmp);
    *out = v;
    return n;
}
static void list_free(char **v, int n)
{
    while (n--)
        free(v[n]);
    free(v);
}
static void autosave_now(const char *why, int force)
{
    char p[1100], nm[64], when[40];
    size_t n;
    uint8_t *b;
    uint32_t c;
    time_t t = time(0);
    struct tm tm;
    char **v;
    int k;
    if (g_state_frozen)
        return;
    if (!(b = snapshot(&n, "")))
        return;
    c = crc32_buf(0, b + 8 + 8 + 128, n - 8 - 8 - 128 - 4);   /* (what it holds, not when) */
    if (c == as_last_crc && !force) {
        free(b);
        return;
    }
    as_last_crc = c;
    fmt_time(when, sizeof when, (uint32_t)t);
    snprintf(nm, sizeof nm, "AUTOSAVE  %s", when);
    memset(b + 16, 0, 64);
    memcpy(b + 16, nm, strlen(nm));
    put32(&(uint8_t *){b + n - 4}, crc32_buf(0, b, n - 4));
    saves_dir(p, sizeof p);
    mkdirs(p);
    localtime_r(&t, &tm);
    snprintf(p + strlen(p), sizeof p - strlen(p), "/auto_%04d-%02d-%02d_%02d-%02d-%02d.chsave", tm.tm_year + 1900,
             tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    if (!strcmp(why, "ON QUIT")) {
        if (write_file(p, b, n))
            r36_log("autosave: could not write %s", p);
        free(b);
    } else
        write_later(p, b, n);
    r36_log("autosave (%s): %s", why, p);
    as_last_t = SDL_GetTicks();
    as_last_saved_t = (uint32_t)t;
    k = autosave_list(&v);                       /* the oldest out */
    while (k > AUTOSAVE_KEEP) {
        char q[1400];
        k--;
        saves_dir(q, sizeof q);
        snprintf(q + strlen(q), sizeof q - strlen(q), "/%s", v[k]);
        remove(q);
    }
    list_free(v, k < AUTOSAVE_KEEP ? k : AUTOSAVE_KEEP);
}
static void autosave_poll(void)
{
    if (!pref_autosave_min || ui_mode == 2)
        return;
    if (!as_last_t)
        as_last_t = SDL_GetTicks();
    if (SDL_GetTicks() - as_last_t >= (uint32_t)pref_autosave_min * 60000u) {
        as_last_t = SDL_GetTicks();
        autosave_now("TIMER", 0);
    }
}

/* ------------------------------------------------------------------------------------------- the shell's own --- */
static void prefs_load(void)
{
    char p[1100], k[32];
    int v;
    FILE *f;
    snprintf(p, sizeof p, "%s/r36.conf", g_dir);
    if (!(f = fopen(p, "r")))
        return;
    while (fscanf(f, " %31[^=]=%d", k, &v) == 2) {
        if (!strcmp(k, "autosave"))
            pref_autosave_min = v;
        else if (!strcmp(k, "layout"))
            pref_layout = v;
        else if (!strcmp(k, "quality"))
            pref_quality = v == 16000 || v == 11025 ? v : 22050;
        else if (!strcmp(k, "native"))
            pref_native = v;
        else if (!strcmp(k, "volume"))
            master = (uint32_t)(v < 0 ? 0 : v > 4096 ? 4096 : v);
    }
    fclose(f);
}
static void prefs_save(void)
{
    char p[1100];
    FILE *f;
    snprintf(p, sizeof p, "%s/r36.conf", g_dir);
    if (!(f = fopen(p, "w")))
        return;
    fprintf(f, "autosave=%d\nlayout=%d\nvolume=%u\nquality=%d\nnative=%d\n", pref_autosave_min, pref_layout, master, pref_quality,
            pref_native);
    fclose(f);
}
