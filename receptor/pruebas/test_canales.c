// Comprueba la tabla de canales y la navegación por bandas. El código probado es el
// del propio receptor: test.sh extrae ese trozo de sdr_analog_live.c en canales.inc.
#include <stdint.h>
#include <stdio.h>
#include <strings.h>
#include "canales.inc"
static int bad = 0;
#define C(x) do { if (!(x)) { printf("FALLA: %s\n", #x); bad = 1; } } while (0)
int main(void) {
    C(NUM_CHANNELS == 48);
    C(CHANNELS[chan_parse("5")].freq_mhz == 5806);
    C(CHANNELS[chan_parse("a4")].freq_mhz == 5805);
    C(CHANNELS[chan_parse("F4")].freq_mhz == 5800);
    C(chan_parse("E8") < 0 && chan_parse("0") < 0 && chan_parse("9") < 0 && chan_parse("X1") < 0 && chan_parse("12") < 0);
    C(chan_step(7, 1, 0) == 0 && chan_step(0, -1, 0) == 7);
    C(chan_step(chan_parse("E7"), 1, 0) == chan_parse("E1"));      // salta E8
    C(chan_step(chan_parse("B8"), 0, 1) == chan_parse("E7"));
    int seen = 0, ch = 0;
    for (int b = 0; b < NUM_BANDS; b++) {
        int s = ch;
        do {
            seen++;
            int sint = CHANNELS[ch].freq_mhz - 3;   // se sintoniza 3 MHz por debajo (BASE_OFF)
            C(sint >= RF_MIN_MHZ && sint <= RF_MAX_MHZ);
            ch = chan_step(ch, 1, 0);
        } while (ch != s);
        ch = chan_step(ch, 0, 1);
    }
    C(seen == 47);
    printf("canales alcanzables: %d -> %s\n", seen, bad ? "FALLA" : "PASA");
    return bad;
}
