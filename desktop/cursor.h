/* Curseur simple : petite flèche claire, lisible sur fond sombre ou clair. */
#ifndef POWSCRATE_CURSOR_H
#define POWSCRATE_CURSOR_H
#define CURSOR_W 14
#define CURSOR_H 20
static unsigned char cursor_masks[3][CURSOR_W*CURSOR_H];
static int cursor_ready;
static int cursor_inside(float x, float y, const float *poly, int count) {
    int inside = 0;
    for (int i = 0, j = count-1; i < count; j = i++) {
        float xi = poly[i*2], yi = poly[i*2+1], xj = poly[j*2], yj = poly[j*2+1];
        if ((yi > y) != (yj > y) && x < (xj-xi)*(y-yi)/(yj-yi)+xi) inside = !inside;
    }
    return inside;
}
static void cursor_prepare(void) {
    if (cursor_ready) return;
    /* Flèche classique simple (contour, remplissage, ombre intérieure légère). */
    const float outer[] = {0.5f,0.5f, 0.5f,15.5f, 4.2f,12.0f, 7.2f,18.5f, 9.8f,17.4f, 6.8f,11.2f, 12.5f,11.2f};
    const float inner[] = {1.8f,3.2f, 1.8f,13.2f, 4.5f,10.5f, 7.8f,16.8f, 8.8f,16.3f, 5.8f,9.8f, 10.5f,9.8f};
    const float facet[] = {1.8f,3.2f, 1.8f,13.2f, 4.5f,10.5f, 5.8f,9.8f, 10.5f,9.8f};
    const float *shapes[] = {outer, inner, facet};
    const int counts[] = {7, 7, 5};
    for (int k = 0; k < 3; k++) for (int y = 0; y < CURSOR_H; y++) for (int x = 0; x < CURSOR_W; x++) {
        int covered = 0;
        for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++)
            covered += cursor_inside(x+(sx+0.5f)/4, y+(sy+0.5f)/4, shapes[k], counts[k]);
        cursor_masks[k][y*CURSOR_W+x] = covered * 255 / 16;
    }
    cursor_ready = 1;
}
static void cursor_paint(fb_t *fb, int x, int y, uint32_t accent) {
    (void)accent;
    cursor_prepare();
    uint32_t colors[] = {RGB(28,32,40), RGB(248,250,252), RGB(220,228,236)};
    /* ombre douce */
    for (int j = 0; j < CURSOR_H; j++) for (int i = 0; i < CURSOR_W; i++) {
        int a = cursor_masks[0][j*CURSOR_W+i] * 35 / 255;
        if (a) fb_put(fb, x+i+1, y+j+1, blend(RGB(0,0,0), fb_get(fb, x+i+1, y+j+1), a));
    }
    for (int k = 0; k < 3; k++) for (int j = 0; j < CURSOR_H; j++) for (int i = 0; i < CURSOR_W; i++) {
        int a = cursor_masks[k][j*CURSOR_W+i];
        if (a) fb_put(fb, x+i, y+j, blend(colors[k], fb_get(fb, x+i, y+j), a));
    }
}
#endif
