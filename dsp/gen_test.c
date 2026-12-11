/*
 * Genera I/Q sintético de una señal FPV analógica: video compuesto tipo PAL (campos de 312 líneas,
 * 8 barras de gris) modulado en FM. Sirve para probar fm_cvbs sin hardware.
 *
 * Uso: gen_test -r <fs_Hz> -d <Hz_por_unidad> -c <campos> [-s SNR_dB] [-o offset_Hz] > salida.f32
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <getopt.h>

static double fs = 20e6, kf = 8e6, snr_db = 100, offset = 0;

static double gauss(void) {
    double u = (rand() + 1.0) / (RAND_MAX + 2.0), v = (rand() + 1.0) / (RAND_MAX + 2.0);
    return sqrt(-2 * log(u)) * cos(2 * M_PI * v);
}

/* Nivel CVBS en el instante t (us) de la línea 'ln' de un campo: sync -0.3, negro 0, blanco 0.7 */
static double cvbs(int ln, double t) {
    if (ln < 3) {                                  /* vsync: dos pulsos anchos por línea */
        double h = fmod(t, 32.0);
        return h < 27.3 ? -0.3 : 0.0;
    }
    if (t < 4.7) return -0.3;                      /* hsync */
    if (ln < 23 || t < 10.5 || t >= 62.5) return 0.0;  /* blanking */
    int bar = (int)((t - 10.5) / 52.0 * 8);
    return 0.7 * bar / 7.0;
}

int main(int argc, char **argv) {
    int fields = 3, c;
    while ((c = getopt(argc, argv, "r:d:c:s:o:")) != -1) {
        switch (c) {
        case 'r': fs = atof(optarg); break;
        case 'd': kf = atof(optarg); break;
        case 'c': fields = atoi(optarg); break;
        case 's': snr_db = atof(optarg); break;
        case 'o': offset = atof(optarg); break;
        default: fprintf(stderr, "Uso: gen_test -r fs -d kf -c campos [-s snr_dB] [-o offset_Hz]\n"); return 2;
        }
    }
    double sigma = pow(10, -snr_db / 20) / sqrt(2), phase = 0;
    long per_line = lround(64e-6 * fs);
    srand(1);
    for (int f = 0; f < fields; f++)
        for (int ln = 0; ln < 312; ln++)
            for (long k = 0; k < per_line; k++) {
                double v = cvbs(ln, k / fs * 1e6);
                phase += 2 * M_PI * (kf * v + offset) / fs;
                float iq[2] = { (float)(cos(phase) + sigma * gauss()), (float)(sin(phase) + sigma * gauss()) };
                fwrite(iq, sizeof iq, 1, stdout);
            }
    return 0;
}
