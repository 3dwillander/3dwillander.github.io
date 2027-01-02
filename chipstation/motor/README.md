# Chipstationens motor

Ljudmotorn för Chipstation, samma kod som ska köras i Teensy 4.1 och i webbläsaren.

- `model.h` – projektets layout (låst, nytt läggs bara till i slutet)
- `voice.cpp` – en röst per spår, tolv chip
- `station.cpp` – sequencer, mixer, effekter, performance, spakar, sidokedja, limiter, hallar
- `wasm.cpp` – funktionerna som webbsidan anropar
- `template.html` – webbsidan, `%%WASM%%` byts mot motorn
- `data/` – förinställda ljud, mallar och samplingar
- `build.sh` – bygger `../index.html`

## Nya chip (v5)
OPL3, SNES och PC Engine ligger sist i `Chip`, så äldre projekt låter som förut.
`gen_snes.py` syntar SNES-instrumenten och kodar dem som BRR (kräver numpy, körs bara när ljuden görs om).
`gen_presets.py` lägger de nya chippens färdiga ljud efter de 163 första.

## Spelljud

Kategorin "Spel" skrivs av `gen_presets.py` (72 ljud i stil med kända spel). Inga samplingar eller melodier från spelen. `GAMES` i template.html har spelets namn och chippets äkta läge för varje ljud.
