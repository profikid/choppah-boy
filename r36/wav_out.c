/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH R36: what you hear, recorded to a WAV (the R36 menu's RECORD TO WAV; part of main.c's unity build):
 * recordings/choppah_2026-12-16_14-30-05.wav in the data folder, 16-bit stereo, 44.1 kHz. The sound thread leaves each
 * block in a buffer of its own, the main loop writes them out: the SD card never holds the sound up. */
#define WO_RING 131072u                  /* frames: 3 s of a card that stalls */
static int16_t wo_ring[WO_RING * 2u];
static uint32_t wo_w, wo_r;              /* frames in, out (atomic) */
static int wo_on;                        /* the sound thread writes into it (atomic) */
static int wo_lost;                      /* (the card too slow: some of it missing) */
static FILE *wo_f;
static uint32_t wo_frames;
static char wo_path[1200];

static void out_rec_write(const int16_t *lr, uint32_t n)   /* (the sound thread) */
{
    uint32_t w = __atomic_load_n(&wo_w, __ATOMIC_RELAXED), k;
    if (!__atomic_load_n(&wo_on, __ATOMIC_ACQUIRE))
        return;
    if (w - __atomic_load_n(&wo_r, __ATOMIC_ACQUIRE) + n > WO_RING) {
        __atomic_store_n(&wo_lost, 1, __ATOMIC_RELAXED);
        return;
    }
    for (k = 0; k < n; k++) {
        wo_ring[(w + k) % WO_RING * 2u] = lr[2u * k];
        wo_ring[(w + k) % WO_RING * 2u + 1u] = lr[2u * k + 1u];
    }
    __atomic_store_n(&wo_w, w + n, __ATOMIC_RELEASE);
}
static int wo_header(void)
{
    uint8_t h[44] = "RIFF....WAVEfmt ", *p = h + 4;
    uint32_t n = wo_frames * 4u;
    put32(&p, 36u + n);
    p = h + 16;
    put32(&p, 16u), put32(&p, 2u << 16 | 1u), put32(&p, 44100u), put32(&p, 176400u), put32(&p, 16u << 16 | 4u);
    memcpy(p, "data", 4), p += 4;
    put32(&p, n);
    return fseek(wo_f, 0, SEEK_SET) || fwrite(h, 1, 44, wo_f) != 44;
}
static int wo_drain(void)                /* what came in, into the file: 0 done */
{
    uint32_t w = __atomic_load_n(&wo_w, __ATOMIC_ACQUIRE), r = wo_r;
    while (r != w) {
        uint32_t at = r % WO_RING, n = w - r < WO_RING - at ? w - r : WO_RING - at;
        if (fwrite(&wo_ring[at * 2u], 4, n, wo_f) != n)
            return -1;
        r += n, wo_frames += n;
        __atomic_store_n(&wo_r, r, __ATOMIC_RELEASE);
    }
    return 0;
}
static void wav_out_stop(const char *why)
{
    int bad;
    if (!wo_f)
        return;
    __atomic_store_n(&wo_on, 0, __ATOMIC_RELEASE);
    bad = wo_drain();
    bad |= wo_header();
    bad |= fclose(wo_f) != 0;
    wo_f = 0;
    r36_log("recording: %s, %.1f s%s%s", wo_path, wo_frames / 44100.0, bad ? ", WRITE FAILED" : "", wo_lost ? ", PARTS LOST" : "");
    toast(bad || why ? "RECORDING CUT SHORT: %s" : wo_lost ? "RECORDED, WITH GAPS: %s" : "RECORDED: %s",
          why ? why : strrchr(wo_path, '/') + 1);
}
static void wav_out_toggle(void)
{
    time_t t = time(0);
    struct tm tm;
    size_t n;
    if (wo_f) {
        wav_out_stop(0);
        return;
    }
    localtime_r(&t, &tm);
    snprintf(wo_path, sizeof wo_path, "%s/recordings", g_dir);
    mkdirs(wo_path);
    n = strlen(wo_path);
    strftime(wo_path + n, sizeof wo_path - n, "/choppah_%Y-%m-%d_%H-%M-%S.wav", &tm);
    wo_frames = 0, wo_lost = 0;
    if (!(wo_f = fopen(wo_path, "wb")) || wo_header()) {
        if (wo_f)
            fclose(wo_f), wo_f = 0;
        toast("CAN'T WRITE A RECORDING");
        return;
    }
    wo_r = wo_w;
    __atomic_store_n(&wo_on, 1, __ATOMIC_RELEASE);
    toast("RECORDING TO WAV");
}
static void wav_out_poll(void)           /* (the main loop) */
{
    if (!wo_f)
        return;
    if (wo_drain())
        wav_out_stop("NO ROOM LEFT?");
    else if (wo_frames > 900000000u)     /* (a WAV's 4 GB: five and a half hours) */
        wav_out_stop(0);
}
