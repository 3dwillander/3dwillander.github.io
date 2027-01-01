# Färdiga ljud för OPL3, SNES och PC Engine. Läggs efter de 163 första i data/presets.bin (de första rörs aldrig).
BAS, LEAD, ARP, TRUM, PSY, FX, KEYS = range(7)
OPL, SNES, PCE = 12, 13, 14
L = []
def snd(name, cat, chip, wave, k, a=0, s=0, r=10, cut=127, res=0, flt=0, arp=0, arpr=0, vib=0, lfo=40, gl=0, ring=0, oct=0, det=0, crush=0, lev=110, step=0, drv=0, x=()):
    b = [chip, wave, *k, a, s, r, cut, res, flt, arp, arpr, vib, lfo, gl, ring, oct & 255, det & 255, crush, lev, step, drv] + list(x) + [0] * (8 - len(x))
    n = name.encode(); assert len(n) <= 15, name; assert len(b) == 32
    L.append(n.ljust(15, b'\0') + bytes([cat]) + bytes(b))
M = lambda mul, wf=0: mul | wf << 4         # mul: 0 = x1, 1 = x0,5, 2 = x2 ...
I = lambda i: round((i + .5) / 24 * 127)    # SNES-instrument
W = lambda i: i * 16 + 8                    # PC Engine-våg
# ---- OPL3 ----
snd("OPL-bas", BAS, OPL, 0, (34, 55, 0, 45), s=50, oct=-1, ring=35, lev=118, x=(0, 0, 0, 0, 100))
snd("OPL-rullbas", BAS, OPL, 0, (44, 30, 0, 60), r=8, drv=25, cut=98, res=35, flt=4, oct=-2, ring=25, lev=120, x=(M(0, 2), M(0, 1), 0, 0, 110))
snd("OPL-syrabas", BAS, OPL, 2, (46, 38, 20, 70), s=20, oct=-1, ring=40, lev=115, drv=15, x=(M(0, 7), M(2), M(0, 1), 0, 70, 50, 90))
snd("Sågtand-sub", BAS, OPL, 1, (0, 60, 0, 0), s=80, r=12, cut=70, flt=1, oct=-2, lev=122, x=(M(0, 7), 0, 0, 0, 60, 0, 0, 20))
snd("Demongitarr", LEAD, OPL, 0, (78, 95, 8, 20), s=90, r=20, oct=-1, ring=105, vib=6, lev=100, drv=45, x=(M(0, 1), M(0), 0, 0, 120))
snd("AdLib-lead", LEAD, OPL, 0, (30, 85, 15, 25), s=95, r=25, vib=14, lfo=52, ring=45, lev=105, x=(M(2), M(0, 2), 0, 0, 90, 0, 0, 12))
snd("OPL-orgel", KEYS, OPL, 5, (18, 100, 0, 0), s=115, r=15, vib=6, lfo=60, lev=100, x=(M(1), M(3), M(2, 2), M(0), 80, 70, 60, 25))
snd("OPL-klocka", KEYS, OPL, 3, (44, 75, 0, 20), r=70, lev=105, x=(M(7), M(2), M(3, 1), M(0), 80, 50, 60, 20))
snd("OPL-elpiano", KEYS, OPL, 3, (26, 72, 0, 40), r=35, lev=110, x=(M(13), M(0), M(0), M(0, 0), 45, 50, 80, 18))
snd("Tracker-pluck", ARP, OPL, 0, (36, 30, 0, 70), r=15, ring=20, lev=110, x=(M(3, 4), M(0, 2), 0, 0, 90))
snd("Kvartsarp", ARP, OPL, 3, (40, 30, 20, 35), r=20, cut=104, res=30, flt=1, lev=122, x=(M(2, 3), M(0, 3), M(5, 5), M(2, 1), 80, 90, 60, 35))
snd("OPL-gurgel", PSY, OPL, 2, (40, 45, 110, 20), s=60, r=15, oct=-1, lfo=105, ring=70, lev=105, x=(M(3, 5), M(1, 4), M(2), 0, 90, 80, 90, 30))
snd("Skogssyra", PSY, OPL, 2, (52, 22, 60, 90), r=12, cut=78, res=80, flt=4, lfo=85, ring=50, lev=112, drv=20, x=(M(5, 1), M(2, 7), M(1, 2), M(0, 6), 100, 90, 80, 45))
snd("Metallsvärm", PSY, OPL, 4, (70, 32, 90, 50), r=30, lfo=90, ring=80, lev=100, x=(M(13, 4), M(7, 5), M(9, 2), M(3), 50, 90, 80, 90))
snd("OPL-zap", FX, OPL, 0, (90, 35, 0, 127), r=25, ring=90, lev=100, x=(M(5, 7), M(2, 4), 0, 0, 127))
snd("OPL-kick", TRUM, OPL, 0, (4, 22, 0, 60), r=6, oct=-2, ring=10, lev=127, drv=25, x=(M(1), M(0), 0, 0, 127))
snd("OPL-virvel", TRUM, OPL, 6, (70, 20, 0, 0), r=10, lev=120, x=(M(0), M(2)))
snd("OPL-hihat", TRUM, OPL, 7, (0, 9, 0, 0), r=6, cut=70, flt=3, lev=115, x=(M(5), M(3)))
snd("OPL-cymbal", TRUM, OPL, 7, (100, 62, 0, 0), r=45, cut=60, flt=3, lev=110, x=(M(4), M(7)))
# ---- SNES: Rörelse = eko. x = (loop, ekotid x 16 ms, återkoppling, filter) ----
snd("SNES-stråkar", KEYS, SNES, 0, (I(0), 100, 40, 0), a=45, s=115, r=60, vib=3, lev=110, x=(0, 10, 60, 1))
snd("SNES-kör", KEYS, SNES, 0, (I(1), 105, 55, 0), a=55, s=118, r=70, vib=3, lev=115, x=(0, 12, 70, 1))
snd("Glaspad", KEYS, SNES, 0, (I(15), 110, 60, 0), a=60, s=118, r=85, lev=115, x=(0, 15, 75, 1))
snd("SNES-flöjt", LEAD, SNES, 0, (I(2), 95, 45, 0), s=112, r=30, vib=10, lfo=58, lev=110, x=(0, 11, 60, 1))
snd("Panflöjt", LEAD, SNES, 0, (I(9), 95, 55, 0), s=110, r=35, vib=8, lfo=50, lev=110, x=(0, 13, 70, 1))
snd("SNES-brass", LEAD, SNES, 0, (I(8), 95, 25, 0), s=112, r=22, lev=110, x=(0, 8, 45, 1))
snd("SNES-dist", LEAD, SNES, 0, (I(11), 100, 30, 0), s=112, r=22, oct=-1, vib=4, lev=105, x=(0, 9, 50, 0))
snd("Regnharpa", ARP, SNES, 0, (I(3), 100, 60, 0), s=100, r=70, lev=115, x=(0, 9, 80, 1))
snd("SNES-klockspel", ARP, SNES, 0, (I(4), 100, 50, 0), s=100, r=70, lev=108, x=(0, 12, 75, 2))
snd("SNES-marimba", ARP, SNES, 0, (I(10), 90, 35, 0), s=90, r=45, lev=118, x=(0, 8, 60, 1))
snd("SNES-elpiano", KEYS, SNES, 0, (I(5), 105, 35, 0), s=105, r=50, lev=115, x=(0, 10, 55, 1))
snd("SNES-slapbas", BAS, SNES, 0, (I(6), 80, 0, 0), s=70, r=14, oct=-1, lev=122)
snd("SNES-synthbas", BAS, SNES, 0, (I(7), 50, 0, 0), s=40, r=12, oct=-1, lev=118)
snd("SNES-puka", TRUM, SNES, 0, (I(12), 110, 30, 0), s=110, r=60, lev=122, x=(0, 7, 50, 1))
snd("SNES-kick", TRUM, SNES, 0, (I(13), 110, 0, 0), s=120, r=40, lev=127)
snd("SNES-virvel", TRUM, SNES, 0, (I(14), 110, 12, 0), s=120, r=40, lev=122, x=(0, 5, 40, 1))
snd("Skogskör", PSY, SNES, 0, (I(1), 70, 90, 0), a=10, s=70, r=45, oct=-1, vib=8, lfo=30, ring=35, lev=110, x=(0, 14, 110, 3))
snd("Spökflöjt", PSY, SNES, 0, (I(9), 60, 100, 25), s=50, r=50, ring=60, vib=12, lfo=80, lev=108, x=(0, 7, 115, 2))
snd("PMOD-skrik", FX, SNES, 0, (I(8), 70, 80, 90), s=70, r=40, ring=120, lev=100, x=(0, 4, 115, 0))
# ---- PC Engine: wave 1 = bank A, 2 = bank B. x = (kanal 2) ----
snd("PC-bas", BAS, PCE, 1, (W(5), 50, 0, 8), s=60, r=10, cut=95, flt=1, oct=-1, lev=118, step=1, x=(25,))
snd("PC-rullbas", BAS, PCE, 2, (W(1), 22, 0, 45), r=8, cut=62, res=50, flt=4, oct=-2, lev=122, drv=15)
snd("Turbolead", LEAD, PCE, 1, (W(4), 85, 0, 6), s=100, r=22, vib=12, lfo=55, lev=108, step=1, x=(55,))
snd("PC-FM-lead", LEAD, PCE, 1, (W(0), 85, 55, 10), s=100, r=22, vib=8, lfo=55, ring=48, lev=105)
snd("PC-pluck", ARP, PCE, 1, (W(7), 28, 0, 0), r=18, lev=115, step=1, x=(40,))
snd("PC-orgelarp", ARP, PCE, 1, (W(3), 30, 0, 0), s=20, r=15, arp=3, arpr=16, lev=110, step=1)
snd("PC-klocka", KEYS, PCE, 2, (W(3), 72, 30, 0), r=70, ring=80, lev=108, x=(20,))
snd("PC-growl", PSY, PCE, 2, (W(5), 45, 95, 20), s=70, r=14, cut=75, res=70, flt=4, oct=-1, ring=8, lev=110, drv=30)
snd("PC-insekt", PSY, PCE, 2, (W(6), 18, 110, 70), r=10, cut=90, res=80, flt=2, ring=100, lev=125)
snd("PC-laser", FX, PCE, 1, (W(5), 35, 60, 127), r=20, ring=64, lev=105)
snd("PC-brusvirvel", TRUM, PCE, 3, (95, 18, 0, 30), r=10, lev=112, step=1)
snd("PC-hihat", TRUM, PCE, 3, (127, 8, 0, 0), r=6, cut=60, flt=3, lev=112, step=1)
snd("PC-tom", TRUM, PCE, 1, (W(1), 26, 0, 70), r=12, oct=-1, lev=122)
p = 'data/presets.bin'; old = open(p, 'rb').read()[:163 * 48]
names = {old[i:i + 15].split(b'\0')[0] for i in range(0, len(old), 48)}
for x in L: assert x[:15].split(b'\0')[0] not in names, x[:15]; names.add(x[:15].split(b'\0')[0])
open(p, 'wb').write(old + b''.join(L)); print(len(L), 'nya ljud')
