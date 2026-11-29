# WolfDec


A Simple Wolf RPG File Decrypter capable of decrypting all current version of *.wolf* files, independent of the systems local setting, i.e., it works without the need to change the system location to Japanese.

The decryption is done using a slightly modified version of
[DxLib](http://dxlib.o.oo7.jp/index.html).

----------

### Usage (Windows) ###
Just drag and drop one or more *.wolf* file[s] onto the executable to extract them.


### Linux ###
A native version with a graphical interface. No Wine and no Japanese locale needed.

**Requirements:** a C++17 compiler, CMake 3.21 or newer, and Qt 6.5 or newer with its SVG plugin.

| Distribution | Packages |
|---|---|
| Arch, CachyOS | `base-devel cmake qt6-base qt6-svg` |
| Debian, Ubuntu | `build-essential cmake qt6-base-dev qt6-svg-plugins` |
| Fedora | `gcc-c++ cmake qt6-qtbase-devel qt6-qtsvg` |

**Install** (builds the program and adds it to your application menu, under `~/.local`):

    ./install.sh

**Use:** open WolfDec, drop `.wolf` files or a whole game folder onto the window, and press *Extract*.
Each archive is extracted into a folder of the same name next to it, or into a folder you choose.
The game version is detected automatically. `.wolf` files can also be opened with WolfDec from your file manager.

To build without installing:

    cmake -S . -B build
    cmake --build build
    ./build/wolfdec

Differences from the Windows version:

- Also extracts archives that use Wolf RPG's "ChaCha2 v1" encryption, detected from the archive header. The
  anti-unpacking text that newer editors put in front of some data files is removed. This part is ported from
  [UberWolf](https://github.com/Sinflower/UberWolf) (MIT License, see `src/linux/crypto/LICENSE.UberWolf`).
  Wolf Pro and UberWolf's other newer schemes are not supported.
- File names are converted from Shift-JIS (or UTF-8, if the archive says so) to UTF-8, including half-width katakana.
- v2.281 and newer archives with an uncompressed header extract correctly (the Windows version fails on them).
- A failed attempt leaves no partial files behind, and replacing existing files is confirmed first.
- Archives containing file names that point outside the output folder are rejected.
- Windows file attributes and creation times are not copied.

# NOTICE:
**For new games and Wolf Pro support please use the new application [UberWolf](https://github.com/Sinflower/UberWolf)**
