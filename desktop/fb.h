/* Powscrate OS — fb.h
 * Mini-bibliothèque graphique pour framebuffer Linux (/dev/fb0).
 * Rendu logiciel : libc, libm et rastériseur TrueType embarqué.
 * Supporte aussi un mode "capture" (buffer en RAM + export PPM),
 * utilisé pour tester le bureau sans écran.
 */
#ifndef POWSCRATE_FB_H
#define POWSCRATE_FB_H

#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <math.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/fb.h>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "vendor/stb_truetype.h"
#pragma GCC diagnostic pop
#include "font-data.h"

/* ---------- Couleurs : format interne 0xRRGGBB ---------- */
#define RGB(r, g, b) (((uint32_t)((r) & 255) << 16) | ((uint32_t)((g) & 255) << 8) | (uint32_t)((b) & 255))
static inline int R_(uint32_t c) { return (c >> 16) & 255; }
static inline int G_(uint32_t c) { return (c >> 8) & 255; }
static inline int B_(uint32_t c) { return c & 255; }
static inline uint32_t blend(uint32_t fg, uint32_t bg, int alpha) {
    if (alpha <= 0) return bg;
    if (alpha >= 255) return fg;
    int r = (R_(fg) * alpha + R_(bg) * (255 - alpha)) / 255;
    int g = (G_(fg) * alpha + G_(bg) * (255 - alpha)) / 255;
    int b = (B_(fg) * alpha + B_(bg) * (255 - alpha)) / 255;
    return RGB(r, g, b);
}
static inline uint32_t lerp_c(uint32_t a, uint32_t b, int t, int max) {
    if (max <= 0) return a;
    int r = R_(a) + (R_(b) - R_(a)) * t / max;
    int g = G_(a) + (G_(b) - G_(a)) * t / max;
    int bl = B_(a) + (B_(b) - B_(a)) * t / max;
    return RGB(r, g, bl);
}
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* ---------- Framebuffer ---------- */
typedef struct {
    int fd;                 /* -1 en mode capture */
    uint8_t *base;          /* pointeur mmap ou buffer RAM */
    int w, h;
    int bpp;                /* 32, 24 ou 16 */
    int stride;             /* octets par ligne */
    int capture;            /* 1 = mode RAM */
    size_t maplen;
    int clipped, clip_x0, clip_y0, clip_x1, clip_y1;
} fb_t;

static int fb_open(fb_t *fb, const char *path, int cap_w, int cap_h) {
    memset(fb, 0, sizeof(*fb));
    fb->fd = -1;
    if (path) {
        int fd = open(path, O_RDWR);
        if (fd >= 0) {
            struct fb_var_screeninfo vi;
            struct fb_fix_screeninfo fi;
            memset(&vi, 0, sizeof(vi));
            memset(&fi, 0, sizeof(fi));
            if (ioctl(fd, FBIOGET_VSCREENINFO, &vi) == 0 &&
                ioctl(fd, FBIOGET_FSCREENINFO, &fi) == 0) {
                fb->fd = fd;
                fb->w = vi.xres;
                fb->h = vi.yres;
                fb->bpp = vi.bits_per_pixel;
                fb->stride = fi.line_length;
                fb->maplen = (size_t)fb->stride * fb->h;
                fb->base = mmap(NULL, fb->maplen, PROT_READ | PROT_WRITE,
                                MAP_SHARED, fd, 0);
                if (fb->base == MAP_FAILED) { close(fd); fb->fd = -1; fb->base = NULL; }
                else return 0;
            }
            close(fd);
        }
    }
    /* Mode capture : buffer RAM */
    fb->capture = 1;
    fb->w = cap_w > 0 ? cap_w : 1280;
    fb->h = cap_h > 0 ? cap_h : 800;
    fb->bpp = 32;
    fb->stride = fb->w * 4;
    fb->maplen = (size_t)fb->stride * fb->h;
    fb->base = calloc(1, fb->maplen);
    return fb->base ? 0 : -1;
}

