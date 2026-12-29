# Chipstationens motor

Ljudmotorn för Chipstation, samma kod som ska köras i Teensy 4.1 och i webbläsaren.

- `model.h` – projektets layout (låst, nytt läggs bara till i slutet)
- `voice.cpp` – en röst per spår, tolv chip
- `station.cpp` – sequencer, mixer, effekter, performance, spakar, sidokedja, limiter, hallar
- `wasm.cpp` – funktionerna som webbsidan anropar
- `template.html` – webbsidan, `%%WASM%%` byts mot motorn
- `data/` – förinställda ljud, mallar och samplingar
- `build.sh` – bygger `../index.html`
