CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -std=gnu11
LDLIBS  = -lm

# Compilación cruzada para las gafas (ARMv7). Requiere: sudo apt install gcc-arm-linux-gnueabihf
ARM_CC     ?= arm-linux-gnueabihf-gcc
ARM_CFLAGS ?= -O2 -static -march=armv7-a -mfpu=neon -mfloat-abi=hard

all: fm_cvbs gen_test

fm_cvbs: fm_cvbs.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

gen_test: gen_test.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

arm: fm_cvbs.c
	$(ARM_CC) $(ARM_CFLAGS) -o fm_cvbs.arm $< $(LDLIBS)

test: all
	./test.sh

clean:
	rm -rf fm_cvbs gen_test fm_cvbs.arm test_out

.PHONY: all arm test clean
