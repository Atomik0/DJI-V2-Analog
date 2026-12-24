// Friendly on-screen interface (-ui). Included by sdr_analog_live.c.
//
// Keys arrive on the input thread and only change small integers; all drawing
// happens on the decode thread. The menu is painted into a cached canvas and
// merged into the picture rows as they are written, so it never flickers.
#include "ui_font.h"

#define UI_CW 640
#define UI_CH 640
#define UI_SW 176                       // side panel width
#define C_BG    0xFF10141Bu
#define C_SEL   0xFF1C6FD8u
#define C_TXT   0xFFF2F5F9u
#define C_DIM   0xFF9AA6B5u
#define C_ACC   0xFF45C8FFu
#define C_OK    0xFF4BE08Au
#define C_WARN  0xFFFFB648u
#define C_BAD   0xFFFF6B5Eu
#define C_LINE  0xFF2A3340u

#define BASE_OFF (-3)                   // off the RF chip's zero-IF notch (best on real signal)
#define TIP_REF  (-4300)                // sync-tip level when tuned BASE_OFF from the carrier
#define BAM_MHZ  4267                   // FM level per MHz of carrier offset

enum { UI_VIEW, UI_MENU, UI_SCAN, UI_NOSIG, UI_TOAST };
enum { M_SCAN, M_BAND, M_CHAN, M_FLUID, M_STD, M_COLOR, M_BRIGHT, M_CONTR, M_FINE, M_ANT, M_CLEAN, M_RESET, M_HD, M_N };

static int g_ui = 0;
static volatile int g_ui_menu = 0, g_ui_sel = 0, g_ui_dirty = 1, g_ui_side_dirty = 1;
static volatile int g_ui_std = 0;       // 0 auto, 1 PAL, 2 NTSC
static volatile int g_ui_bright = 0, g_ui_contr = 0;   // -5..5
static volatile int g_ui_fine = 0;      // MHz, -3..3 (0 = automatic)
static volatile int g_ui_ant = 0;       // 0 auto, 1, 2
static volatile int g_ui_fluid = 1;     // 1 = rows go straight to the screen, 0 = whole frames
static volatile int g_ui_clean = 0;     // hide the side panels
static volatile int g_ui_scan_req = 0, g_ui_scan_abort = 0;
static volatile int64_t g_ui_toast_until = 0, g_ui_back_until = 0;
static char g_ui_toast[48];
static volatile int g_afc = 0;          // automatic fine tuning, MHz
static int g_ui_quality = 0, g_ui_ant_now = 0, g_ui_signal = 0;
static int g_scan_pos = 0, g_scan_len = 1, g_scan_best = -1;
static const char *g_ui_cfg = "/tmp/analog.cfg";

static uint32_t g_ov[UI_CH][UI_CW] __attribute__((aligned(16)));
static int g_ov_w = 0, g_ov_h = 0, g_ov_x = 0, g_ov_y = 0;  // overlay box inside the picture
static uint32_t g_side[FB_H][UI_SW] __attribute__((aligned(16)));

static int64_t ui_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

// ---- drawing ---------------------------------------------------------------
typedef struct { uint32_t *p; int stride, w, h; } cv_t;

static void cv_rect(cv_t *c, int x, int y, int w, int h, uint32_t col) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < c->h; j++)
        for (int i = x < 0 ? 0 : x; i < x + w && i < c->w; i++) c->p[j * c->stride + i] = col;
}

static const char *utf8_next(const char *s, int *cp) {
    const uint8_t *u = (const uint8_t *)s;
    if (u[0] < 0x80) { *cp = u[0]; return s + 1; }
    if ((u[0] & 0xE0) == 0xC0 && u[1]) { *cp = (u[0] & 31) << 6 | (u[1] & 63); return s + 2; }
    if (u[1] && u[2]) { *cp = (u[0] & 15) << 12 | (u[1] & 63) << 6 | (u[2] & 63); return s + 3; }
    *cp = '?';
    return s + 1;
}

static const glyph_t *font_find(const font_t *f, int cp) {
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (f->g[m].cp == cp) return &f->g[m];
        if (f->g[m].cp < cp) lo = m + 1; else hi = m - 1;
    }
    return NULL;
}

