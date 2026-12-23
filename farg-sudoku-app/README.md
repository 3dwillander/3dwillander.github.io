# Färg-sudoku

Spelet ligger i `../farg-sudoku` (ren HTML/JS, inget byggsteg). Den här mappen gör en Android- och iPhone-app av samma filer med Capacitor.

- **Webbapp:** `https://3dwillander.github.io/farg-sudoku/` när grenen är sammanslagen med `main`. Höj `V` i `sw.js` när du ändrar något, annars ser spelarna den gamla versionen.
- **Android-testfil:** byggs av GitHub Actions (`Färg-sudoku appar`) och ligger som `farg-sudoku-apk` på körningen.

Bygg själv (Node 24+, Android Studio eller Xcode):

    npm install
    npx cap add android     # eller ios (kräver Mac)
    npx capacitor-assets generate --android   # eller --ios
    npx cap open android    # eller ios

## Innan butikerna
- App-id är `se.willander3d.fargsudoku`. Det går inte att byta efter första publiceringen.
- Butiksversionen måste signeras med din egen nyckel. Lägg aldrig nyckeln i repot.
- Spelet samlar inte in någon data. Allt sparas i telefonen.

## Nivåer
`farg-sudoku/levels.js` har 1800 genererade nivåer och bokens 300. Generatorn: `g++ -O3 tools/generator.cpp -o gen && ./gen <frö> <antal per grad>`.
Raderna är: grad, poäng, ledtrådar, pussel, facit.
