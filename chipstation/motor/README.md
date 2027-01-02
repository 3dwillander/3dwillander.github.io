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

## Arbetsminne för ljud

Varje spår minns hur man lämnade varje ljud (32 byte ljud + TrackExt 18-31) tills sidan stängs eller en annan låt öppnas. Samma sak ska göras på Teensyn: i RAM tills den stängs av. Se `SND` i template.html.

## Quantize

Räknas i tolftedels steg (Step.micro). Inspelning på rutnätet eller fritt, utifrån det man hör (ljudets fördröjning dras bort). Quantize i efterhand med styrka 25-100 %, rakt eller triol. `cs_rec_skip` hindrar att en nyss inspelad ton spelas dubbelt. På Teensyn är fördröjningen nästan noll och läget finns direkt i motorn.

## Inspelning vid mönstrets slut

Stanna, Lägg på, Ersätt eller Förläng (till 64 steg, tomma takter klipps). Se `RC` i template.html. `cs_anchor` låter ett spår få ny längd mitt i låten utan att hoppa. På lådan: SHIFT + REC byter läge.

## Rytm

Polyrytm (k slag jämnt över mönstret med Step.micro), polymeter (valfri längd 1-64) och 16 fyrstegsceller. Allt skrivs som vanliga steg, så motorn och formatet är oförändrade. Se `RY` i template.html.

## RYTM -> TON

`setRise`: 3-4 lager slag i heltalsförhållande (4:5:6 per takt) går från taktens fart till grundtonens frekvens, då är de ett rent stämt ackord. Följer tonart och skala. GlobalExt.rise*. På lådan: SHIFT + HOLD.

## Sex 6581

`sidModel` 3-8: filterkurvor från sex riktiga chip, avlästa ur en video av tubesockor (ungefärliga, 17 punkter). Resonansen är samma som vår 6581, den mättes inte.
