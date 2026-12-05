/* Flux Prism : curseur géométrique original, rasterisé avec suréchantillonnage 4x. */
#ifndef POWSCRATE_CURSOR_H
#define POWSCRATE_CURSOR_H
#define CURSOR_W 30
#define CURSOR_H 32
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
    const float outer[] = {2,1, 26,13, 14,16, 10,29};
    const float inner[] = {4,4, 22,12.5f, 12.5f,14.5f, 10,24};
    const float facet[] = {4,4, 12.5f,14.5f, 10,24};
    const float *shapes[] = {outer,inner,facet};
    for (int k = 0; k < 3; k++) for (int y = 0; y < CURSOR_H; y++) for (int x = 0; x < CURSOR_W; x++) {
        int covered = 0;
        for (int sy = 0; sy < 4; sy++) for (int sx = 0; sx < 4; sx++)
            covered += cursor_inside(x+(sx+0.5f)/4, y+(sy+0.5f)/4, shapes[k], k == 2 ? 3 : 4);
        cursor_masks[k][y*CURSOR_W+x] = covered*255/16;
    }
    cursor_ready = 1;
}
static void cursor_paint(fb_t *fb, int x, int y, uint32_t accent) {
    cursor_prepare();
    uint32_t colors[] = {RGB(232,255,251), accent, RGB(167,243,208)};
    for (int j = 0; j < CURSOR_H; j++) for (int i = 0; i < CURSOR_W; i++) {
        int a = cursor_masks[0][j*CURSOR_W+i]*100/255;
        if (a) fb_put(fb,x+i,y+j+2,blend(RGB(0,10,16),fb_get(fb,x+i,y+j+2),a));
    }
    for (int k = 0; k < 3; k++) for (int j = 0; j < CURSOR_H; j++) for (int i = 0; i < CURSOR_W; i++) {
        int a = cursor_masks[k][j*CURSOR_W+i];
        if (a) fb_put(fb,x+i-2,y+j-1,blend(colors[k],fb_get(fb,x+i-2,y+j-1),a));
    }
    fb_circle(fb,x+22,y+24,2,RGB(167,243,208),245);
}
#endif
