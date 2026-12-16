/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH BOY: what SAVE keeps, as 0.5 laid it out (part of main.c's unity build): the store's objects (the settings,
 * the patterns, the pack's state) and the data area (the pack's two banks, the recordings). saves.c writes the two as
 * one image: state.bin, the slots, the autosaves. The layout is the file format: 0.5's saves open here and back, so
 * nothing in it moves. */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_PAT, OBJ_RSV4, OBJ_MQ, OBJ_NOBJ };   /* (PANEL, BLE, RSV4: not used here,
                                          * kept as they came) */
#define STORE_MAX 3840u                  /* bytes an object */
#define DATA_REC 0x93000u                /* the recordings: two copies, 8 KB each */
#define DATA_PACK1 0x97000u              /* the pack's bank 1, 252 KB */
#define DATA_PACK2 0xE5000u              /* and bank 2, 92 KB */
#define DATA_BASE DATA_REC
#define DATA_TOP 0xFC000u
static uint8_t store[OBJ_NOBJ][STORE_MAX], data_area[DATA_TOP - DATA_BASE];
static int store_len[OBJ_NOBJ];          /* -1: nothing saved */
static uint32_t store_writes, data_writes;   /* every change (saves.c writes the file once they settle) */
static void storage_init(void)
{
    uint32_t i;
    for (i = 0; i < OBJ_NOBJ; i++)
        store_len[i] = -1;
    memset(data_area, 0xFF, sizeof data_area);
}
static int store_size(uint32_t obj) { return store_len[obj] > 0 ? store_len[obj] : -1; }
static int store_load(uint32_t obj, void *dst, uint32_t max)   /* -> its bytes, -1 none */
{
    int n = store_size(obj);
    if (n < 0)
        return -1;
    n = (uint32_t)n > max ? (int)max : n;
    memcpy(dst, store[obj], (size_t)n);
    return n;
}
static int store_save(uint32_t obj, const void *src, uint32_t len)
{
    if (len > STORE_MAX)
        return -1;
    memcpy(store[obj], src, len);
    store_len[obj] = (int)len;
    store_writes++;
    return 0;
}
static int data_ok(uint32_t at, uint32_t n) { return at >= DATA_BASE && at <= DATA_TOP && n <= DATA_TOP - at; }
static const uint8_t *data_at(uint32_t at) { return data_ok(at, 1u) ? &data_area[at - DATA_BASE] : 0; }
static int data_erase(uint32_t at)       /* 4 KB */
{
    if ((at & 0xFFFu) || !data_ok(at, 0x1000u))
        return -1;
    memset(&data_area[at - DATA_BASE], 0xFF, 0x1000u);
    data_writes++;
    return 0;
}
static int data_write(uint32_t at, const void *src, uint32_t n)
{
    if (!data_ok(at, n))
        return -1;
    memcpy(&data_area[at - DATA_BASE], src, n);
    data_writes++;
    return 0;
}
