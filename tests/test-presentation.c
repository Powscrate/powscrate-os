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
    /* Toutes les primitives respectent l'intersection des zones de dessin. */
    assert(fb_open(&FB, NULL, 160, 100) == 0);
    fb_clip_t original = fb_clip_save(&FB);
    fb_clip_intersect(&FB, 20, 20, 40, 30);
    fb_clip_t parent = fb_clip_save(&FB);
    fb_clip_intersect(&FB, 40, 10, 40, 60);
    fb_rect(&FB, 0, 0, 160, 100, RGB(255, 0, 0));
    fb_text(&FB, 0, 25, "Très long titre dépassant les limites", 2, RGB(255,255,255));
    fb_circle(&FB, 60, 50, 50, RGB(255,255,255), 255);
    for (int y = 0; y < FB.h; y++) for (int x = 0; x < FB.w; x++)
        if (x < 40 || x >= 60 || y < 20 || y >= 50) assert(fb_get(&FB,x,y) == 0);
    fb_clip_restore(&FB, parent);
    fb_put(&FB, 21, 21, RGB(0,255,0));
    assert(G_(fb_get(&FB,21,21)) == 255);
    fb_clip_restore(&FB, original);
    fb_close(&FB);

    /* Sauvegarde réelle, relecture et rejet d'une configuration corrompue. */
    char testhome[] = "/tmp/powscrate-settings-XXXXXX";
    assert(mkdtemp(testhome));
    char *oldhome = getenv("HOME") ? strdup(getenv("HOME")) : NULL;
    setenv("HOME", testhome, 1);
    settings_load();
    S = (settings_t){0,2,1,0,150};
    assert(settings_save());
    S = (settings_t){1,0,0,1,100};
    settings_load();
    assert(S.dark == 0 && S.accent == 2 && S.wall == 1 && S.pointer_speed == 150);
    FILE *broken = fopen(settings_path,"w"); assert(broken);
    fputs("POWSCRATE1 1 999 -4 1 0",broken); fclose(broken);
    settings_load(); assert(S.accent == 2 && S.pointer_speed == 150);
    unlink(settings_path);
    char configdir[1024]; snprintf(configdir,sizeof(configdir),"%s/.config",testhome);
    rmdir(configdir); rmdir(testhome);
    if (oldhome) { setenv("HOME",oldhome,1); free(oldhome); } else unsetenv("HOME");
    settings_path[0] = 0;

    /* PTY réel : le marqueur est produit par printf, pas par l'écho de saisie. */
    term_t *terminal = calloc(1,sizeof(*terminal)); assert(terminal);
    demo_mode = 0;
    term_spawn(terminal, 80, 24);
    assert(terminal->master >= 0 && terminal->pid > 0);
    term_write(terminal, "printf '\\120\\124\\131\\137\\117\\113\\012'; exit\r");
    for (int n = 0; n < 400 && !strstr(terminal->raw,"PTY_OK"); n++) {
        term_poll(terminal); usleep(5000);
    }
    assert(strstr(terminal->raw,"PTY_OK"));
    int status; assert(waitpid(terminal->pid,&status,0) == terminal->pid);
    close(terminal->master);
    /* Reformatage au redimensionnement, retours chariot et séquences CSI. */
    terminal->cols = 4;
    strcpy(terminal->raw,"abcdef\rXY\033[K\n123456");
    terminal->rawlen = strlen(terminal->raw); term_parse(terminal);
    assert(!strcmp(terminal->lines[0],"abcd"));
    assert(!strcmp(terminal->lines[1],"XY"));
    assert(!strcmp(terminal->lines[2],"1234"));
    assert(!strcmp(terminal->lines[3],"56"));
    free(terminal);
    /* Régression : une fenêtre très petite ne peint pas son contenu hors cadre. */
    assert(fb_open(&FB, NULL, 800, 600) == 0);
    demo_mode = 1;
    S = (settings_t){1,0,0,0,100}; theme_apply();
    win_t *small = win_open(APP_SETTINGS); assert(small);
    small->x = 20; small->y = 20; small->w = 400; small->h = 220;
    small->content_scroll = 350;
    draw_window(small);
    for (int y = 0; y < FB.h; y++) for (int x = 440; x < FB.w; x++)
        assert(fb_get(&FB,x,y) == 0);
    assert(!FB.clipped); /* La zone de dessin est restaurée pour les autres fenêtres. */
    small->z = 1000; /* Après beaucoup de changements de focus. */
    wallpaper_render(); render();
    assert(fb_get(&FB,250,30) == T.titlebar);
    free(wall); wall = NULL;
    win_close(small);
    fb_close(&FB);
    assert(fb_open(&FB, NULL, 800, 600) == 0);
    int mouse_pipe[2]; assert(pipe2(mouse_pipe,O_NONBLOCK) == 0);
    pointer_fd = mouse_pipe[0]; mx = my = 100; S.pointer_speed = 50;
    pointer_carry_x = pointer_carry_y = 0;
    struct input_event motion[] = {
        {.type=EV_REL,.code=REL_X,.value=1},
        {.type=EV_REL,.code=REL_X,.value=1},
        {.type=EV_REL,.code=REL_Y,.value=-4},
        {.type=EV_REL,.code=REL_WHEEL,.value=1},
        {.type=EV_KEY,.code=BTN_LEFT,.value=1}
    };
    assert(write(mouse_pipe[1],motion,sizeof(motion)) == sizeof(motion));
    mouse_poll(); assert(mx == 101 && my == 98 && wheel_delta == 1 && mouse_click);
    close(mouse_pipe[0]); close(mouse_pipe[1]); pointer_fd = -1;
    fb_close(&FB);
    puts("OK : clipping imbriqué, réglages sur disque et shell PTY réel.");
    puts("OK : police vectorielle, accents, métriques proportionnelles et transparence uniforme.");
    puts("OK : rendu hors écran, présentation 16/24/32 bits, lignes inchangées et padding.");
    return 0;
}
