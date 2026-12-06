#ifndef POWSCRATE_GRAPHICS_RENDER_H
#define POWSCRATE_GRAPHICS_RENDER_H

#include "../core/state.h"
#include <linux/kd.h>
#include <sys/ioctl.h>

/* ---------------- Présentation / framebuffer ---------------- */
/* Toutes les primitives dessinent en RAM, jamais dans l'image visible. */
static void present_frame(void) {
    if (!VIDEO.base) return;
    for (int y = 0; y < FB.h; y++) {
        uint8_t *src = FB.base + (size_t)y * FB.stride;
        uint8_t *old = last_frame + (size_t)y * FB.stride;
        if (frame_valid && !memcmp(src, old, (size_t)FB.stride)) continue;
        if (VIDEO.bpp == 32) {
            memcpy(VIDEO.base + (size_t)y * VIDEO.stride, src, (size_t)FB.stride);
        } else {
            for (int x = 0; x < FB.w; x++) fb_put(&VIDEO, x, y, fb_get(&FB, x, y));
        }
        memcpy(old, src, (size_t)FB.stride);
    }
    frame_valid = 1;
}

static void display_cleanup(void) {
    if (!VIDEO.base) return;
    int tty = open("/dev/tty0", O_RDWR);
    if (tty >= 0) { ioctl(tty, KDSETMODE, KD_TEXT); close(tty); }
    fb_close(&VIDEO);
    free(last_frame);
}

/* ---------------- Fond d'écran "bloom" ---------------- */
static void wallpaper_render(void) {
    if (!wall) wall = malloc((size_t)FB.w * FB.h * sizeof(uint32_t));
    fb_t w;
    memset(&w, 0, sizeof(w));
    w.base = (uint8_t *)wall; w.w = FB.w; w.h = FB.h;
    w.bpp = 32; w.stride = FB.w * 4; w.capture = 1;
    uint32_t top, bot, b1, b2, b3;
    if (S.wall == 1) {          /* Coucher de soleil */
        top = RGB(38, 8, 34); bot = RGB(88, 22, 58);
        b1 = RGB(249, 115, 22); b2 = RGB(219, 39, 119); b3 = RGB(139, 92, 246);
    } else if (S.wall == 2) {   /* Forêt */
        top = RGB(3, 24, 20); bot = RGB(7, 44, 34);
        b1 = RGB(20, 184, 166); b2 = RGB(52, 211, 153); b3 = RGB(34, 211, 238);
    } else {                    /* Bleu Powscrate (défaut) */
        top = RGB(8, 14, 48); bot = RGB(26, 10, 58);
        b1 = RGB(59, 130, 246); b2 = RGB(139, 92, 246); b3 = RGB(34, 211, 238);
    }
    fb_grad_v(&w, 0, 0, FB.w, FB.h, top, bot);
    fb_blob(&w, FB.w * 22 / 100, FB.h * 30 / 100, FB.w * 30 / 100, b1, 150);
    fb_blob(&w, FB.w * 78 / 100, FB.h * 22 / 100, FB.w * 26 / 100, b2, 140);
    fb_blob(&w, FB.w * 62 / 100, FB.h * 72 / 100, FB.w * 34 / 100, b3, 110);
    fb_blob(&w, FB.w * 30 / 100, FB.h * 82 / 100, FB.w * 22 / 100, b1, 80);
    /* Voile sombre bas pour lisibilité de la barre */
    for (int y = FB.h * 3 / 4; y < FB.h; y++) {
        int a = (y - FB.h * 3 / 4) * 60 / (FB.h / 4 + 1);
        for (int x = 0; x < FB.w; x++)
            w.base[(size_t)y * w.stride + x * 4 + 0] =
                (uint8_t)blend(RGB(0, 0, 0), fb_get(&w, x, y), a);
    }
}
static void blit_wall(void) {
    for (int y = 0; y < FB.h; y++)
        memcpy(FB.base + (size_t)y * FB.stride,
               (uint8_t *)(wall + (size_t)y * FB.w), (size_t)FB.w * 4);
}

/* ---------------- Boot splash ---------------- */
static void draw_boot_splash(void) {
    for (int step = 0; step <= 36; step++) {
        for (int y = 0; y < FB.h; y++) {
            uint32_t c = blend(RGB(18,24,32), RGB(28,36,46), y * 255 / (FB.h > 1 ? FB.h - 1 : 1));
            for (int x = 0; x < FB.w; x++) fb_put(&FB,x,y,c);
        }
        /* logo calme */
        int lx = FB.w/2 - 42, ly = FB.h/2 - 96, sz = 84, t = 12;
        fb_rrect(&FB, lx, ly, t, sz, t/2, RGB(120,214,210), 255);
        fb_rrect(&FB, lx, ly, sz*62/100, t, t/2, RGB(120,214,210), 255);
        fb_rrect(&FB, lx + sz*62/100 - t, ly, t, sz*45/100, t/2, RGB(120,214,210), 255);
        fb_rrect(&FB, lx, ly + sz*38/100, sz*58/100, t, t/2, RGB(120,214,210), 255);
        fb_circle(&FB, lx + sz*72/100, ly + sz*82/100, t/2, RGB(190,240,228), 255);
        fb_text_c(&FB, FB.w/2, FB.h/2 + 28, "Powscrate OS", 2, RGB(232,238,242));
        fb_text_c(&FB, FB.w/2, FB.h/2 + 54, "Un système simple, léger et calme.", 1, RGB(150,164,176));
        /* indicateur discret */
        for (int i=0;i<5;i++) {
            int a = 70 + ((step + i*2) % 5) * 35;
            if (a>220) a=220;
            fb_circle(&FB, FB.w/2 - 24 + i*12, FB.h/2 + 110, 3, RGB(180,220,216), a);
        }
        present_frame();
        usleep(50000);
    }
}

#endif