static int cv_width(const font_t *f, const char *s) {
    int w = 0, cp;
    while (*s) {
        s = utf8_next(s, &cp);
        const glyph_t *g = font_find(f, cp);
        if (g) w += g->adv;
    }
    return w;
}

static void cv_text(cv_t *c, const font_t *f, int x, int y, const char *s, uint32_t col) {
    int cp;
    while (*s) {
        s = utf8_next(s, &cp);
        const glyph_t *g = font_find(f, cp);
        if (!g) continue;
        for (int j = 0; j < g->h; j++) {
            int py = y + g->y + j;
            if (py < 0 || py >= c->h) continue;
            for (int i = 0; i < g->w; i++) {
                int px = x + g->x + i;
                uint32_t a = f->a[g->off + j * g->w + i];
                if (!a || px < 0 || px >= c->w) continue;
                uint32_t *d = &c->p[py * c->stride + px], o = *d, r = 0xFF000000u;
                for (int sh = 0; sh < 24; sh += 8)
                    r |= ((((col >> sh) & 255) * a + ((o >> sh) & 255) * (255 - a)) / 255) << sh;
                *d = r;
            }
        }
        x += g->adv;
    }
}
static void cv_center(cv_t *c, const font_t *f, int y, const char *s, uint32_t col) {
    cv_text(c, f, (c->w - cv_width(f, s)) / 2, y, s, col);
}

// ---- state -----------------------------------------------------------------
static void ui_apply_tuning(void) {
    g_freq_off = BASE_OFF + (g_ui_fine ? g_ui_fine : g_afc);
    g_retune_now = 1;
}

static void ui_toast(const char *s, int ms) {
    snprintf(g_ui_toast, sizeof(g_ui_toast), "%s", s);
    g_ui_toast_until = ui_now() + ms;
    g_ui_dirty = 1;
}

static void ui_set_channel(int ch, int toast) {
    g_afc = 0;
    g_chan_idx = ch;
    ui_apply_tuning();
    g_ui_side_dirty = g_ui_dirty = 1;
    if (toast) {
        char b[48];
        snprintf(b, sizeof(b), "%s  ·  %d MHz", CHANNELS[ch].name, CHANNELS[ch].freq_mhz);
        ui_toast(b, 1500);
    }
}

static int ui_clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void ui_change(int item, int d, int wrap) {
    switch (item) {
    case M_BAND:   ui_set_channel(chan_step(g_chan_idx, 0, d), 0); break;
    case M_CHAN:   ui_set_channel(chan_step(g_chan_idx, d, 0), 0); break;
    case M_STD:    g_ui_std = (g_ui_std + d + 3) % 3; break;
    case M_COLOR:  g_color_mode = !g_color_mode; break;
    case M_BRIGHT: g_ui_bright = (wrap && g_ui_bright == 5) ? -5 : ui_clampi(g_ui_bright + d, -5, 5); break;
    case M_CONTR:  g_ui_contr = (wrap && g_ui_contr == 5) ? -5 : ui_clampi(g_ui_contr + d, -5, 5); break;
    case M_FINE:
        g_ui_fine = (wrap && g_ui_fine == 3) ? -3 : ui_clampi(g_ui_fine + d, -3, 3);
        ui_apply_tuning();
        break;
    case M_ANT:    g_ui_ant = (g_ui_ant + d + 3) % 3; break;
    case M_FLUID:  g_ui_fluid = !g_ui_fluid; break;
    case M_CLEAN:  g_ui_clean = !g_ui_clean; break;
    }
}

