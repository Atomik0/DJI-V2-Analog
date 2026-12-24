// sdrring: lectura con caché del anillo I/Q de la radio, para el receptor analógico.
//
// Solo lee. Expone una zona fija de memoria (los dos anillos I/Q) en /dev/sdrring:
//   mmap   -> esa zona, solo lectura y con caché
//   ioctl  -> descarta de la caché un bloque que la radio acaba de reescribir
// Rechaza escritura, ejecución y cualquier dirección fuera del anillo.
//
// No hay cabeceras oficiales de este kernel. Las estructuras de abajo salen de la
// información de depuración de pigeon_modem.ko e icc_chnl_v2.ko (firmware 01.00.0606);
// comprobar.py las compara con esos archivos. SOLO vale para el kernel de VERMAGIC.
typedef unsigned int u32;
typedef unsigned long ulong;

#define VERMAGIC "4.9.130-rt125-gd0ff6e0ec4f2 SMP preempt mod_unload ARMv7 p2v8 "

#define RING_PHYS 0xFAD76000u      // página que contiene los anillos de las dos antenas
#define RING_LEN  0x000B5000u
#define LINE      64u              // línea de caché del Cortex-A7
#define IOC_TAG   0x5352u          // cmd = IOC_TAG<<16 | bytes/64, arg = desplazamiento

#define EPERM  1
#define EBUSY  16
#define ENOMEM 12
#define EINVAL 22
#define ENOTTY 25

#define VM_WRITE    0x02u
#define VM_EXEC     0x04u
#define VM_MAYWRITE 0x20u
#define VM_MAYEXEC  0x40u

struct module {
    u32 state;
    u32 list[2];
    char name[60];
    char pad1[0xe8 - 0x48];
    int (*init)(void);
    char pad2[0x1ec - 0xec];
    void (*exit)(void);
    char pad3[0x200 - 0x1f0];
};
struct vm_area_struct {
    ulong vm_start, vm_end;
    char pad1[0x24 - 0x08];
    u32 vm_page_prot;
    ulong vm_flags;
    char pad2[0x4c - 0x2c];
    ulong vm_pgoff;
    void *vm_file, *vm_private_data;
};
struct file_operations {
    struct module *owner;
    void *pad1[8];
    long (*unlocked_ioctl)(void *, unsigned int, ulong);
    void *compat_ioctl;
    int (*mmap)(void *, struct vm_area_struct *);
    int (*open)(void *, void *);
    void *flush;
    int (*release)(void *, void *);
    void *pad2[15];
};
struct miscdevice {
    int minor;
    const char *name;
    const struct file_operations *fops;
    void *list[2], *parent, *this_device, *groups;
    const char *nodename;
    unsigned short mode;
};

#ifndef PRUEBA_PC
#define AT(t, f, o) _Static_assert(__builtin_offsetof(struct t, f) == (o), #t "." #f)
AT(module, name, 0x0c); AT(module, init, 0xe8); AT(module, exit, 0x1ec);
AT(vm_area_struct, vm_page_prot, 0x24); AT(vm_area_struct, vm_flags, 0x28); AT(vm_area_struct, vm_pgoff, 0x4c);
AT(file_operations, unlocked_ioctl, 0x24); AT(file_operations, mmap, 0x2c);
AT(file_operations, open, 0x30); AT(file_operations, release, 0x38);
AT(miscdevice, fops, 0x08); AT(miscdevice, nodename, 0x20); AT(miscdevice, mode, 0x24);
_Static_assert(sizeof(struct module) == 0x200, "module");
_Static_assert(sizeof(struct vm_area_struct) == 0x58, "vm_area_struct");
_Static_assert(sizeof(struct file_operations) == 0x78, "file_operations");
_Static_assert(sizeof(struct miscdevice) == 0x28, "miscdevice");
#endif

extern int misc_register(struct miscdevice *);
extern void misc_deregister(struct miscdevice *);
extern int remap_pfn_range(struct vm_area_struct *, ulong addr, ulong pfn, ulong size, u32 prot);
extern void *ioremap_cache(u32 phys, u32 size);
extern void iounmap(volatile void *);

static char *ring;                 // vista del kernel; solo existe mientras está abierto
static int busy;

#ifdef PRUEBA_PC
void prueba_linea(const char *p);
#define cache_drop(p) prueba_linea(p)
#define barrier_all() ((void)0)
#else
// "Limpiar e invalidar": nadie escribe por esta vista, así que no hay nada que limpiar, y
// a diferencia de "invalidar" a secas nunca podría tirar datos ajenos.
static inline void cache_drop(const char *p) {
    __asm__ volatile("mcr p15, 0, %0, c7, c14, 1" :: "r"(p) : "memory");
}
static inline void barrier_all(void) { __asm__ volatile("dsb ish" ::: "memory"); }
#endif

static int ring_open(void *inode, void *file) {
    (void)inode; (void)file;
    if (__sync_lock_test_and_set(&busy, 1)) return -EBUSY;
    ring = ioremap_cache(RING_PHYS, RING_LEN);
    if (!ring) {
        __sync_lock_release(&busy);
        return -ENOMEM;
    }
    return 0;
}

static int ring_release(void *inode, void *file) {
    (void)inode; (void)file;
    iounmap(ring);
    ring = 0;
    __sync_lock_release(&busy);
    return 0;
}

static int ring_mmap(void *file, struct vm_area_struct *vma) {
    (void)file;
    if (vma->vm_flags & (VM_WRITE | VM_EXEC)) return -EPERM;
    if (vma->vm_pgoff != 0 || vma->vm_end - vma->vm_start != RING_LEN) return -EINVAL;
    vma->vm_flags &= ~(ulong)(VM_MAYWRITE | VM_MAYEXEC);   // tampoco después, con mprotect
    return remap_pfn_range(vma, vma->vm_start, RING_PHYS >> 12, RING_LEN, vma->vm_page_prot);
}

static long ring_ioctl(void *file, unsigned int cmd, ulong off) {
    (void)file;
    u32 len = (cmd & 0xffffu) * LINE;
    if (cmd >> 16 != IOC_TAG) return -ENOTTY;
    if (len == 0 || (off & (LINE - 1)) || off >= RING_LEN || len > RING_LEN - off) return -EINVAL;
    barrier_all();
    for (u32 i = 0; i < len; i += LINE) cache_drop(ring + off + i);
    barrier_all();
    return 0;
}

extern struct module __this_module;
static const struct file_operations fops = {
    .owner = &__this_module,
    .unlocked_ioctl = ring_ioctl,
    .mmap = ring_mmap,
    .open = ring_open,
    .release = ring_release,
};
static struct miscdevice dev = { .minor = 255, .name = "sdrring", .fops = &fops, .mode = 0400 };

int init_module(void) { return misc_register(&dev); }
void cleanup_module(void) { misc_deregister(&dev); }

#ifdef PRUEBA_PC
struct module __this_module;
#else
__attribute__((section(".gnu.linkonce.this_module"), aligned(64), used))
struct module __this_module = { .name = "sdrring", .init = init_module, .exit = cleanup_module };
#define INFO(n, s) __attribute__((section(".modinfo"), used, aligned(1))) static const char info_##n[] = s
INFO(license, "license=Dual MIT/GPL");
INFO(desc, "description=Lectura con cache del anillo I/Q (solo lectura)");
INFO(depends, "depends=");
INFO(vermagic, "vermagic=" VERMAGIC);
#endif
