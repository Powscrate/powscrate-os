/* Powscrate OS — fb.h
 * Mini-bibliothèque graphique pour framebuffer Linux (/dev/fb0).
 * Zéro dépendance externe : uniquement la libc.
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

#include "font8x8_basic.h"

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

static inline void fb_put(fb_t *fb, int x, int y, uint32_t c) {
    if (x < 0 || y < 0 || x >= fb->w || y >= fb->h) return;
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
        int dx = (int)sqrt((double)(r * r - dy * dy));
        int y = cy + dy;
        if (alpha >= 255) {
            for (int x = cx - dx; x <= cx + dx; x++) fb_put(fb, x, y, c);
        } else {
            for (int x = cx - dx; x <= cx + dx; x++)
                if (x >= 0 && y >= 0 && x < fb->w && y < fb->h)
                    fb_put(fb, x, y, blend(c, fb_get(fb, x, y), alpha));
        }
    }
}
/* Rectangle aux coins arrondis (style Windows 11) */
static void fb_rrect(fb_t *fb, int x, int y, int w, int h, int r, uint32_t c, int alpha) {
    if (w <= 0 || h <= 0) return;
    if (r < 0) r = 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if (r == 0) { fb_rect_alpha(fb, x, y, w, h, c, alpha); return; }
    if (alpha >= 255) {
        fb_rect(fb, x + r, y, w - 2 * r, h, c);
        fb_rect(fb, x, y + r, w, h - 2 * r, c);
        fb_circle(fb, x + r, y + r, r, c, 255);
        fb_circle(fb, x + w - r - 1, y + r, r, c, 255);
        fb_circle(fb, x + r, y + h - r - 1, r, c, 255);
        fb_circle(fb, x + w - r - 1, y + h - r - 1, r, c, 255);
    } else {
        fb_rect_alpha(fb, x + r, y, w - 2 * r, h, c, alpha);
        fb_rect_alpha(fb, x, y + r, w, h - 2 * r, c, alpha);
        fb_circle(fb, x + r, y + r, r, c, alpha);
        fb_circle(fb, x + w - r - 1, y + r, r, c, alpha);
        fb_circle(fb, x + r, y + h - r - 1, r, c, alpha);
        fb_circle(fb, x + w - r - 1, y + h - r - 1, r, c, alpha);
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
/* Translitération : caractères accentués -> ASCII (0x100 = symbole degré) */
static uint32_t cp_ascii(uint32_t cp) {
    switch (cp) {
    case 0x00C0: case 0x00C2: case 0x00C4: case 0x00C6: return 'A';
    case 0x00C7: return 'C';
    case 0x00C9: case 0x00CA: case 0x00CB: case 0x00CC: return 'E';
    case 0x00CE: case 0x00CF: return 'I';
    case 0x00D1: return 'N';
    case 0x00D4: case 0x00D6: case 0x00D8: return 'O';
    case 0x00D9: case 0x00DB: case 0x00DC: return 'U';
    case 0x00DD: return 'Y';
    case 0x00DF: return 's';
    case 0x00E0: case 0x00E2: case 0x00E4: case 0x00E6: return 'a';
    case 0x00E7: return 'c';
    case 0x00E8: case 0x00E9: case 0x00EA: case 0x00EB: return 'e';
    case 0x00EC: case 0x00EE: case 0x00EF: return 'i';
    case 0x00F1: return 'n';
    case 0x00F2: case 0x00F3: case 0x00F4: case 0x00F6: case 0x00F8: return 'o';
    case 0x00F9: case 0x00FA: case 0x00FB: case 0x00FC: return 'u';
    case 0x00FD: case 0x00FF: return 'y';
    case 0x00D7: return 'x';
    case 0x00AB: case 0x00BB: return '"';
    case 0x00B0: return 0x100; /* degré */
    case 0x2013: case 0x2014: return '-';
    case 0x2018: case 0x2019: return '\'';
    case 0x201C: case 0x201D: return '"';
    case 0x2026: return '.';
    default: return cp < 128 ? cp : 0;
    }
}
static int fb_text_w(const char *s, int scale) {
    int n = 0;
    while (s && *s) {
        uint32_t cp; int len = utf8_decode(s, &cp);
        if (len <= 0) { s++; continue; }
        n++; s += len;
    }
    return n * 8 * scale;
}
static void fb_text(fb_t *fb, int x, int y, const char *s, int scale, uint32_t c) {
    if (!s) return;
    int cx = x;
    while (*s) {
        uint32_t cp; int len = utf8_decode(s, &cp);
        if (len <= 0) { s++; continue; }
        uint32_t a = cp_ascii(cp);
        if (a == 0x100) {
            /* symbole degré : petit cercle en haut */
            int r = 3 * scale;
            for (int dy = -r; dy <= r; dy++)
                for (int dx = -r; dx <= r; dx++)
                    if (dx * dx + dy * dy <= r * r && dx * dx + dy * dy > (r - scale) * (r - scale))
                        fb_rect(fb, cx + 4 * scale + dx, y + 2 * scale + dy, scale, scale, c);
        } else if (a >= 32 && a < 128) {
            const uint8_t *g = (const uint8_t *)font8x8_basic[a];
            for (int row = 0; row < 8; row++) {
                uint8_t bits = g[row];
                for (int col = 0; col < 8; col++) {
                    if (bits & (1 << col))
                        fb_rect(fb, cx + col * scale, y + row * scale, scale, scale, c);
                }
            }
        }
        cx += 8 * scale;
        s += len;
    }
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

/* Copie une zone d'un buffer source (fond d'écran) vers le fb :
 * sert à restaurer les coins arrondis des fenêtres. */
static void fb_patch(fb_t *fb, uint32_t *src, int sw, int x, int y, int w, int h) {
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++) {
            int sx = x + xx, sy = y + yy;
            if (sx < 0 || sy < 0 || sx >= sw) continue;
            fb_put(fb, sx, sy, src[(size_t)sy * sw + sx]);
        }
}

#endif /* POWSCRATE_FB_H */
