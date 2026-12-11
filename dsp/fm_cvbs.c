/*
 * Fase 3 (prototipo): demodulador FM + decodificador de video compuesto (solo luminancia).
 *
 * Entrada: muestras I/Q intercaladas (float32 o int16) desde un archivo o stdin.
 * Salida : un PGM por campo de video (720 x N líneas) en el directorio indicado.
 *
 * Procesa en flujo (muestra a muestra), así que la misma lógica sirve para tiempo real
 * cuando exista una fuente de I/Q en las gafas.
 *
 * Uso: fm_cvbs -r <Hz> -d <Hz_por_unidad> [-f f32|s16] [-o dir] [-n campos] [-l primera_activa] [-a lineas] [entrada]
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>

#define WIDTH 720
#define MAX_ROWS 625

typedef struct {
    double fs, kf;           /* frecuencia de muestreo, desviación (Hz por unidad de CVBS) */
    int lp_len;              /* longitud del filtro paso bajo (media móvil) */
    int first_active, rows;  /* primera línea activa tras el vsync y nº de líneas a guardar */
    const char *outdir;
    int max_fields;

    /* estado del demodulador */
    float pi, pq;
    float *lp_buf; int lp_pos; double lp_sum;

    /* estado del detector de sincronismos */
    double tip, blank;       /* nivel de punta de sync y de blanking (adaptativos) */
    int in_sync; long sync_start; double sync_min;
    double env_min; long last_hsync;  /* envolvente mínima para readquirir si se pierde el sync */
    long n;

    /* línea actual */
    float *line; int line_len, line_cap; long line_start;  /* line[0] = muestra absoluta line_start */
    int line_idx, field_valid;

    uint8_t frame[MAX_ROWS][WIDTH];
    int fields_out;
    long lines_ok, hsyncs, vsyncs;
} Dec;

static double us(const Dec *d, double t) { return t * 1e-6 * d->fs; }  /* microsegundos -> muestras */

static void emit_field(Dec *d) {
    char path[512];
    snprintf(path, sizeof path, "%s/campo_%04d.pgm", d->outdir, d->fields_out);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P5\n%d %d\n255\n", WIDTH, d->rows);
    fwrite(d->frame, 1, (size_t)WIDTH * d->rows, f);
    fclose(f);
    d->fields_out++;
    memset(d->frame, 0, sizeof d->frame);
}

/* Cierra la línea acumulada: mide el back porch y remuestrea la parte activa a WIDTH píxeles. */
static void finish_line(Dec *d) {
    double nominal = us(d, 64.0);
    if (d->line_len < nominal * 0.9 || d->line_len > nominal * 1.1) return;  /* línea rota */
    d->lines_ok++;

    /* back porch: 5.6 .. 9.6 us tras el flanco de sync */
    int a = (int)us(d, 5.6), b = (int)us(d, 9.6);
    double s = 0;
    for (int i = a; i < b; i++) s += d->line[i];
    d->blank = 0.9 * d->blank + 0.1 * (s / (b - a));

    int row = d->line_idx - d->first_active;
    if (d->field_valid && row >= 0 && row < d->rows) {
        double amp = (d->blank - d->tip) / 0.3 * 0.7;   /* 0.3 = sync, 0.7 = blanco (en unidades CVBS) */
        double start = us(d, 10.5), span = us(d, 52.0);
        for (int x = 0; x < WIDTH; x++) {
            double p = start + span * (x + 0.5) / WIDTH;
            int i = (int)p; double fr = p - i;
            if (i + 1 >= d->line_len) break;
            double v = d->line[i] * (1 - fr) + d->line[i + 1] * fr;
            double y = (v - d->blank) / amp;
            y = y < 0 ? 0 : (y > 1 ? 1 : y);
            d->frame[row][x] = (uint8_t)lrint(y * 255);
        }
    }
    d->line_idx++;
}

/* Descarta del búfer todo lo anterior a la muestra absoluta 'abs'. */
static void rebase_line(Dec *d, long abs) {
    long drop = abs - d->line_start;
    if (drop <= 0) return;
    if (drop >= d->line_len) { d->line_len = 0; }
    else { memmove(d->line, d->line + drop, sizeof(float) * (d->line_len - drop)); d->line_len -= (int)drop; }
    d->line_start = abs;
}

static void on_sync_pulse(Dec *d, long start, long width) {
    double w_us = width / d->fs * 1e6;
    d->tip = 0.9 * d->tip + 0.1 * d->sync_min;
    if (w_us > 15.0) {                       /* pulso ancho: intervalo vertical */
        if (d->field_valid && d->line_idx > d->first_active) {
            emit_field(d);
            if (d->max_fields && d->fields_out >= d->max_fields) {
                fprintf(stderr, "Alcanzado el límite de %d campos\n", d->max_fields);
                exit(0);
            }
        }
        d->vsyncs++;
        d->field_valid = 0;
        d->line_idx = -1;                    /* la siguiente hsync será la línea 0 */
        rebase_line(d, start);
    } else if (w_us > 3.5 && w_us < 7.0) {   /* hsync normal */
        d->hsyncs++;
        d->last_hsync = d->n;
        if (d->line_idx == -1) { d->line_idx = 0; d->field_valid = 1; }
        else if (d->line_idx >= 0) {
            int len = (int)(start - d->line_start);
            int saved = d->line_len;
            if (len <= d->line_len) { d->line_len = len; finish_line(d); d->line_len = saved; }
            else d->line_idx++;              /* línea incompleta: cuenta pero no se dibuja */
        }
        rebase_line(d, start);               /* la nueva línea empieza en el flanco de bajada */
    }
    /* pulsos de ecualización (~2.3 us) se ignoran */
}

