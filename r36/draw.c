/* SPDX-License-Identifier: MPL-2.0 */
/* CHOPPAH R36: drawing: colours, rectangles, shapes, the fonts (part of main.c's unity build).
 * The colours are CHOPPAH's amber theme: five steps from the rules to the values, the ground, the blocks, a warning. */
#include "r36_font.h"

/* ------------------------------------------------------------------------------------------------- drawing --- */
typedef struct {
    Uint8 r, g, b;
} col_t;
#define RGB565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
static uint16_t pal[5] = {RGB565(34, 34, 40), RGB565(74, 74, 82), RGB565(150, 150, 158), RGB565(232, 136, 30),
                          RGB565(255, 184, 70)};
static uint16_t th_bg, th_block = RGB565(24, 24, 30), th_warn = RGB565(255, 104, 72);
static col_t c565(uint16_t c) { return (col_t){(Uint8)((c >> 11 & 31) * 255 / 31), (Uint8)((c >> 5 & 63) * 255 / 63), (Uint8)((c & 31) * 255 / 31)}; }
#define COL_BG c565(th_bg)
#define COL_LINE c565(pal[0])
#define COL_DIM c565(pal[1])
#define COL_GRAY c565(pal[2])
#define COL_AMB c565(pal[3])
#define COL_HI c565(pal[4])
#define COL_BLOCK c565(th_block)
#define COL_WARN c565(th_warn)
static const col_t COL_WHITE = {255, 255, 255};
static col_t mixc(col_t a, col_t b, float t)
{
    return (col_t){(Uint8)(a.r + (b.r - a.r) * t), (Uint8)(a.g + (b.g - a.g) * t), (Uint8)(a.b + (b.b - a.b) * t)};
}

static void fill(int x, int y, int w, int h, col_t c)
{
    SDL_Rect r = {x, y, w, h};
    SDL_SetRenderDrawColor(g_ren, c.r, c.g, c.b, 255);
    SDL_RenderFillRect(g_ren, &r);
}
static void fill_a(int x, int y, int w, int h, col_t c, int a)
{
    SDL_Rect r = {x, y, w, h};
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g_ren, c.r, c.g, c.b, (Uint8)a);
    SDL_RenderFillRect(g_ren, &r);
    SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_NONE);
}
static void frame(int x, int y, int w, int h, int t, col_t c)
{
    fill(x, y, w, t, c);
    fill(x, y + h - t, w, t, c);
    fill(x, y, t, h, c);
    fill(x + w - t, y, t, h, c);
}

/* the fonts: Barlow Semi Condensed atlases (r36/tools/gen_font.py), one texture each, tinted when drawn */
static SDL_Texture *font_tex[2][R36_NSIZES];
static const r36_font_t *font_of(int bold, int size_i) { return (bold ? R36_BOLD : R36_SEMI)[size_i]; }
static SDL_Texture *font_texture(int bold, int i)
{
    const r36_font_t *f = font_of(bold, i);
    uint32_t *px;
    int k;
    if (font_tex[bold][i])
        return font_tex[bold][i];
    if (!(px = malloc((size_t)f->w * f->h * 4)))
        return 0;
    for (k = 0; k < f->w * f->h; k++)
        px[k] = (uint32_t)f->a[k] << 24 | 0xFFFFFFu;
    font_tex[bold][i] = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, f->w, f->h);
    if (font_tex[bold][i]) {
        SDL_UpdateTexture(font_tex[bold][i], 0, px, f->w * 4);
        SDL_SetTextureBlendMode(font_tex[bold][i], SDL_BLENDMODE_BLEND);
    }
    free(px);
    return font_tex[bold][i];
}
static int fsize(int px)                         /* the largest size whose line fits px */
{
    int i;
    for (i = R36_NSIZES - 1; i > 0; i--)
        if (font_of(0, i)->h <= px)
            return i;
    return 0;
}
static int txt_w(int bold, int si, const char *s)
{
    const r36_font_t *f = font_of(bold, si);
    int w = 0;
    for (; *s; s++)
        if (*s >= 32 && *s <= 126)
            w += f->adv[*s - 32];
    return w;
}
/* align: 0 left, 1 centre, 2 right of x; y the line's top */
static int text(int bold, int si, int x, int y, const char *s, col_t c, int align)
{
    const r36_font_t *f = font_of(bold, si);
    SDL_Texture *t = font_texture(bold, si);
    int w = txt_w(bold, si, s);
    if (align == 1)
        x -= w / 2;
    else if (align == 2)
        x -= w;
    if (!t)
        return w;
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    for (; *s; s++) {
        int i = (unsigned char)*s - 32;
        SDL_Rect src, dst;
        if (i < 0 || i > 94)
            continue;
        src = (SDL_Rect){f->x[i], 0, f->adv[i] + 1, f->h};
        dst = (SDL_Rect){x, y, f->adv[i] + 1, f->h};
        SDL_RenderCopy(g_ren, t, &src, &dst);
        x += f->adv[i];
    }
    return w;
}
/* text fitted into a width: the size given, smaller until it fits */
static void text_fit(int bold, int si, int x, int y, int w, const char *s, col_t c, int align)
{
    while (si > 0 && txt_w(bold, si, s) > w)
        si--;
    text(bold, si, x, y, s, c, align);
}


