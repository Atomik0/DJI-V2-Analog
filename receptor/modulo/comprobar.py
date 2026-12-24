#!/usr/bin/env python3
"""Comprueba que sdrring.ko es compatible con el kernel de las gafas, sin cargarlo.

Uso: comprobar.py sdrring.ko kallsyms.txt modulo_dji.ko [modulo_dji.ko ...]
  kallsyms.txt  -> adb shell cat /proc/kallsyms
  modulo_dji.ko -> adb pull /system/lib/modules/pigeon_modem.ko (no publicar)
Variable DWARFDUMP: ruta de llvm-dwarfdump, para comparar tambien las estructuras.
"""
import os, re, struct, subprocess, sys

mal = 0
def ok(c, t):
    global mal
    mal |= not c
    print(("  ok     " if c else "  FALLA  ") + t)

class Elf:
    def __init__(s, p):
        s.d = d = open(p, 'rb').read()
        assert d[:6] == b'\x7fELF\x01\x01', p
        s.type, s.mach = struct.unpack_from('<HH', d, 16)
        s.flags = struct.unpack_from('<I', d, 36)[0]
        off, = struct.unpack_from('<I', d, 32); n, sn = struct.unpack_from('<HH', d, 48)
        h = [struct.unpack_from('<10I', d, off + 40 * i) for i in range(n)]
        nm = lambda t, o: d[t[4] + o:d.index(b'\0', t[4] + o)].decode()
        s.sec = [(nm(h[sn], x[0]), x) for x in h]
        s.by = {a: x for a, x in s.sec}
        st = s.by['.symtab']; ss = h[st[6]]; s.sym = []
        for o in range(st[4], st[4] + st[5], 16):
            a, v, z, i, _, x = struct.unpack_from('<IIIBBH', d, o); s.sym.append((nm(ss, a), v, x, i))
    def data(s, n): x = s.by[n]; return s.d[x[4]:x[4] + x[5]]
    def rels(s, n):
        x = s.by['.rel' + n]
        return [(o, i & 255, s.sym[i >> 8]) for o, i in struct.iter_unpack('<II', s.d[x[4]:x[4] + x[5]])]
    def info(s): return dict(e.decode().split('=', 1) for e in s.data('.modinfo').split(b'\0') if b'=' in e)

ko, ref = Elf(sys.argv[1]), [Elf(p) for p in sys.argv[3:]]
ks = open(sys.argv[2], encoding='ascii', errors='replace').read()
TM = '.gnu.linkonce.this_module'
print('Formato')
ok((ko.type, ko.mach, ko.flags) == (1, 40, 0x5000000), 'objeto ARM EABI5')
for r in ref:
    ok(ko.info()['vermagic'] == r.info()['vermagic'], 'mismo vermagic que DJI: ' + repr(ko.info()['vermagic']))
    ok('__versions' not in r.by, 'el kernel no pide versiones por simbolo')
    ok(ko.by[TM][5] == r.by[TM][5] and ko.by[TM][8] == r.by[TM][8], 'struct module: mismo tamano y alineacion')
    f = lambda e: [(o, t, s[0]) for o, t, s in sorted(e.rels(TM), key=lambda q: q[0])]
    ok(f(ko) == f(r), 'init y exit en la misma posicion: ' + str([hex(q[0]) for q in f(ko)]))
ok(ko.data(TM)[12:20] == b'sdrring\0', 'nombre en su sitio')
print('Simbolos')
for n, v, x, i in ko.sym:
    if x == 0 and n: ok(re.search(r' __ksymtab_%s$' % re.escape(n), ks, re.M) is not None, 'exportado: ' + n)
print('Reubicaciones')
admit = {2: 'ABS32', 28: 'CALL', 29: 'JUMP24', 40: 'V4BX', 42: 'PREL31', 43: 'MOVW_ABS_NC', 44: 'MOVT_ABS'}
us = {t for n, x in ko.sec if x[1] == 9 for _, t, _ in ko.rels(n[4:])}
# Solo los que ya usan los modulos de DJI, que este kernel carga.
dji = {t for r in ref for n, x in r.sec if x[1] == 9 and not n.startswith('.rel.debug') for _, t, _ in r.rels(n[4:])}
print('  DJI usa: ' + ', '.join(admit.get(t, str(t)) for t in sorted(dji)))
ok(us <= dji, 'solo tipos que admite el cargador: ' + ', '.join(admit.get(t, str(t)) for t in sorted(us)))
ok(not any(x[1] == 4 for _, x in ko.sec), 'sin secciones RELA')

dd = os.environ.get('DWARFDUMP')
if dd:
    print('Estructuras (comparadas con los modulos de DJI)')
    want = {'vm_area_struct': (0x58, dict(vm_start=0, vm_end=4, vm_page_prot=0x24, vm_flags=0x28, vm_pgoff=0x4c)),
            'file_operations': (0x78, dict(owner=0, unlocked_ioctl=0x24, mmap=0x2c, open=0x30, release=0x38)),
            'miscdevice': (0x28, dict(minor=0, name=4, fops=8, this_device=0x18, nodename=0x20, mode=0x24)),
            'module': (0x200, dict(name=0xc, init=0xe8, exit=0x1ec))}
    for p in sys.argv[3:]:
        t = subprocess.run([dd, '--debug-info', p], capture_output=True, text=True, encoding='utf-8', errors='replace').stdout
        for n, (size, fl) in want.items():
            got = None
            for b in re.split(r'\n(?=0x[0-9a-f]+:\s+DW_TAG_structure_type)', t):
                hd = b.split('\n0x', 1)[0]
                if '("%s")' % n in hd and 'DW_AT_byte_size' in hd:
                    ind = len(re.match(r'0x[0-9a-f]+:(\s+)', b).group(1)) + 2
                    got = int(re.search(r'byte_size\s*\((\w+)\)', hd).group(1), 16), {
                        a: int(o, 16) for a, o in re.findall(
                            r'\n0x[0-9a-f]+:\s{%d}DW_TAG_member\n\s+DW_AT_name\s*\("(\w+)"\)(?:\n\s+DW_AT_(?!data_member|name)[^\n]*)*\n\s+DW_AT_data_member_location\s*\((\w+)\)' % ind, b)}
                    break
            ok(got is not None and got[0] == size and all(got[1].get(k) == v for k, v in fl.items()), '%s en %s' % (n, os.path.basename(p)))
print('RESULTADO:', 'FALLA' if mal else 'COMPATIBLE en todo lo comprobable sin cargarlo')
sys.exit(1 if mal else 0)