static void ui_key(int code) {
    int scanning = g_ui_scan_req;
    if (scanning) { g_ui_scan_abort = 1; return; }   // any key stops the search
    if (g_ui_menu) {
        int up = code == KEY_GOGGLES_UP, dn = code == KEY_GOGGLES_DOWN;
        if (code == KEY_GOGGLES_BACK) g_ui_menu = 0;
        else if (up || dn) g_ui_sel = (g_ui_sel + (dn ? 1 : M_N - 1)) % M_N;
        else if (code == KEY_GOGGLES_SIDE_A) ui_change(g_ui_sel, -1, 0);
        else if (code == KEY_GOGGLES_SIDE_B) ui_change(g_ui_sel, 1, 0);
        else if (code == KEY_GOGGLES_CENTER) {       // the centre alone can do everything
            if (g_ui_sel == M_SCAN) { g_ui_menu = 0; g_ui_scan_abort = 0; g_ui_scan_req = 1; }
            else if (g_ui_sel == M_HD) g_quit = 1;
            else if (g_ui_sel == M_RESET) {          // everything but the channel
                g_ui_std = g_ui_bright = g_ui_contr = g_ui_fine = g_ui_ant = 0;
                g_color_mode = g_ui_fluid = 1;
                g_ui_menu = 0;
                ui_apply_tuning();
                ui_toast("Valores recomendados aplicados", 2000);
            }
            else ui_change(g_ui_sel, 1, 1);
        }
    } else if (code == KEY_GOGGLES_CENTER) {
        g_ui_menu = 1;
    } else if (code == KEY_GOGGLES_BACK) {
        if (ui_now() < g_ui_back_until) g_quit = 1;
        g_ui_back_until = ui_now() + 2500;
        ui_toast("Atrás otra vez para volver a HD", 2500);
    } else if (code == KEY_GOGGLES_UP || code == KEY_GOGGLES_DOWN) {
        ui_set_channel(chan_step(g_chan_idx, code == KEY_GOGGLES_UP ? 1 : -1, 0), 1);
    } else if (code == KEY_GOGGLES_SIDE_A || code == KEY_GOGGLES_SIDE_B) {
        ui_set_channel(chan_step(g_chan_idx, 0, code == KEY_GOGGLES_SIDE_B ? 1 : -1), 1);
    }
    g_ui_dirty = g_ui_side_dirty = 1;
}

static void ui_save(void) {
    FILE *f = fopen(g_ui_cfg, "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %d %d %d %d\n", g_chan_idx, g_ui_std, g_color_mode, g_ui_bright,
            g_ui_contr, g_ui_fine, g_ui_ant, g_ui_clean, g_ui_fluid);
    fclose(f);
}

