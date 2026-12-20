/* FUTBOL DC - E0 esqueleto (archivo unico) */
#include <kos.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>


/* ===== config ===== */

/* Todos los parametros de ajuste del juego */
#define SCREEN_W          640
#define SCREEN_H          480
#define INPUT_LOCK_MS     1500   /* ignorar entrada al arrancar */
#define TRIGGER_THRESHOLD 140    /* L/R analogicos (0-255) */
#define BOOT_STEP_MS      700    /* pausa entre mensajes de arranque */
#define FPS_AVG_FRAMES    30
#define TOAST_MS          1800
#define DEFAULT_SAFE_MODE 1
#define DEFAULT_SHOW_FPS  1
#define DEFAULT_QUALITY   0      /* 0 baja, 1 alta */
#define DEFAULT_DIFF      1      /* 0 facil, 1 normal, 2 dificil */
#define DEFAULT_MATCH_MIN 5

/* ===== settings ===== */

typedef struct {
    int safe_mode;   /* 1 = sin texturas/niebla/transparencias */
    int show_fps;
    int quality;     /* 0 baja, 1 alta */
    int difficulty;  /* 0..2 */
    int match_min;   /* minutos por partido */
} settings_t;
extern settings_t g_set;
void settings_defaults(void);

settings_t g_set;
void settings_defaults(void) {
    g_set.safe_mode  = DEFAULT_SAFE_MODE;
    g_set.show_fps   = DEFAULT_SHOW_FPS;
    g_set.quality    = DEFAULT_QUALITY;
    g_set.difficulty = DEFAULT_DIFF;
    g_set.match_min  = DEFAULT_MATCH_MIN;
}

/* ===== data ===== */

typedef struct { const char *name; uint32_t c1, c2; } team_t;
extern const team_t g_teams[];
extern const int g_team_count;

/* Equipos ficticios (colores ARGB). Editar aqui. */
const team_t g_teams[] = {
    {"AURORA FC",  0xFFE53935, 0xFFFFFFFF},
    {"TITANES",    0xFF1E88E5, 0xFF0D1B3D},
    {"HALCONES",   0xFFFDD835, 0xFF222222},
    {"VOLCANES",   0xFFFB8C00, 0xFF3E2723},
    {"MAREAS",     0xFF00ACC1, 0xFFFFFFFF},
    {"CONDORES",   0xFF43A047, 0xFFFFFFFF},
    {"LOBOS",      0xFF8E24AA, 0xFFCFCFCF},
    {"COMETAS",    0xFFEC407A, 0xFF1A1A1A},
};
const int g_team_count = (int)(sizeof(g_teams) / sizeof(g_teams[0]));

/* ===== input ===== */

#define PB_UP    (1u<<0)
#define PB_DOWN  (1u<<1)
#define PB_LEFT  (1u<<2)
#define PB_RIGHT (1u<<3)
#define PB_A     (1u<<4)
#define PB_B     (1u<<5)
#define PB_X     (1u<<6)
#define PB_Y     (1u<<7)
#define PB_L     (1u<<8)
#define PB_R     (1u<<9)
#define PB_START (1u<<10)
typedef struct {
    int connected;
    uint32_t held, pressed;
    int dx, dy;          /* cruceta 8 direcciones: -1,0,1 */
} pad_t;
extern pad_t g_pad[2];
void input_init(uint64_t now_ms);
void input_update(uint64_t now_ms);
int  input_locked(void);
int  input_count(void);

pad_t g_pad[2];
static uint32_t s_prev[2];
static uint64_t s_lock_until;
static int s_locked = 1;

void input_init(uint64_t now_ms) {
    s_lock_until = now_ms + INPUT_LOCK_MS;
    s_locked = 1;
    s_prev[0] = s_prev[1] = 0;
}
int input_locked(void) { return s_locked; }
int input_count(void) { return g_pad[0].connected + g_pad[1].connected; }