static void fb_close(fb_t *fb) {
    if (!fb->capture && fb->base && fb->base != MAP_FAILED)
        munmap(fb->base, fb->maplen);
    if (fb->fd >= 0) close(fb->fd);
    if (fb->capture) free(fb->base);
    fb->base = NULL;
}

typedef struct { int enabled, x0, y0, x1, y1; } fb_clip_t;
static fb_clip_t fb_clip_save(fb_t *fb) {
    return (fb_clip_t){fb->clipped, fb->clip_x0, fb->clip_y0, fb->clip_x1, fb->clip_y1};
}
static void fb_clip_restore(fb_t *fb, fb_clip_t clip) {
    fb->clipped = clip.enabled; fb->clip_x0 = clip.x0; fb->clip_y0 = clip.y0;
    fb->clip_x1 = clip.x1; fb->clip_y1 = clip.y1;
}
static void fb_clip_intersect(fb_t *fb, int x, int y, int w, int h) {
    int x1 = x + (w > 0 ? w : 0), y1 = y + (h > 0 ? h : 0);
    if (fb->clipped) {
        x = x > fb->clip_x0 ? x : fb->clip_x0;
        y = y > fb->clip_y0 ? y : fb->clip_y0;
        x1 = x1 < fb->clip_x1 ? x1 : fb->clip_x1;
        y1 = y1 < fb->clip_y1 ? y1 : fb->clip_y1;
    }
    fb->clipped = 1; fb->clip_x0 = x; fb->clip_y0 = y;
    fb->clip_x1 = x1; fb->clip_y1 = y1;
}

static inline void fb_put(fb_t *fb, int x, int y, uint32_t c) {
    if (x < 0 || y < 0 || x >= fb->w || y >= fb->h) return;
    if (fb->clipped && (x < fb->clip_x0 || y < fb->clip_y0 ||
        x >= fb->clip_x1 || y >= fb->clip_y1)) return;
    uint8_t *p = fb->base + (size_t)y * fb->stride + (size_t)x * (fb->bpp / 8);
    if (fb->bpp == 32) {
        p[0] = B_(c); p[1] = G_(c); p[2] = R_(c); p[3] = 0;
    } else if (fb->bpp == 24) {
        p[0] = B_(c); p[1] = G_(c); p[2] = R_(c);
    } else if (fb->bpp == 16) {
        uint16_t v = ((R_(c) >> 3) << 11) | ((G_(c) >> 2) << 5) | (B_(c) >> 3);
        p[0] = v & 255; p[1] = (v >> 8) & 255;
    }
}
static inline uint32_t fb_get(fb_t *fb, int x, int y) {
    if (x < 0 || y < 0 || x >= fb->w || y >= fb->h) return 0;
    uint8_t *p = fb->base + (size_t)y * fb->stride + (size_t)x * (fb->bpp / 8);
    if (fb->bpp == 32 || fb->bpp == 24) return RGB(p[2], p[1], p[0]);
    if (fb->bpp == 16) {
        uint16_t v = p[0] | (p[1] << 8);
        return RGB(((v >> 11) & 31) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3);
    }
    return 0;
}

