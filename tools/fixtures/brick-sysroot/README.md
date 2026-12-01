# The Brick launcher's sysroot, for builds on GitHub

`sysroot.tar.xz` is what `mk/cross.mk` links the Brick's launcher against: the
headers and libraries of SDL2 (with SDL_image and SDL_ttf), ALSA, SQLite and
zlib, arm64, as plastron's Buildroot builds them for the Brick. It is what
developers' machines build with, so `.github/workflows/brick-build.yml` builds
the same launcher, byte for byte, from the same source.

Nothing here ships. Each library keeps its own licence: SDL2 and zlib are
zlib-licensed, SQLite is public domain, alsa-lib is LGPL-2.1-or-later. Their
sources, with any patches Buildroot applies, are in plastron's source release
(https://github.com/ericreinsmidt/plastron). When the libraries the launcher
links change, rebuild this from the new sysroot:

```sh
tar -C <sysroot> -cJf tools/fixtures/brick-sysroot/sysroot.tar.xz .
```
