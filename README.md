# synthwave-3d

Une scène synthwave façon Commodore 64, refaite à partir d'une image vue en ligne. C'était un test de Claude Opus 5.6, qui a écrit le code.

![La version C64 dans VICE](platforms/c64/screenshot.png)

Les versions :

- `cpp-sdl/` : C++ et SDL3
- `web/` : three.js, un seul fichier
- `platforms/c64/` : assembleur 6502, pour un C64 PAL
- `platforms/pc286/` : assembleur 286, pour un PC sous DOS avec VGA et AdLib
- `platforms/atari-ste/` : assembleur 68000, pour un Atari 1040 STE

## Lancer

Les programmes C64, 286 et Atari sont déjà dans le dépôt, il faut seulement un émulateur. Toutes les commandes partent du dossier du dépôt :

```
git clone https://github.com/pszymkowiak/synthwave-3d
cd synthwave-3d
```

### macOS

Avec [Homebrew](https://brew.sh) :

```
brew install cmake sdl3 vice dosbox-x hatari
```

```
# C++
cmake -S cpp-sdl -B cpp-sdl/build && cmake --build cpp-sdl/build && ./cpp-sdl/build/synthwave
# Web
open web/index.html
# Commodore 64
x64sc -autostart platforms/c64/synthwave.prg
# PC 286
(cd platforms/pc286 && dosbox-x -conf dosbox-x.conf)
# Atari STE
hatari --machine ste --memsize 1 platforms/atari-ste/SYNTH.PRG
```

### Linux

SDL3 est dans Debian 13 et Ubuntu 25.04, ou plus récents. Les émulateurs viennent de [Flathub](https://flathub.org/setup), avec leurs ROM. Cloner le dépôt dans son dossier personnel, sinon ils ne voient pas les fichiers.

```
sudo apt install g++ cmake libsdl3-dev
flatpak install flathub net.sf.VICE com.dosbox_x.DOSBox-X org.tuxfamily.hatari
```

```
# C++
cmake -S cpp-sdl -B cpp-sdl/build && cmake --build cpp-sdl/build && ./cpp-sdl/build/synthwave
# Web
xdg-open web/index.html
# Commodore 64
flatpak run net.sf.VICE -autostart "$PWD/platforms/c64/synthwave.prg"
# PC 286
flatpak run com.dosbox_x.DOSBox-X -defaultdir "$PWD/platforms/pc286" -conf "$PWD/platforms/pc286/dosbox-x.conf"
# Atari STE
flatpak run --filesystem=home org.tuxfamily.hatari --machine ste --memsize 1 "$PWD/platforms/atari-ste/SYNTH.PRG"
```

### Windows

Dans PowerShell. Rouvrir la fenêtre après l'installation. Hatari n'est pas dans winget : prendre le zip Windows sur [hatari-emu.org](https://www.hatari-emu.org/download.html) et le décompresser dans `C:\hatari`.

```
winget install VICE-Team.VICE.GTK3
winget install joncampbell123.DOSBox-X
```

```
# Web
start web\index.html
# Commodore 64
x64sc -autostart platforms\c64\synthwave.prg
# PC 286
C:\DOSBox-X\dosbox-x.exe -defaultdir "$PWD\platforms\pc286" -conf "$PWD\platforms\pc286\dosbox-x.conf"
# Atari STE
C:\hatari\hatari.exe --machine ste --memsize 1 "$PWD\platforms\atari-ste\SYNTH.PRG"
```

Pour la version C++, installer [MSYS2](https://www.msys2.org), ouvrir le terminal « UCRT64 » et aller dans le dossier du dépôt :

```
pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,sdl3}
cmake -G Ninja -S cpp-sdl -B cpp-sdl/build && cmake --build cpp-sdl/build && ./cpp-sdl/build/synthwave
```

## Reconstruire les versions anciennes

`make -C platforms/c64` avec `ltk` et `64tass`, `make -C platforms/pc286` avec `ltk` et `nasm`, `make -C platforms/atari-ste` avec `ltk` et `vasm`.
