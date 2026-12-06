#ifndef POWSCRATE_CORE_TYPES_H
#define POWSCRATE_CORE_TYPES_H

#include <stdint.h>

#define POWSCRATE_VERSION "1.0.0"
#define TASKBAR_H 52
#define TITLE_H 36
#define WIN_R 12
#define MAX_WIN 16

/* ---------------- Thème & réglages ---------------- */

typedef struct {
    uint32_t panel, panel_hi, win_bg, win_border, titlebar, text, text_dim, hover, hover_bg;
    uint32_t accent, accent2;
} theme_t;

static const uint32_t ACCENTS[4] = {
    RGB(103, 213, 232),  /* glacier Flux */
    RGB(139, 92, 246),   /* violet */
    RGB(20, 184, 166),   /* turquoise */
    RGB(249, 115, 22),   /* orange */
};
static const char *ACCENT_NAMES[4] = { "Bleu", "Violet", "Turquoise", "Orange" };

typedef struct {
    int dark;       /* 1 = sombre, 0 = clair */
    int accent;     /* index dans ACCENTS */
    int wall;       /* variante de fond d'écran */
    int anim;       /* animations activées */
    int pointer_speed; /* pourcentage : 50..200 */
    int keyboard_fr; /* AZERTY français de base, sans touches mortes / AltGr */
} settings_t;

#endif
