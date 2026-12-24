// Señal sintética PAL/NTSC en I/Q (15,36 MSPS, int16) para el modo -sim del receptor.
// Uso: gen_iq pal|ntsc > senal.iq    NTSC lleva líneas blancas de una fila para vigilar el detalle fino.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
int main(int c,char**v){int nt=!strcmp(v[1],"ntsc");double fs=15.36e6,L=nt?976.0+16.0/75:983.04,sp=L/2;int N=nt?525:625,va=nt?4:1,vb=nt?266:313;long T=lround(L*N);double ph=0;srand(1);
for(long n=0;n<T;n++){double p=fmod(n,L),us=p/15.36;int l=(int)(n/L)+1;long h=(long)(n/sp);long ha=2*(va-1),hb=nt?531:0;if(!nt){ha=0;hb=625;}
int nb=nt?6:5;double hp=fmod(n,sp)/15.36;double y;int act=nt?((l>=22&&l<=261)||(l>=285&&l<=524)):((l>=23&&l<=310)||(l>=336&&l<=623));
if((h>=ha&&h<ha+nb)||(h>=hb&&h<hb+nb))y=hp<27.3?-.3:0;else if(us<4.7)y=-.3;else if(act&&us>10.5&&us<62){int rr=nt?(l<270?l-22:l-285):0;y=(nt&&rr%20==10&&us>20&&us<50)?.7:.7*floor((us-10.5)/51.5*8)/9;}else y=0;
double b=-9500+y/.3*8031;ph+=2*M_PI*b/65536;double g=(rand()/(double)RAND_MAX-.5)*1500;int16_t q[2]={(int16_t)(9000*cos(ph)+g),(int16_t)(9000*sin(ph)-g)};fwrite(q,4,1,stdout);}return 0;}
