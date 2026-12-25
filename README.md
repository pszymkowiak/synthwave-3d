# synthwave-3d

Une scène synthwave façon Commodore 64, refaite à partir d'une image vue en ligne. C'était un test de Claude Opus 5.6, qui a écrit le code.

![La version C64 dans VICE](platforms/c64/screenshot.png)

Les versions, avec un dossier par machine ancienne dans `platforms/` :

- `cpp-sdl/` : C++ et SDL3. `cmake -S cpp-sdl -B cpp-sdl/build && cmake --build cpp-sdl/build`, puis `./cpp-sdl/build/synthwave`
- `web/` : three.js, un seul fichier. Ouvrir `web/index.html`
- `platforms/c64/` : assembleur 6502, pour un C64 PAL. `x64sc -autostart platforms/c64/synthwave.prg` dans VICE
- `platforms/pc286/` : assembleur 286, pour un PC sous DOS avec VGA et AdLib. `make -C platforms/pc286 run` avec DOSBox-X
- `platforms/atari-ste/` : assembleur 68000, pour un Atari 1040 STE. `make -C platforms/atari-ste run` avec Hatari

Pour reconstruire : `make -C platforms/c64` avec `ltk` et `64tass`, `make -C platforms/pc286` avec `ltk` et `nasm`, `make -C platforms/atari-ste` avec `ltk` et `vasm`.
