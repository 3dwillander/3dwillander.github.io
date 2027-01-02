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
# ---- 🎮 Spel: ljud i samma stil som kända spel. Egna inställningar, inga samplingar eller melodier från spelen ----
SPEL = 8
G = {}                                   # namn -> [spel, tillägg i TrackExt]
PULSE, TRI, NOISE, GB, SID, SMP, MD, PSG, ST, AM = 0, 1, 2, 3, 4, 7, 8, 9, 10, 11
def spel(name, game, *a, ext=None, **k): G[name] = [game, ext or {}]; snd(name, SPEL, *a, **k)
R = dict(real=1); D12, D25, D50 = 15, 47, 80       # pulsbredder som NES och Game Boy har
def sid(**k): return dict(real=1, sidModel=1, **k)
def op(d, su=(0, 0, 0, 0)): return dict(real=1, opDecay=list(d), opSus=list(su))
# NES
spel("Robotlead", "Mega Man 2", PULSE, 0, (D25, 92, 0, 0), s=92, r=14, vib=17, lfo=58, lev=102, step=1, ext=R)
spel("Robotbas", "Mega Man 2", TRI, 0, (0, 52, 0, 5), s=100, r=5, oct=-1, lev=121, step=1, ext=R)
spel("Svamppluck", "Super Mario Bros.", PULSE, 0, (D50, 34, 0, 0), s=0, r=9, lev=101, step=1, ext=R)
spel("Triforcelead", "The Legend of Zelda", PULSE, 0, (D50, 100, 0, 0), s=105, r=18, vib=9, lfo=52, lev=99, step=1, ext=R)
spel("Vampyrpuls", "Castlevania", PULSE, 0, (D12, 66, 0, 0), s=70, r=10, vib=13, lfo=60, lev=108, step=1, ext=R)
spel("Planetkuslig", "Metroid", PULSE, 0, (D12, 110, 0, 0), a=28, s=105, r=60, vib=26, lfo=34, det=9, lev=104, ext=R)
spel("Siliusbas", "Journey to Silius", SMP, 0, (124, 78, 0, 0), s=90, r=14, oct=-1, lev=124)
spel("Surfarkick", "Silver Surfer", TRI, 0, (0, 17, 0, 112), r=5, oct=-1, lev=127, drv=12, ext=R)
spel("Surfararp", "Silver Surfer", PULSE, 0, (D25, 58, 0, 0), s=45, r=10, arp=4, lev=102, step=1, ext=R)
spel("Ninjalead", "Ninja Gaiden", PULSE, 0, (D50, 88, 0, 4), s=90, r=12, vib=22, lfo=62, gl=18, lev=100, step=1, ext=R)
spel("Kommandobrus", "Contra", NOISE, 0, (86, 21, 0, 34), r=7, lev=113, step=1, ext=R)
spel("Fluffpuls", "Kirby's Adventure", PULSE, 0, (D50, 46, 0, 0), s=35, r=12, vib=14, lfo=70, oct=1, lev=96, step=1, ext=R)
# Game Boy
spel("Blockmelodi", "Tetris", PULSE, 0, (D25, 48, 0, 0), s=40, r=11, lev=103, step=1, ext=R)
spel("Blockbas", "Tetris", GB, 0, (8, 44, 0, 4), s=40, r=8, oct=-1, lev=119, step=1, ext=R)
spel("Fickarp", "Pokémon Röd/Blå", PULSE, 0, (D12, 44, 0, 0), s=25, r=9, arp=3, arpr=16, lev=110, step=1, ext=R)
spel("Fickbas", "Pokémon Röd/Blå", GB, 0, (30, 58, 0, 0), s=75, r=8, oct=-1, lev=118, step=1, ext=R)
spel("Drömölead", "Link's Awakening", GB, 0, (62, 95, 22, 0), s=100, r=26, vib=6, lfo=48, lev=108, step=1, ext=R)
# C64
spel("Kommandolead", "Commando", SID, 2, (100, 92, 62, 0), s=98, r=22, flt=1, vib=13, lfo=50, lev=100, ext=sid())
spel("Montybas", "Monty on the Run", SID, 2, (58, 44, 30, 34), s=45, r=8, res=25, flt=1, oct=-1, lev=116, ext=sid())
spel("Laddararp", "Ocean Loader", SID, 2, (88, 72, 48, 0), s=62, r=26, flt=1, arp=6, lev=101, ext=sid())
spel("Trollkula", "Wizball", SID, 0, (96, 100, 20, 0), a=12, s=108, r=48, flt=1, vib=19, lfo=40, gl=12, lev=118, ext=sid())
spel("Karateklocka", "International Karate", SID, 0, (112, 86, 0, 0), s=0, r=72, flt=1, ring=86, lev=116, ext=sid())
spel("Ninjapluck", "The Last Ninja", SID, 1, (52, 54, 0, 62), s=12, r=30, res=30, flt=1, lev=108, ext=sid())
spel("Sanxstråk", "Sanxion", SID, 2, (74, 112, 76, 0), a=58, s=112, r=66, flt=1, lfo=26, ring=1, lev=101, ext=sid())
spel("Cyberbas", "Cybernoid", SID, 5, (36, 40, 12, 72), s=30, r=9, res=92, flt=1, oct=-1, lev=116, drv=14, ext=sid())
spel("Turrikansync", "Turrican", SID, 1, (104, 84, 22, 40), s=88, r=18, flt=1, vib=10, lfo=54, ring=24, lev=97, ext=sid(sidMod=1))
# Amiga
spel("Bestkör", "Shadow of the Beast", AM, 0, (I(9), 112, 0, 0), a=52, s=112, r=62, vib=4, lfo=36, lev=113, step=1)
spel("Beststråk", "Shadow of the Beast", AM, 0, (I(8), 108, 0, 0), a=34, s=112, r=52, oct=-1, lev=112, step=1)
spel("Turrikanbrass", "Turrican II", AM, 0, (I(12), 84, 0, 0), a=4, s=92, r=20, vib=9, lfo=56, lev=111, step=1)
spel("Turrikanarp", "Turrican II", AM, 0, (I(7), 62, 0, 0), s=70, r=14, arp=4, oct=1, lev=109, step=1)
spel("Flipperpiano", "Pinball Dreams", AM, 0, (I(10), 82, 0, 0), s=100, r=24, lev=117, step=1)
spel("Lotusbas", "Lotus Turbo Challenge 2", AM, 0, (I(6), 56, 0, 0), s=70, r=10, oct=-1, lev=118, drv=12, step=1)
spel("Arenastab", "Speedball 2", AM, 0, (I(13), 66, 0, 0), s=70, r=16, oct=-1, lev=113, drv=18, step=1)
# Atari ST
spel("Dödsbuzz", "Wings of Death", ST, 3, (0, 48, 0, 8), s=60, r=8, oct=-1, lev=111)
spel("Xcesslead", "Lethal Xcess", ST, 0, (72, 90, 12, 0), s=98, r=24, vib=14, lfo=56, lev=106)
spel("Förtrolladarp", "Enchanted Land", ST, 0, (18, 52, 0, 0), s=30, r=14, arp=4, lev=106)
spel("Xenonbas", "Xenon 2", ST, 5, (26, 46, 0, 30), s=45, r=9, oct=-1, lev=107, drv=10)
# Mega Drive FM: modulatorerna får kort decay, det är det som ger slapljudet
spel("Gatubas", "Streets of Rage 2", MD, 4, (76, 46, 0, 52), s=42, r=9, ring=48, oct=-1, lev=117, step=1, drv=10, x=(0, 0, M(1), M(0), 110, 92, 100, 10), ext=op((58, 46, 64, 50), (104, 80, 106, 90)))
spel("Gatupiano", "Streets of Rage 2", MD, 4, (57, 58, 0, 46), s=20, r=16, ring=14, lev=109, step=1, x=(M(0), M(0), M(2), M(0), 88, 96, 74, 22), ext=op((52, 58, 44, 56), (64, 40, 54, 40)))
spel("Gatuackord", "Streets of Rage", MD, 5, (65, 40, 0, 40), s=15, r=20, ring=20, arp=7, lev=107, step=1, x=(M(0), M(0), M(2), M(0), 80, 90, 50, 30), ext=op((49, 42, 38, 42)))
spel("Igelkottbas", "Sonic the Hedgehog", MD, 3, (72, 44, 0, 58), s=38, r=9, ring=36, oct=-1, lev=117, step=1, x=(M(0), M(5), M(0), M(0), 70, 64, 96, 0), ext=op((29, 26, 49, 48), (54, 44, 94, 85)))
spel("Igelkottlead", "Sonic the Hedgehog 2", MD, 4, (80, 90, 14, 20), s=98, r=20, vib=11, lfo=56, ring=30, lev=103, step=1, x=(M(0), M(0), M(3), M(0), 84, 90, 62, 26), ext=op((102, 92, 75, 92), (124, 112, 124, 112)))
spel("Åskgitarr", "Thunder Force IV", MD, 3, (76, 102, 10, 18), s=96, r=18, ring=118, oct=-1, vib=7, lfo=58, lev=98, step=1, drv=52, x=(M(0), M(2), M(1), M(0), 100, 84, 92, 16), ext=op((120, 120, 120, 104), (124, 124, 124, 112)))
spel("Ninjakoto", "Shinobi III", MD, 4, (72, 50, 0, 62), s=0, r=36, ring=24, lev=110, step=1, x=(M(3), M(0), M(7), M(0), 92, 96, 58, 12), ext=op((38, 52, 26, 54)))
spel("Delfinpad", "Ecco the Dolphin", MD, 4, (38, 112, 26, 0), a=48, s=108, r=80, vib=5, lfo=30, lev=118, step=1, x=(M(0), M(0), M(2), M(0), 70, 94, 46, 44), ext=op((120, 112, 120, 112), (124, 112, 124, 112)))
spel("Stjärnbrass", "Gunstar Heroes", MD, 4, (84, 84, 8, 24), a=10, s=96, r=16, ring=42, lev=104, step=1, x=(M(0), M(0), M(0), M(0), 96, 92, 90, 30), ext=op((116, 90, 110, 90), (124, 110, 124, 110)))
# Master System och Mega Drives PSG
spel("Undergubbe", "Alex Kidd in Miracle World", PSG, 0, (0, 32, 0, 0), r=8, lev=101)
spel("Monsterlead", "Wonder Boy III", PSG, 0, (34, 86, 0, 0), s=90, r=22, vib=15, lfo=58, lev=101)
spel("Stjärnarp", "Phantasy Star", PSG, 0, (0, 56, 0, 0), s=30, r=14, arp=3, arpr=16, lev=101)
# OPL3
spel("Helvetesgitarr", "Doom", OPL, 0, (85, 100, 6, 24), s=92, r=12, ring=112, oct=-1, lev=101, drv=42, x=(M(1, 1), M(0), 0, 0, 124), ext=op((120, 104, 0, 0), (124, 112, 0, 0)))
spel("Marsbas", "Doom", OPL, 0, (72, 50, 0, 50), s=50, r=8, ring=44, oct=-1, lev=127, drv=14, x=(M(0), M(0, 1), 0, 0, 104), ext=op((49, 54, 0, 0), (74, 90, 0, 0)))
spel("Piratmarimba", "Monkey Island", OPL, 0, (42, 36, 0, 58), r=22, lev=113, x=(M(4), M(0), 0, 0, 84), ext=op((23, 38, 0, 0)))
spel("Piratorgel", "Monkey Island", OPL, 5, (16, 34, 0, 0), s=70, r=8, lev=104, x=(M(1), M(0), M(3), M(2), 90, 40, 62, 16), ext=op((90, 90, 90, 90), (112, 112, 112, 112)))
spel("Ökenpluck", "Dune", OPL, 3, (68, 62, 10, 44), r=42, vib=6, lfo=44, lev=109, x=(M(2, 2), M(0), M(5, 1), M(0, 1), 88, 78, 54, 26), ext=op((35, 62, 26, 58)))
spel("Rymdlead", "Tyrian", OPL, 3, (68, 88, 16, 20), s=96, r=22, vib=13, lfo=54, ring=36, lev=105, x=(M(0), M(0, 2), M(2), M(0), 88, 84, 74, 34), ext=op((116, 92, 87, 92), (124, 112, 124, 112)))
# SNES
spel("Prinsesstråk", "A Link to the Past", SNES, 0, (I(0), 96, 30, 0), a=22, s=112, r=42, vib=5, lfo=50, lev=112, x=(0, 7, 56, 1))
spel("Prinsessharpa", "A Link to the Past", SNES, 0, (I(3), 84, 44, 0), s=90, r=54, lev=117, x=(0, 7, 62, 1))
spel("Djungelvatten", "Donkey Kong Country", SNES, 0, (I(15), 112, 92, 0), a=48, s=116, r=92, vib=7, lfo=24, lev=114, x=(0, 15, 92, 1))
spel("Djungelklang", "Donkey Kong Country", SNES, 0, (I(4), 92, 78, 0), s=92, r=76, oct=-1, lev=111, x=(0, 11, 96, 1))
spel("Planetkör", "Super Metroid", SNES, 0, (I(1), 112, 70, 0), a=54, s=114, r=88, oct=-1, vib=5, lfo=20, lev=127, x=(0, 14, 88, 1))
spel("Tidsflöjt", "Chrono Trigger", SNES, 0, (I(9), 92, 58, 0), a=6, s=108, r=38, vib=12, lfo=52, lev=111, x=(0, 10, 72, 1))
spel("Tidsslap", "Chrono Trigger", SNES, 0, (I(6), 66, 14, 0), s=52, r=12, oct=-1, lev=127, drv=12, x=(0, 5, 30, 1))
spel("Operastråk", "Final Fantasy VI", SNES, 0, (I(0), 110, 52, 0), a=50, s=116, r=68, oct=-1, vib=4, lfo=44, lev=113, x=(0, 9, 70, 1))
spel("X-gitarr", "Mega Man X", SNES, 0, (I(11), 88, 20, 0), s=96, r=14, oct=-1, vib=8, lfo=62, lev=107, drv=16, x=(0, 6, 40, 0))
spel("Dinosaurtrumma", "Super Mario World", SNES, 0, (I(10), 78, 26, 0), s=80, r=36, oct=1, lev=117, x=(0, 6, 46, 1))
spel("Fartbas", "F-Zero", SNES, 0, (I(6), 54, 8, 8), s=40, r=9, oct=-1, lev=123, drv=18, x=(0, 4, 30, 0))
spel("Rävbrass", "Star Fox", SNES, 0, (I(8), 92, 36, 0), a=4, s=112, r=26, oct=-1, lev=113, x=(0, 8, 54, 1))
# PC Engine
spel("Stenåldersbas", "Bonk's Adventure", PCE, 1, (W(4), 40, 0, 10), s=30, r=8, oct=-1, lev=119, step=1, x=(12,))
spel("Typlead", "R-Type", PCE, 1, (W(5), 84, 14, 0), s=94, r=18, vib=14, lfo=58, ring=16, lev=103, step=1, x=(46,))
spel("Soldatlead", "Soldier Blade", PCE, 2, (W(1), 86, 0, 8), s=96, r=18, vib=11, lfo=60, gl=10, lev=103, step=1, x=(64,))
spel("Bombpling", "Bomberman '94", PCE, 1, (W(3), 34, 0, 0), s=10, r=20, lev=113, step=1, x=(18,))
spel("Blixtbas", "Blazing Lazers", PCE, 2, (W(0), 42, 26, 22), s=40, r=8, oct=-1, lev=113, step=1, drv=12, x=(22,))

# Två ljud får inte bara skilja på de fyra vreden: då vet sidan inte vilket som är valt
seen = {}
for q in L:
    b = bytearray(q); k = lambda: bytes(b[16:18] + b[22:])
    while k() in seen: b[16 + 21] -= 1
    seen[k()] = 1; L[L.index(q)] = bytes(b)
import json, re
t = open('template.html', encoding='utf8').read(); js = 'const GAMES = ' + json.dumps(G, ensure_ascii=False, separators=(',', ':')) + ';   // skrivs av gen_presets.py'
t = re.sub(r'const GAMES = .*', lambda m: js, t) if 'const GAMES = ' in t else t.replace('let presetList = [];', js + '\nlet presetList = [];')
open('template.html', 'w', encoding='utf8').write(t); print(len(G), 'spelljud,', len({g[0] for g in G.values()}), 'spel')
p = 'data/presets.bin'; old = open(p, 'rb').read()[:163 * 48]
names = {old[i:i + 15].split(b'\0')[0] for i in range(0, len(old), 48)}
for x in L: assert x[:15].split(b'\0')[0] not in names, x[:15]; names.add(x[:15].split(b'\0')[0])
open(p, 'wb').write(old + b''.join(L)); print(len(L), 'nya ljud')