static void ui_load(void) {
    int v[9];
    FILE *f = fopen(g_ui_cfg, "r");
    if (!f) return;
    int n = fscanf(f, "%d %d %d %d %d %d %d %d %d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7, v + 8);
    fclose(f);
    if (n != 9 || v[0] < 0 || v[0] >= NUM_CHANNELS || !CHANNELS[v[0]].freq_mhz) return;
    g_chan_idx = v[0];
    g_ui_std = ui_clampi(v[1], 0, 2);
    g_color_mode = !!v[2];
    g_ui_bright = ui_clampi(v[3], -5, 5);
    g_ui_contr = ui_clampi(v[4], -5, 5);
    g_ui_fine = ui_clampi(v[5], -3, 3);
    g_ui_ant = ui_clampi(v[6], 0, 2);
    g_ui_clean = !!v[7];
    g_ui_fluid = !!v[8];
}

// ---- overlay (menu, search, messages) ----------------------------------------
static cv_t ov_begin(int w, int h, int y) {
    cv_t c = { &g_ov[0][0], UI_CW, w, h };
    cv_rect(&c, 0, 0, w, h, C_LINE);
    cv_rect(&c, 2, 2, w - 4, h - 4, C_BG);
    g_ov_w = w; g_ov_h = h;
    g_ov_x = (VIEW_W - w) / 2;
    g_ov_y = y >= 0 ? y : (VIEW_H - h) / 2;
    return c;
}

static int ui_mode(void) {
    if (g_ui_scan_req) return UI_SCAN;
    if (g_ui_menu) return UI_MENU;
    if (ui_now() < g_ui_toast_until) return UI_TOAST;
    return g_ui_signal ? UI_VIEW : UI_NOSIG;
}

static void ui_draw_menu(void) {
    static const char *const names[M_N] = {
        "Buscar canal", "Banda", "Canal", "Respuesta", "Norma de vídeo", "Imagen", "Brillo", "Contraste",
        "Ajuste fino", "Antena", "Paneles laterales", "Valores recomendados", "Volver a HD (DJI)" };
    static const char *const stds[3] = { "Automática", "PAL", "NTSC" };
    static const char *const ants[3] = { "Automática", "1", "2" };
    cv_t c = ov_begin(600, 628, -1);
    cv_text(&c, &F28, 24, 14, "Menú analógico", C_ACC);
    cv_rect(&c, 24, 56, 552, 2, C_LINE);
    for (int i = 0; i < M_N; i++) {
        char v[40] = "";
        int y = 62 + i * 40, ch = g_chan_idx;
        if (i == M_BAND) snprintf(v, sizeof(v), "%c", CHANNELS[ch].name[0]);
        if (i == M_CHAN) snprintf(v, sizeof(v), "%s · %d MHz", CHANNELS[ch].name, CHANNELS[ch].freq_mhz);
        if (i == M_FLUID) snprintf(v, sizeof(v), "%s", g_ui_fluid ? "Rápida" : "Nítida");
        if (i == M_STD) snprintf(v, sizeof(v), "%s", stds[g_ui_std]);
        if (i == M_COLOR) snprintf(v, sizeof(v), "%s", g_color_mode ? "Color" : "Blanco y negro");
        if (i == M_BRIGHT) snprintf(v, sizeof(v), g_ui_bright ? "%+d" : "%d", g_ui_bright);
        if (i == M_CONTR) snprintf(v, sizeof(v), g_ui_contr ? "%+d" : "%d", g_ui_contr);
        if (i == M_FINE) { if (g_ui_fine) snprintf(v, sizeof(v), "%+d MHz", g_ui_fine); else strcpy(v, "Automático"); }
        if (i == M_ANT) snprintf(v, sizeof(v), "%s", ants[g_ui_ant]);
        if (i == M_CLEAN) snprintf(v, sizeof(v), "%s", g_ui_clean ? "Ocultos" : "Visibles");
        int sel = i == g_ui_sel;
        if (sel) cv_rect(&c, 12, y, 576, 39, C_SEL);
        cv_text(&c, &F28, 28, y + 2, names[i], C_TXT);
        if (v[0]) {
            char b[56];
            snprintf(b, sizeof(b), sel ? "◀ %s ▶" : "%s", v);
            cv_text(&c, &F28, 572 - cv_width(&F28, b), y + 2, b, sel ? C_TXT : C_DIM);
        }
    }
    cv_center(&c, &F20, 588, "▲▼ mover   ·   ◀▶ o centro: cambiar   ·   Atrás: cerrar", C_DIM);
}

static void ui_draw_overlay(void) {
    int m = ui_mode();
    if (m == UI_MENU) {
        ui_draw_menu();
    } else if (m == UI_SCAN) {
        char b[64];
        cv_t c = ov_begin(560, 210, -1);
        cv_center(&c, &F28, 22, "Buscando canal", C_ACC);
        cv_rect(&c, 40, 84, 480, 16, C_LINE);
        cv_rect(&c, 40, 84, 480 * g_scan_pos / g_scan_len, 16, C_ACC);
        if (g_scan_best >= 0)
            snprintf(b, sizeof(b), "Encontrado: %s · %d MHz", CHANNELS[g_scan_best].name, CHANNELS[g_scan_best].freq_mhz);
        else
            snprintf(b, sizeof(b), "Sin vídeo todavía");
        cv_center(&c, &F28, 114, b, g_scan_best >= 0 ? C_OK : C_TXT);
        cv_center(&c, &F20, 168, "Pulsa cualquier botón para cancelar", C_DIM);
    } else if (m == UI_TOAST) {
        cv_t c = ov_begin(560, 64, 40);
        cv_center(&c, &F28, 15, g_ui_toast, C_TXT);
    } else if (m == UI_NOSIG) {
        char b[64];
        int ch = g_chan_idx;
        cv_t c = ov_begin(600, 200, -1);
        snprintf(b, sizeof(b), "Sin señal en %s · %d MHz", CHANNELS[ch].name, CHANNELS[ch].freq_mhz);
        cv_center(&c, &F28, 26, b, C_WARN);
        cv_center(&c, &F20, 84, "Enciende el transmisor del dron", C_TXT);
        cv_center(&c, &F20, 114, "o pulsa el centro y elige Buscar canal", C_TXT);
        cv_center(&c, &F20, 156, "Atrás dos veces: volver a HD", C_DIM);
    } else {
        g_ov_w = g_ov_h = 0;
    }
}

// ---- side panels (outside the picture, repainted only on change) -------------------
static void ui_side_begin(cv_t *c) {
    c->p = &g_side[0][0]; c->stride = c->w = UI_SW; c->h = FB_H;
    cv_rect(c, 0, 0, UI_SW, FB_H, 0xFF000000u);
}
static void ui_side_copy(uint32_t *fb, int x) {
    uint8_t *b = (uint8_t *)fb;
    for (int y = 0; y < FB_H; y++)
        if (g_nv) nv_conv(b + (size_t)y * FB_W + x, y & 1 ? NULL : nv_uvrow(b, y) + x, g_side[y], UI_SW);
        else memcpy(fb + (size_t)y * FB_W + x, g_side[y], UI_SW * 4);
}

static void ui_draw_sides(uint32_t *fb) {
    char b[40];
    cv_t c;
    int ch = g_chan_idx, q = g_ui_signal ? g_ui_quality : 0;
    ui_side_begin(&c);
    if (!g_ui_clean) {
        int bars = q >= 90 ? 5 : q >= 75 ? 4 : q >= 55 ? 3 : q >= 30 ? 2 : q > 0 ? 1 : 0;
        uint32_t qc = bars >= 4 ? C_OK : bars >= 2 ? C_WARN : C_BAD;
        cv_center(&c, &F20, 180, "ANALÓGICO", C_ACC);
        cv_center(&c, &F54, 212, CHANNELS[ch].name, C_TXT);
        snprintf(b, sizeof(b), "%d MHz", CHANNELS[ch].freq_mhz);
        cv_center(&c, &F20, 282, b, C_DIM);
        cv_center(&c, &F28, 330, !g_ui_signal && !g_ui_std ? "–" : g_ntsc ? "NTSC" : "PAL", C_TXT);
        cv_center(&c, &F20, 366, g_ui_std ? "fijada" : "automática", C_DIM);
        for (int i = 0; i < 5; i++) {
            int h = 14 + i * 10;
            cv_rect(&c, 33 + i * 23, 476 - h, 17, h, i < bars ? qc : C_LINE);
        }
        if (g_ui_signal) snprintf(b, sizeof(b), "Calidad %d%%", q); else snprintf(b, sizeof(b), "Sin señal");
        cv_center(&c, &F20, 488, b, qc);
        if (g_div) strcpy(b, "Antenas 1+2");
        else snprintf(b, sizeof(b), "Antena %d", g_ui_ant_now + 1);
        cv_center(&c, &F20, 540, b, C_DIM);
    }
    ui_side_copy(fb, 2);
    ui_side_begin(&c);
    if (!g_ui_clean) {
        static const char *const h[8] = { "Centro", "menú", "▲ ▼", "canal", "◀ ▶", "banda", "Atrás x2", "modo HD" };
        for (int i = 0; i < 8; i++)
            cv_center(&c, i & 1 ? &F20 : &F28, 200 + (i / 2) * 90 + (i & 1) * 36, h[i], i & 1 ? C_DIM : C_TXT);
    }
    ui_side_copy(fb, FB_W - UI_SW - 2);
}

// Block until <code> is held for <ms>: lets a tiny RAM-only script swap HD -> analog.
static int ui_wait_hold(int code, int ms) {
    int fd = open("/dev/input/event0", O_RDONLY | O_NONBLOCK);
    if (fd < 0) return 1;
    int64_t down = 0;
    for (;;) {
        struct input_event ev;
        while (read(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev))
            if (ev.type == EV_KEY && ev.code == code) {
                if (ev.value == 1) down = ui_now();
                else if (ev.value == 0) down = 0;
            }
        if (down && ui_now() - down >= ms) break;
        usleep(down ? 30000 : 100000);
    }
    close(fd);
    return 0;
}

static const char *g_test_keys = NULL;
static void *test_keys_thread(void *arg) {
    (void)arg;
    usleep(2500000);
    for (const char *p = g_test_keys; *p && !g_quit;) {
        char *e;
        long k = strtol(p, &e, 10);
        if (e == p) break;
        if (k > 0) ui_key((int)k);       // 0 = just wait one step
        p = *e == ',' ? e + 1 : e;
        usleep(400000);
    }
    return NULL;
}