static void push_sample(Dec *d, float i, float q) {
    /* Demodulación FM: dphi = arg(z[n] * conj(z[n-1])) */
    float re = i * d->pi + q * d->pq;
    float im = q * d->pi - i * d->pq;
    d->pi = i; d->pq = q;
    double v = atan2f(im, re) * d->fs / (2 * M_PI) / d->kf;

    /* Paso bajo (media móvil) */
    d->lp_sum += v - d->lp_buf[d->lp_pos];
    d->lp_buf[d->lp_pos] = (float)v;
    d->lp_pos = (d->lp_pos + 1) % d->lp_len;
    v = d->lp_sum / d->lp_len;

    if (d->line_len == d->line_cap) rebase_line(d, d->line_start + d->line_cap / 2);  /* sin sync: evita desbordar */
    d->line[d->line_len++] = (float)v;

    /* Envolvente mínima con liberación lenta (~10 líneas para subir 0.3). Si no vemos hsync en
     * 2 líneas (p.ej. offset de portadora que desplaza el DC), reajustamos los niveles con ella. */
    d->env_min = v < d->env_min ? v : d->env_min + 0.3 / us(d, 640.0);
    if (!d->in_sync && d->n - d->last_hsync > us(d, 128.0)) {
        d->tip = d->env_min;
        d->blank = d->env_min + 0.3;
        d->last_hsync = d->n;
    }

    /* Slicer de sincronismo con histéresis */
    double thr = (d->tip + d->blank) / 2, hyst = (d->blank - d->tip) * 0.1;
    if (!d->in_sync && v < thr - hyst) {
        d->in_sync = 1; d->sync_start = d->n; d->sync_min = v;
    } else if (d->in_sync) {
        if (v < d->sync_min) d->sync_min = v;
        if (v > thr + hyst) {
            d->in_sync = 0;
            on_sync_pulse(d, d->sync_start, d->n - d->sync_start);
        }
    }
    d->n++;
}

static void usage(void) {
    fprintf(stderr,
        "Uso: fm_cvbs -r <fs_Hz> -d <desviacion_Hz_por_unidad> [-f f32|s16] [-o dir] [-n campos]\n"
        "             [-l primera_linea_activa] [-a lineas_activas] [-m long_paso_bajo] [entrada|-]\n");
    exit(2);
}

int main(int argc, char **argv) {
    Dec d = {0};
    d.lp_len = 4; d.first_active = 20; d.rows = 288; d.outdir = ".";
    const char *fmt = "f32";
    int c;
    while ((c = getopt(argc, argv, "r:d:f:o:n:l:a:m:")) != -1) {
        switch (c) {
        case 'r': d.fs = atof(optarg); break;
        case 'd': d.kf = atof(optarg); break;
        case 'f': fmt = optarg; break;
        case 'o': d.outdir = optarg; break;
        case 'n': d.max_fields = atoi(optarg); break;
        case 'l': d.first_active = atoi(optarg); break;
        case 'a': d.rows = atoi(optarg); break;
        case 'm': d.lp_len = atoi(optarg); break;
        default: usage();
        }
    }
    if (d.fs <= 0 || d.kf <= 0 || d.lp_len < 1 || d.rows < 1 || d.rows > MAX_ROWS) usage();
    int s16 = strcmp(fmt, "s16") == 0;
    if (!s16 && strcmp(fmt, "f32") != 0) usage();

    FILE *in = stdin;
    if (optind < argc && strcmp(argv[optind], "-") != 0) {
        in = fopen(argv[optind], "rb");
        if (!in) { perror(argv[optind]); return 1; }
    }

    d.lp_buf = calloc(d.lp_len, sizeof(float));
    d.line_cap = (int)us(&d, 64.0 * 1.5);
    d.line = malloc(sizeof(float) * d.line_cap);
    d.pi = 1; d.pq = 0;
    d.tip = -0.3; d.blank = 0.0;   /* valores iniciales nominales; se adaptan solos */
    d.line_idx = -2;               /* sin campo hasta ver el primer vsync */

    enum { CH = 65536 };
    static float bf[CH * 2];
    static int16_t bs[CH * 2];
    size_t got;
    for (;;) {
        if (s16) {
            got = fread(bs, sizeof(int16_t) * 2, CH, in);
            for (size_t k = 0; k < got; k++) push_sample(&d, bs[2 * k] / 32768.0f, bs[2 * k + 1] / 32768.0f);
        } else {
            got = fread(bf, sizeof(float) * 2, CH, in);
            for (size_t k = 0; k < got; k++) push_sample(&d, bf[2 * k], bf[2 * k + 1]);
        }
        if (got < CH) break;
    }

    fprintf(stderr, "muestras=%ld hsync=%ld vsync=%ld lineas_validas=%ld campos=%d nivel_sync=%.3f blanking=%.3f\n",
            d.n, d.hsyncs, d.vsyncs, d.lines_ok, d.fields_out, d.tip, d.blank);
    return d.fields_out > 0 ? 0 : 3;
}