/* ---------- Primitives ---------- */
static void fb_rect(fb_t *fb, int x, int y, int w, int h, uint32_t c) {
    if (w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > fb->w ? fb->w : x + w;
    int y1 = y + h > fb->h ? fb->h : y + h;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) fb_put(fb, xx, yy, c);
}
static void fb_rect_alpha(fb_t *fb, int x, int y, int w, int h, uint32_t c, int a) {
    if (a <= 0 || w <= 0 || h <= 0) return;
    if (a >= 255) { fb_rect(fb, x, y, w, h, c); return; }
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > fb->w ? fb->w : x + w;
    int y1 = y + h > fb->h ? fb->h : y + h;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++)
            fb_put(fb, xx, yy, blend(c, fb_get(fb, xx, yy), a));
}
static void fb_circle(fb_t *fb, int cx, int cy, int r, uint32_t c, int alpha) {
    if (r <= 0) return;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            float coverage = r + 0.5f - sqrtf((float)dx * dx + (float)dy * dy);
            int a = (int)(clampi((int)(coverage * 255), 0, 255) * alpha / 255);
            if (a) fb_put(fb, cx + dx, cy + dy, blend(c, fb_get(fb, cx + dx, cy + dy), a));
        }
    }
}
/* Coins anticrénelés ; chaque pixel est mélangé une seule fois, même translucide. */
static void fb_rrect(fb_t *fb, int x, int y, int w, int h, int r, uint32_t c, int alpha) {
    if (w <= 0 || h <= 0) return;
    r = clampi(r, 0, (w < h ? w : h) / 2);
    if (!r) { fb_rect_alpha(fb, x, y, w, h, c, alpha); return; }
    fb_rect_alpha(fb, x, y + r, w, h - 2*r, c, alpha);
    for (int dy = 0; dy < r; dy++) {
        fb_rect_alpha(fb, x + r, y + dy, w - 2*r, 1, c, alpha);
        fb_rect_alpha(fb, x + r, y + h - 1 - dy, w - 2*r, 1, c, alpha);
        for (int dx = 0; dx < r; dx++) {
            float qx = r - dx - 0.5f, qy = r - dy - 0.5f;
            float coverage = r + 0.5f - sqrtf(qx*qx + qy*qy);
            int a = clampi((int)(coverage * 255), 0, 255) * alpha / 255;
            if (!a) continue;
            int xx[2] = {x + dx, x + w - 1 - dx};
            int yy[2] = {y + dy, y + h - 1 - dy};
            for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++)
                fb_put(fb, xx[i], yy[j], blend(c, fb_get(fb, xx[i], yy[j]), a));
        }
    }
}
static void fb_grad_v(fb_t *fb, int x, int y, int w, int h, uint32_t top, uint32_t bot) {
    for (int yy = 0; yy < h; yy++) {
        uint32_t c = lerp_c(top, bot, yy, h > 1 ? h - 1 : 1);
        fb_rect(fb, x, y + yy, w, 1, c);
    }
}
/* Halo radial (pour le fond d'écran "bloom") */
static void fb_blob(fb_t *fb, int cx, int cy, int r, uint32_t c, int maxa) {
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int d2 = dx * dx + dy * dy;
            if (d2 > r * r) continue;
            int d = (int)sqrt((double)d2);
            int a = maxa * (r - d) / r;
            int x = cx + dx, y = cy + dy;
            if (x < 0 || y < 0 || x >= fb->w || y >= fb->h) continue;
            fb_put(fb, x, y, blend(c, fb_get(fb, x, y), a));
        }
    }
}

