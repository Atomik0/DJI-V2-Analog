// Prueba en PC de la lógica del módulo con un kernel simulado: límites, permisos y apertura.
#define PRUEBA_PC
#define init_module mod_init          // esos nombres ya existen en algunas libc
#define cleanup_module mod_exit
#include "sdrring.c"
#include <stdio.h>
static char mem[RING_LEN];
static long lineas; static const char *lo, *hi;
static int maps, unmaps, remaps, fallo_map; static ulong r_pfn, r_size;
int misc_register(struct miscdevice *d) { return d->fops == &fops ? 0 : -1; }
void misc_deregister(struct miscdevice *d) { (void)d; }
void *ioremap_cache(u32 p, u32 n) { if (fallo_map || p != RING_PHYS || n != RING_LEN) return 0; maps++; return mem; }
void iounmap(volatile void *p) { if (p == mem) unmaps++; }
int remap_pfn_range(struct vm_area_struct *v, ulong a, ulong pfn, ulong n, u32 pr) { (void)v; (void)a; (void)pr; remaps++; r_pfn = pfn; r_size = n; return 0; }
void prueba_linea(const char *p) { lineas++; if (!lo || p < lo) lo = p; if (!hi || p > hi) hi = p; }
static int bad;
#define C(x) do { if (!(x)) { printf("FALLA: %s\n", #x); bad = 1; } } while (0)
#define CMD(n) (0x53520000u | (n) / 64u)
int main(void) {
    C(init_module() == 0);
    fallo_map = 1; C(ring_open(0, 0) == -ENOMEM); fallo_map = 0;
    C(ring_open(0, 0) == 0);                         // el fallo anterior no lo dejó ocupado
    C(ring_open(0, 0) == -EBUSY);
    // Los seis bloques reales (2 antenas x 3) caben y no se salen.
    for (int ch = 0; ch < 2; ch++) for (int r = 0; r < 3; r++) {
        ulong off = (ch ? 0x5A780u : 0x780u) + r * 0x1E000u;
        lineas = 0; lo = hi = 0;
        C(ring_ioctl(0, CMD(0x1E000u), off) == 0);
        C(lineas == 0x1E000 / 64 && lo == mem + off && hi == mem + off + 0x1E000 - 64);
    }
    lineas = 0;
    C(ring_ioctl(0, CMD(0), 0) == -EINVAL);
    C(ring_ioctl(0, CMD(64), 32) == -EINVAL);
    C(ring_ioctl(0, CMD(64), RING_LEN) == -EINVAL);
    C(ring_ioctl(0, CMD(128), RING_LEN - 64) == -EINVAL);
    C(ring_ioctl(0, CMD(64), 0xFFFFFFC0u) == -EINVAL);
    C(ring_ioctl(0, 0x5352FFFFu, 0) == -EINVAL);
    C(ring_ioctl(0, 0x12340001u, 0) == -ENOTTY);
    C(lineas == 0);
    C(ring_ioctl(0, CMD(64), RING_LEN - 64) == 0 && lineas == 1);
    struct vm_area_struct v = { .vm_start = 0x10000, .vm_end = 0x10000 + RING_LEN, .vm_flags = 0x79 };
    C(ring_mmap(0, &v) == 0 && remaps == 1 && r_pfn == 0xFAD76 && r_size == RING_LEN && v.vm_flags == 0x19);
    v.vm_flags = 0x7B; C(ring_mmap(0, &v) == -EPERM);
    v.vm_flags = 0x7D; C(ring_mmap(0, &v) == -EPERM);
    v.vm_flags = 0x79; v.vm_pgoff = 1; C(ring_mmap(0, &v) == -EINVAL);
    v.vm_pgoff = 0; v.vm_end += 0x1000; C(ring_mmap(0, &v) == -EINVAL);
    v.vm_end -= 0x2000; C(ring_mmap(0, &v) == -EINVAL);
    C(remaps == 1);
    C(ring_release(0, 0) == 0 && maps == 1 && unmaps == 1 && ring_open(0, 0) == 0);
    printf("logica del modulo: %s\n", bad ? "FALLA" : "PASA");
    return bad;
}