/* shapes by scanlines (SDL2 has rectangles only): a disc, a rounded box, a triangle */
static void fill_disc(int cx, int cy, int r, col_t c)
{
    int dy;
    for (dy = -r; dy <= r; dy++) {
        int dx = (int)sqrtf((float)(r * r - dy * dy));
        fill(cx - dx, cy + dy, 2 * dx + 1, 1, c);
    }
}
static void r_ring(int cx, int cy, int r, int t, col_t c)
{
    int dy;
    for (dy = -r; dy <= r; dy++) {
        int dx = (int)sqrtf((float)(r * r - dy * dy)), ri = r - t, dxi = abs(dy) < ri ? (int)sqrtf((float)(ri * ri - dy * dy)) : -1;
        if (dxi < 0)
            fill(cx - dx, cy + dy, 2 * dx + 1, 1, c);
        else {
            fill(cx - dx, cy + dy, dx - dxi, 1, c);
            fill(cx + dxi + 1, cy + dy, dx - dxi, 1, c);
        }
    }
}
static void fill_round(int x, int y, int w, int h, int r, col_t c)
{
    int i;
    if (r * 2 > h)
        r = h / 2;
    if (r * 2 > w)
        r = w / 2;
    fill(x, y + r, w, h - 2 * r, c);
    for (i = 0; i < r; i++) {
        float d = (float)(r - i) - 0.5f;
        int k = r - (int)sqrtf((float)(r * r) - d * d);
        fill(x + k, y + i, w - 2 * k, 1, c);
        fill(x + k, y + h - 1 - i, w - 2 * k, 1, c);
    }
}
static void fill_tri(float x0, float y0, float x1, float y1, float x2, float y2, col_t c)
{
    int y, ya = (int)fminf(y0, fminf(y1, y2)), yb = (int)fmaxf(y0, fmaxf(y1, y2));
    float P[3][2] = {{x0, y0}, {x1, y1}, {x2, y2}};
    for (y = ya; y <= yb; y++) {
        float lo = 1e9f, hi = -1e9f, yy = y + 0.5f;
        int e;
        for (e = 0; e < 3; e++) {
            float *a = P[e], *b = P[(e + 1) % 3];
            if ((yy >= a[1] && yy < b[1]) || (yy >= b[1] && yy < a[1])) {
                float x = a[0] + (yy - a[1]) * (b[0] - a[0]) / (b[1] - a[1]);
                lo = fminf(lo, x), hi = fmaxf(hi, x);
            }
        }
        if (hi >= lo)
            fill((int)lo, y, (int)(hi - lo + 1), 1, c);
    }
}
