/* Test du chemin réel de présentation, sans /dev/fb0 ni machine virtuelle. */
#define main desktop_entrypoint
#include "../desktop/powscrate-desktop.c"
#undef main
#include <assert.h>

int main(void) {
    for (int bpp = 16; bpp <= 32; bpp += 8) {
        uint8_t video[64];
        memset(video, 0x5a, sizeof(video));
        assert(fb_open(&FB, NULL, 3, 2) == 0);
        VIDEO = (fb_t){.fd = -1, .base = video, .w = 3, .h = 2,
                       .bpp = bpp, .stride = 16};
        last_frame = malloc(FB.maplen);
        assert(last_frame);
        frame_valid = 0;
        fb_rect(&FB, 0, 0, 3, 2, RGB(255, 0, 0));
        assert(video[0] == 0x5a); /* Dessiner ne touche pas l'écran. */
        present_frame();
        assert(R_(fb_get(&VIDEO, 0, 0)) >= 248);
        assert(G_(fb_get(&VIDEO, 0, 0)) == 0);
        for (int y = 0; y < 2; y++)
            for (int i = 3 * (bpp / 8); i < 16; i++)
                assert(video[y * 16 + i] == 0x5a); /* Padding intact. */
        video[0] = 0x7b;
        present_frame();
        assert(video[0] == 0x7b); /* Une image identique n'est pas recopiée. */
        fb_put(&FB, 1, 1, RGB(0, 255, 0));
        present_frame();
        assert(video[0] == 0x7b); /* La première ligne n'a pas changé. */
        assert(G_(fb_get(&VIDEO, 1, 1)) >= 252);
        free(last_frame);
        last_frame = NULL;
        VIDEO.base = NULL;
        fb_close(&FB);
    }
    assert(fb_open(&FB, NULL, 320, 64) == 0);
    fb_text(&FB, 4, 4, "Été — Powscrate", 1, RGB(255, 255, 255));
    int coverage_pixels = 0;
    for (int y = 0; y < FB.h; y++) for (int x = 0; x < FB.w; x++) {
        int value = R_(fb_get(&FB, x, y));
        if (value > 0 && value < 255) coverage_pixels++;
    }
    assert(coverage_pixels > 30); /* Vraie couverture anticrénelée. */
    assert(fb_text_w("WWW", 1) > fb_text_w("iii", 1));
    fb_glyph_t *accent = font_glyph(0x00e9, 0);
    assert(accent && accent->mask && accent->h > 0);
    fb_rect(&FB, 0, 0, FB.w, FB.h, 0);
    fb_rrect(&FB, 0, 0, 40, 30, 8, RGB(255, 255, 255), 128);
    assert(R_(fb_get(&FB, 10, 5)) == 128); /* Pas de double mélange. */
    fb_close(&FB);
    puts("OK : police vectorielle, accents, métriques proportionnelles et transparence uniforme.");
    puts("OK : rendu hors écran, présentation 16/24/32 bits, lignes inchangées et padding.");
    return 0;
}