static uint32_t read_raw(int port, int *conn) {
    maple_device_t *dev = maple_enum_dev(port, 0);
    uint32_t h = 0;
    *conn = 0;
    if (!dev || !(dev->info.functions & MAPLE_FUNC_CONTROLLER)) return 0;
    cont_state_t *st = (cont_state_t *)maple_dev_status(dev);
    if (!st) return 0;
    *conn = 1;
    if (st->buttons & CONT_DPAD_UP)    h |= PB_UP;
    if (st->buttons & CONT_DPAD_DOWN)  h |= PB_DOWN;
    if (st->buttons & CONT_DPAD_LEFT)  h |= PB_LEFT;
    if (st->buttons & CONT_DPAD_RIGHT) h |= PB_RIGHT;
    if (st->buttons & CONT_A)     h |= PB_A;
    if (st->buttons & CONT_B)     h |= PB_B;
    if (st->buttons & CONT_X)     h |= PB_X;
    if (st->buttons & CONT_Y)     h |= PB_Y;
    if (st->buttons & CONT_START) h |= PB_START;
    if (st->ltrig > TRIGGER_THRESHOLD) h |= PB_L;
    if (st->rtrig > TRIGGER_THRESHOLD) h |= PB_R;
    return h;
}

void input_update(uint64_t now_ms) {
    uint32_t raw[2];
    for (int p = 0; p < 2; p++) raw[p] = read_raw(p, &g_pad[p].connected);
    if (s_locked) {
        /* esperar tiempo minimo Y que se suelten todos los botones */
        if (now_ms >= s_lock_until && raw[0] == 0 && raw[1] == 0) s_locked = 0;
        else raw[0] = raw[1] = 0;
    }
    for (int p = 0; p < 2; p++) {
        g_pad[p].held = raw[p];
        g_pad[p].pressed = raw[p] & ~s_prev[p];
        s_prev[p] = raw[p];
        g_pad[p].dx = ((raw[p] & PB_RIGHT) ? 1 : 0) - ((raw[p] & PB_LEFT) ? 1 : 0);
        g_pad[p].dy = ((raw[p] & PB_DOWN) ? 1 : 0) - ((raw[p] & PB_UP) ? 1 : 0);
    }
}

/* ===== gfx ===== */

#define COL_BG     0xFF101820
#define COL_TEXT   0xFFFFFFFF
#define COL_DIM    0xFF8899AA
#define COL_SEL    0xFFFFD54F
#define COL_PANEL  0xFF1E2A38
int  gfx_init(void);
void gfx_begin(void);
void gfx_end(void);
void gfx_rect(float x, float y, float w, float h, uint32_t argb);
unsigned gfx_vertex_count(void);  /* vertices del ultimo cuadro */

static pvr_poly_hdr_t s_hdr;
static float s_z;
static unsigned s_verts, s_last_verts;

int gfx_init(void) {
    if (pvr_init_defaults() != 0) return -1;
    pvr_set_bg_color(0.0f, 0.0f, 0.0f);
    pvr_poly_cxt_t cxt;
    pvr_poly_cxt_col(&cxt, PVR_LIST_OP_POLY);
    cxt.gen.culling = PVR_CULLING_NONE;
    pvr_poly_compile(&s_hdr, &cxt);
    return 0;
}

void gfx_begin(void) {
    pvr_wait_ready();
    pvr_scene_begin();
    pvr_list_begin(PVR_LIST_OP_POLY);
    pvr_prim(&s_hdr, sizeof(s_hdr));
    s_z = 0.01f;
    s_verts = 0;
}

void gfx_end(void) {
    pvr_list_finish();
    pvr_scene_finish();
    s_last_verts = s_verts;
}

unsigned gfx_vertex_count(void) { return s_last_verts; }

void gfx_rect(float x, float y, float w, float h, uint32_t argb) {
    pvr_vertex_t v;
    s_z += 0.00002f;           /* lo dibujado despues queda encima */
    v.argb = argb; v.oargb = 0; v.z = s_z; v.u = 0; v.v = 0;
    v.flags = PVR_CMD_VERTEX;
    v.x = x;     v.y = y;     pvr_prim(&v, sizeof(v));
    v.x = x + w; v.y = y;     pvr_prim(&v, sizeof(v));
    v.x = x;     v.y = y + h; pvr_prim(&v, sizeof(v));
    v.flags = PVR_CMD_VERTEX_EOL;
    v.x = x + w; v.y = y + h; pvr_prim(&v, sizeof(v));
    s_verts += 4;
}

