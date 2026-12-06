#ifndef POWSCRATE_CORE_STATE_H
#define POWSCRATE_CORE_STATE_H

#include "types.h"
#include "../fb.h"

/* ---------------- État global ---------------- */
static settings_t S = { 1, 0, 0, 1, 100, 0 };
static int settings_saved;
static char settings_path[1024];


static int needs_redraw = 1;
static fb_t FB;
static fb_t VIDEO;
static uint8_t *last_frame;
static int frame_valid;

static uint32_t *wall = NULL;      /* fond d'écran pré-rendu */
static int demo_mode = 0;

static int mx = 0, my = 0;         /* position souris */
static int mouse_down = 0, mouse_click = 0;
static int mouse_right_down = 0, mouse_right_click = 0;
static int wheel_delta = 0;
static int shift_down = 0, ctrl_down = 0, alt_down = 0;

static int start_open = 0, start_anim = 0;
static char search_buf[128] = "";
static int widgets_open = 0;

static int power_action = 0;       /* 1 = éteindre, 2 = redémarrer */
static int confirm_action = 0;     /* 1=eteindre 2=redemarrer 3=supprimer fichier */
static int confirm_target_win = -1;
static char confirm_path[1280];
static char confirm_label[256];
static char clipboard_path[1024];
static int clipboard_cut = 0;
static char clipboard_text[4096];
static int prompt_open = 0;
static char prompt_title[64];
static char prompt_buf[256];
static int prompt_action = 0; /* 1 rename, 2 new file, 3 new folder */
static int prompt_target_win = -1;
static int ctx_open = 0, ctx_x = 0, ctx_y = 0, ctx_kind = 0; /* 1 desktop 2 files 3 task win */
static int ctx_target = -1;
static char ctx_items[6][64];
static int ctx_actions[6];
static int ctx_count = 0;


#endif
