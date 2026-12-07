# Building Lullaby

CMake is the supported build system. The CI (`.github/workflows/lullaby-ci.yml`)
runs exactly these steps, so it is the reference when this page is out of date.

## Linux (Ubuntu 24.04)

```sh
./1-setup-linux-native.sh          # installs the dependencies (asks for sudo)
./2-build-cmake.sh                 # builds into cmake-build/ and runs the tests
```

Package (needs `ffmpeg` installed):

```sh
cmake -S . -B build -GNinja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
packaging/linux/build-appimage.sh build Lullaby-linux-x86_64.AppImage
```

The AppImage runs on desktop distributions with a glibc at least as new as Ubuntu
24.04's. It relies on libraries every desktop has (OpenGL, fontconfig, FreeType,
HarfBuzz, FriBidi, ALSA, libusb, shared-mime-info).

## Windows (MSYS2, UCRT64 shell)

```sh
./1-setup-windows-msys2.sh         # also compiles libxml++ 2.6, once
./2-build-cmake.sh
```

Installer (needs `mingw-w64-ucrt-x86_64-nsis`), from the build folder:

```sh
cpack -G NSIS -D CPACK_PRE_BUILD_SCRIPTS="$(cygpath -m ../packaging/windows/collect-deps.cmake)"
```

## macOS (Apple Silicon, Homebrew)

```sh
./1-setup-osx-brew.sh
./2-build-cmake.sh
packaging/macos/build-dmg.sh cmake-build Lullaby-macos-arm64.dmg
```

The .dmg requires macOS 15 or newer and is **not signed**. After copying the app
to Applications, the first launch is blocked: open System Settings > Privacy &
Security and choose "Open Anyway". If macOS says the app is damaged, run
`xattr -dr com.apple.quarantine /Applications/Lullaby.app`.

## Plugins

The studio runs plugins with the Python 3 installed on the machine; the packages
do not bundle Python yet. How to write one: [plugins/README.md](../plugins/README.md).

## Bringing in upstream changes

`scripts/sync-upstream.sh` merges synfig/synfig into a branch and opens a pull
request. Merge that PR with a merge commit, never squash or rebase.