/* ===== font ===== */

/* Fuente 5x7 propia dibujada con rectangulos (sin texturas: modo seguro) */
void font_draw(float x, float y, int scale, uint32_t argb, const char *s);
int  font_width(int scale, const char *s);

typedef struct { char c; uint8_t r[7]; } glyph_t;
static const glyph_t G[] = {
{' ',{0,0,0,0,0,0,0}},{'!',{4,4,4,4,4,0,4}},{'-',{0,0,0,0x1F,0,0,0}},
{'.',{0,0,0,0,0x0C,0x0C,0}},{'/',{1,2,2,4,8,8,16}},{':',{0,0x0C,0x0C,0,0x0C,0x0C,0}},
{'<',{2,4,8,16,8,4,2}},{'>',{8,4,2,1,2,4,8}},{'(',{2,4,8,8,8,4,2}},{')',{8,4,2,2,2,4,8}},
{'+',{0,4,4,0x1F,4,4,0}},{',',{0,0,0,0,0x0C,4,8}},{'%',{0x18,0x19,2,4,8,0x13,3}},
{'0',{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},{'1',{4,0x0C,4,4,4,4,0x0E}},
{'2',{0x0E,0x11,1,2,4,8,0x1F}},{'3',{0x1F,2,4,2,1,0x11,0x0E}},
{'4',{2,6,0x0A,0x12,0x1F,2,2}},{'5',{0x1F,0x10,0x1E,1,1,0x11,0x0E}},
{'6',{6,8,0x10,0x1E,0x11,0x11,0x0E}},{'7',{0x1F,1,2,4,8,8,8}},
{'8',{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},{'9',{0x0E,0x11,0x11,0x0F,1,2,0x0C}},
{'A',{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}},{'B',{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
{'C',{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},{'D',{0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}},
{'E',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},{'F',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
{'G',{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}},{'H',{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
{'I',{0x0E,4,4,4,4,4,0x0E}},{'J',{7,2,2,2,2,0x12,0x0C}},
{'K',{0x11,0x12,0x14,0x18,0x14,0x12,0x11}},{'L',{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
{'M',{0x11,0x1B,0x15,0x15,0x11,0x11,0x11}},{'N',{0x11,0x11,0x19,0x15,0x13,0x11,0x11}},
{'O',{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},{'P',{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
{'Q',{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}},{'R',{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
{'S',{0x0F,0x10,0x10,0x0E,1,1,0x1E}},{'T',{0x1F,4,4,4,4,4,4}},
{'U',{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},{'V',{0x11,0x11,0x11,0x11,0x11,0x0A,4}},
{'W',{0x11,0x11,0x11,0x15,0x15,0x15,0x0A}},{'X',{0x11,0x11,0x0A,4,0x0A,0x11,0x11}},
{'Y',{0x11,0x11,0x0A,4,4,4,4}},{'Z',{0x1F,1,2,4,8,0x10,0x1F}},
};
#define NG ((int)(sizeof(G)/sizeof(G[0])))

static const glyph_t *find(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    for (int i = 0; i < NG; i++) if (G[i].c == c) return &G[i];
    return &G[0];
}

int font_width(int scale, const char *s) { return (int)strlen(s) * 6 * scale; }

void font_draw(float x, float y, int scale, uint32_t argb, const char *s) {
    for (; *s; s++, x += 6 * scale) {
        if (*s == ' ') continue;
        const glyph_t *g = find(*s);
        for (int row = 0; row < 7; row++) {
            int col = 0;
            while (col < 5) {            /* fusiona pixeles contiguos en una barra */
                if (!(g->r[row] & (0x10 >> col))) { col++; continue; }
                int run = 1;
                while (col + run < 5 && (g->r[row] & (0x10 >> (col + run)))) run++;
                gfx_rect(x + col * scale, y + row * scale, (float)(run * scale), (float)scale, argb);
                col += run;
            }
        }
    }
}

/* ===== menu ===== */

void menu_init(void);
void menu_update(uint64_t now_ms);
void menu_draw(uint64_t now_ms);

enum { S_MAIN, S_OPTIONS, S_TEAMS };
static const char *MAIN_ITEMS[] = {"AMISTOSO","LIGA","COPA","TANDA DE PENALES","ENTRENAMIENTO","EQUIPOS","OPCIONES"};
#define N_MAIN 7
#define N_OPT  5
static int s_state, s_sel;
static const char *s_toast;
static uint64_t s_toast_until;
static const int MIN_OPTS[] = {3, 5, 10};

void menu_init(void) { s_state = S_MAIN; s_sel = 0; s_toast = 0; }

static int cycle(int v, int d, int n) { v += d; if (v < 0) v = n - 1; if (v >= n) v = 0; return v; }

static void opt_change(int i, int d) {
    switch (i) {
    case 0: g_set.safe_mode = !g_set.safe_mode; break;
    case 1: g_set.show_fps = !g_set.show_fps; break;
    case 2: g_set.quality = !g_set.quality; break;
    case 3: g_set.difficulty = cycle(g_set.difficulty, d, 3); break;
    case 4: {
        int k = 0;
        for (int j = 0; j < 3; j++) if (MIN_OPTS[j] == g_set.match_min) k = j;
        g_set.match_min = MIN_OPTS[cycle(k, d, 3)];
    } break;
    }
}

void menu_update(uint64_t now_ms) {
    uint32_t pr = g_pad[0].pressed | g_pad[1].pressed;
    int dy = ((pr & PB_DOWN) ? 1 : 0) - ((pr & PB_UP) ? 1 : 0);
    int dx = ((pr & PB_RIGHT) ? 1 : 0) - ((pr & PB_LEFT) ? 1 : 0);
    if (s_toast && now_ms > s_toast_until) s_toast = 0;
    if (s_state == S_MAIN) {
        s_sel = cycle(s_sel, dy, N_MAIN);
        if (pr & (PB_A | PB_START)) {
            if (s_sel == 5) s_state = S_TEAMS;
            else if (s_sel == 6) { s_state = S_OPTIONS; s_sel = 0; }
            else { s_toast = "PROXIMAMENTE: SE HABILITA EN ETAPAS SIGUIENTES"; s_toast_until = now_ms + TOAST_MS; }
        }
    } else if (s_state == S_OPTIONS) {
        s_sel = cycle(s_sel, dy, N_OPT);
        if (dx) opt_change(s_sel, dx);
        if (pr & PB_A) opt_change(s_sel, 1);
        if (pr & PB_B) { s_state = S_MAIN; s_sel = 6; }
    } else {
        if (pr & PB_B) { s_state = S_MAIN; s_sel = 5; }
    }
}

static void line(int i, const char *txt, int sel) {
    float y = 150.0f + i * 40.0f;
    if (sel) gfx_rect(110, y - 6, 420, 36, COL_PANEL);
    font_draw(130, y, 3, sel ? COL_SEL : COL_TEXT, txt);
}

void menu_draw(uint64_t now_ms) {
    char b[64];
    (void)now_ms;
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, COL_BG);
    font_draw(130, 40, 5, COL_SEL, "FUTBOL DC");
    font_draw(132, 90, 2, COL_DIM, "E0 ESQUELETO");
    if (s_state == S_MAIN) {
        for (int i = 0; i < N_MAIN; i++) line(i, MAIN_ITEMS[i], i == s_sel);
    } else if (s_state == S_OPTIONS) {
        static const char *Q[] = {"BAJA", "ALTA"}, *D[] = {"FACIL", "NORMAL", "DIFICIL"};
        snprintf(b, sizeof b, "MODO SEGURO: %s", g_set.safe_mode ? "SI" : "NO"); line(0, b, s_sel == 0);
        snprintf(b, sizeof b, "CONTADOR FPS: %s", g_set.show_fps ? "SI" : "NO"); line(1, b, s_sel == 1);
        snprintf(b, sizeof b, "CALIDAD: %s", Q[g_set.quality]); line(2, b, s_sel == 2);
        snprintf(b, sizeof b, "DIFICULTAD: %s", D[g_set.difficulty]); line(3, b, s_sel == 3);
        snprintf(b, sizeof b, "TIEMPO: %d MIN", g_set.match_min); line(4, b, s_sel == 4);
        font_draw(130, 400, 2, COL_DIM, "B: VOLVER");
    } else {
        for (int i = 0; i < g_team_count; i++) {
            float y = 140.0f + i * 36.0f;
            gfx_rect(130, y, 28, 24, g_teams[i].c1);
            gfx_rect(162, y, 14, 24, g_teams[i].c2);
            font_draw(190, y + 2, 3, COL_TEXT, g_teams[i].name);
        }
        font_draw(130, 440, 2, COL_DIM, "B: VOLVER");
    }
    if (s_toast) font_draw(30, 425, 2, COL_SEL, s_toast);
}

/* ===== app ===== */

void app_init(uint64_t now_ms);
void app_frame(uint64_t now_ms);

static uint64_t s_last;
static float s_fps;
static int s_n;
static uint64_t s_acc;

void app_init(uint64_t now_ms) {
    settings_defaults();
    input_init(now_ms);
    menu_init();
    s_last = now_ms; s_fps = 0; s_n = 0; s_acc = 0;
}

static void hud(void) {
    char b[64];
    snprintf(b, sizeof b, "FPS %d V %u P%d%s", (int)(s_fps + 0.5f), gfx_vertex_count(),
             input_count(), input_locked() ? " BLOQ" : "");
    font_draw(10, 10, 2, COL_SEL, b);
}

void app_frame(uint64_t now_ms) {
    uint64_t dt = now_ms - s_last;          /* tiempo delta */
    s_last = now_ms;
    s_acc += dt;
    if (++s_n >= FPS_AVG_FRAMES) {
        s_fps = s_acc ? (1000.0f * s_n) / (float)s_acc : 0.0f;
        s_n = 0; s_acc = 0;
    }
    input_update(now_ms);
    menu_update(now_ms);
    gfx_begin();
    menu_draw(now_ms);
    if (g_set.show_fps) hud();
    gfx_end();
}

/* ===== main ===== */

/* Mensajes numerados ANTES de pvr_init (bfont solo se ve sobre vram_s).
   Si el juego se cae, el ultimo numero visible indica donde. */
static int s_line;
static void boot_msg(int n, const char *txt) {
    char b[80];
    snprintf(b, sizeof b, "%02d %s", n, txt);
    bfont_draw_str_ex(vram_s + (size_t)s_line * 24 * SCREEN_W, SCREEN_W,
                      0xFFFF, 0x0000, 16, true, b);
    s_line++;
    thd_sleep(BOOT_STEP_MS);
}

static int boot_pad_count(void) {
    int n = 0;
    for (int p = 0; p < 4; p++) {
        maple_device_t *d = maple_enum_dev(p, 0);
        if (d && (d->info.functions & MAPLE_FUNC_CONTROLLER)) n++;
    }
    return n;
}

#ifndef TEST_BUILD
int main(int argc, char **argv) {
    (void)argc; (void)argv;
    vid_set_mode(DM_640x480, PM_RGB565);
    vid_empty();
    bfont_set_encoding(BFONT_CODE_ISO8859_1);
    boot_msg(1, "FUTBOL DC E0 - INICIO");
    boot_msg(2, "VIDEO 640x480 OK");
    char b[40];
    snprintf(b, sizeof b, "MANDOS DETECTADOS: %d", boot_pad_count());
    boot_msg(3, b);
    boot_msg(4, "INICIANDO PVR...");
    if (gfx_init() != 0) {
        boot_msg(5, "ERROR PVR_INIT");
        return 1;
    }
    /* desde aqui bfont ya no se ve: el HUD muestra el estado */
    app_init(timer_ms_gettime64());
    for (;;) app_frame(timer_ms_gettime64());
    return 0;
}
#endif