/* ---------- Texte (police bitmap 8x8, échelle entière, UTF-8) ---------- */
/* Décode un caractère UTF-8, retourne sa longueur en octets (0 si invalide) */
static int utf8_decode(const char *s, uint32_t *cp) {
    unsigned char c = (unsigned char)s[0];
    if (c < 0x80) { *cp = c; return 1; }
    if ((c & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) { *cp = ((c & 0x1F) << 6) | (s[1] & 0x3F); return 2; }
    if ((c & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *cp = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); return 3;
    }
    return 0;
}
/* Glyphes vectoriels anticrénelés, rasterisés une fois puis conservés en cache.
 * Police embarquée : aucun accès disque et aucun serveur de polices requis. */
typedef struct {
    unsigned char *mask;
    int w, h, xoff, yoff, advance, ready;
} fb_glyph_t;
static stbtt_fontinfo ui_font;
static int font_ready;
static fb_glyph_t glyph_cache[4][384];
static const float font_sizes[4] = {16, 26, 36, 15};

static uint32_t font_codepoint(uint32_t cp) {
    if (cp == 0x2018 || cp == 0x2019) return '\'';
    if (cp == 0x2013 || cp == 0x2014) return '-';
    if (cp == 0x201c || cp == 0x201d) return '"';
    return cp >= 32 && cp < 384 ? cp : '?';
}
static fb_glyph_t *font_glyph(uint32_t cp, int size) {
    if (!font_ready) {
        if (!stbtt_InitFont(&ui_font, powscrate_font_data,
                           stbtt_GetFontOffsetForIndex(powscrate_font_data, 0))) return NULL;
        font_ready = 1;
    }
    cp = font_codepoint(cp);
    fb_glyph_t *g = &glyph_cache[size][cp];
    if (!g->ready) {
        float factor = stbtt_ScaleForPixelHeight(&ui_font, font_sizes[size]);
        int advance, bearing;
        stbtt_GetCodepointHMetrics(&ui_font, cp, &advance, &bearing);
        g->advance = (int)lroundf(advance * factor);
        g->mask = stbtt_GetCodepointBitmap(&ui_font, 0, factor, cp,
                                           &g->w, &g->h, &g->xoff, &g->yoff);
        g->ready = 1;
    }
    return g;
}
static int fb_text_w(const char *s, int scale) {
    int width = 0, size = clampi(scale, 1, 3) - 1;
    while (s && *s) {
        uint32_t cp; int len = utf8_decode(s, &cp);
        if (len <= 0) { cp = '?'; len = 1; }
        fb_glyph_t *g = font_glyph(cp, size);
        if (g) width += g->advance;
        s += len;
    }
    return width;
}
static void fb_text_impl(fb_t *fb, int x, int y, const char *s, int size,
                         uint32_t c, int mono) {
    if (!s) return;
    int ascent, descent, gap;
    if (!font_glyph(' ', size)) return;
    stbtt_GetFontVMetrics(&ui_font, &ascent, &descent, &gap);
    int baseline = y + (int)lroundf(ascent * stbtt_ScaleForPixelHeight(&ui_font, font_sizes[size]));
    while (*s) {
        uint32_t cp; int len = utf8_decode(s, &cp);
        if (len <= 0) { cp = '?'; len = 1; }
        fb_glyph_t *g = font_glyph(cp, size);
        if (!g) return;
        for (int row = 0; g->mask && row < g->h; row++) {
            for (int col = 0; col < g->w; col++) {
                int dx = x + g->xoff + col, dy = baseline + g->yoff + row;
                if (mono && (dx < x || dx >= x + 8)) continue;
                int alpha = g->mask[row * g->w + col];
                if (alpha) fb_put(fb, dx, dy, blend(c, fb_get(fb, dx, dy), alpha));
            }
        }
        x += mono ? 8 : g->advance;
        s += len;
    }
}
static void fb_text(fb_t *fb, int x, int y, const char *s, int scale, uint32_t c) {
    fb_text_impl(fb, x, y, s, clampi(scale, 1, 3) - 1, c, 0);
}
static void fb_text_mono(fb_t *fb, int x, int y, const char *s, uint32_t c) {
    fb_text_impl(fb, x, y, s, 3, c, 1);
}
static void fb_text_c(fb_t *fb, int cx, int y, const char *s, int scale, uint32_t c) {
    fb_text(fb, cx - fb_text_w(s, scale) / 2, y, s, scale, c);
}

/* ---------- Export PPM (mode capture) ---------- */
static int fb_dump_ppm(fb_t *fb, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fprintf(f, "P6\n%d %d\n255\n", fb->w, fb->h);
    for (int y = 0; y < fb->h; y++)
        for (int x = 0; x < fb->w; x++) {
            uint32_t c = fb_get(fb, x, y);
            fputc(R_(c), f); fputc(G_(c), f); fputc(B_(c), f);
        }
    fclose(f);
    return 0;
}

#endif /* POWSCRATE_FB_H */
