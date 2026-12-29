# Release runtime DLLs

This document lists the DLLs that must ship next to `game.exe` in `dist/` so
the Release build runs on a machine without MSYS2 installed.

The list is **derived automatically**, not hand-maintained: `pack_release.py`
runs `ldd dist/game.exe` under the MSYS2 **MINGW64** shell, filters every
dependency that lives in `/mingw64/bin`, and copies it into `dist/`. The same
script writes `dist/dlls_manifest.txt` with the exact list produced by that run.

## Method

```bash
# Equivalent to what pack_release.py does (shell MSYS2 MINGW64):
ldd /c/.../dist/game.exe
```

- **Direct dependencies** = DLLs listed in the executable's own import table
  (SDL2, SDL2_image, SDL2_mixer, SDL2_ttf, libpython3.14).
- **Transitive dependencies** = DLLs those dependents themselves need
  (image/audio/font codec chains).
- **System DLLs** (`C:\Windows\System32\*`, e.g. `KERNEL32`, `USER32`,
  `GDI32`, `DWrite`, `USP10`, `WINMM`, `ole32`) are **not** copied: every
  Windows installation provides them.

## Direct dependencies (bundled by the engine build)

| DLL | Source |
|---|---|
| `SDL2.dll` | SDL2 (window/input/GL) |
| `SDL2_image.dll` | SDL2_image (PNG/JPG/AVIF/… loading) |
| `SDL2_mixer.dll` | SDL2_mixer (audio decoding) |
| `SDL2_ttf.dll` | SDL2_ttf (TrueType font rendering) |
| `libpython3.14.dll` | Embedded Python runtime |

## MinGW runtime (must be present in `dist/`)

| DLL |
|---|
| `libgcc_s_seh-1.dll` |
| `libstdc++-6.dll` |
| `libwinpthread-1.dll` |

## Transitive dependencies (pulled by the SDL2_* / audio / image codecs)

Image: `libpng16-16.dll`, `zlib1.dll`, `libjpeg-8.dll`, `libtiff-6.dll`,
`libwebp-7.dll`, `libwebpdemux-2.dll`, `libavif-16.dll`, `libjxl.dll`,
`libjxl_cms.dll`, `libsharpyuv-0.dll`, `libyuv.dll`, `libhwy.dll`,
`libaom.dll`, `libdav1d-7.dll`, `librav1e.dll`, `libSvtAv1Enc-4.dll`,
`libjbig-0.dll`, `libdeflate.dll`, `libLerc.dll`, `liblzma-5.dll`,
`libzstd.dll`, `libz-1.dll`, `libbz2-1.dll`, `libbrotlicommon.dll`,
`libbrotlidec.dll`, `libbrotlienc.dll`, `liblcms2-2.dll`.

Font: `libfreetype-6.dll`, `libharfbuzz-0.dll`, `libgraphite2.dll`,
`libglib-2.0-0.dll`, `libpcre2-8-0.dll`, `libiconv-2.dll`, `libintl-8.dll`.

Audio: `libfluidsynth-3.dll`, `libsndfile-1.dll`, `libogg-0.dll`,
`libvorbis-0.dll`, `libvorbisenc-2.dll`, `libvorbisfile-3.dll`,
`libopus-0.dll`, `libopusfile-0.dll`, `libFLAC.dll`, `libmpg123-0.dll`,
`libwavpack-1.dll`, `libxmp.dll`, `libgme.dll`, `libmp3lame-0.dll`,
`libportaudio.dll`, `libgomp-1.dll`, `SDL3.dll`.

Misc: `libreadline8.dll`, `libtermcap-0.dll`.

> The authoritative, generated list is always `dist/dlls_manifest.txt`, produced
> by `pack_release.py` for the current build. The sections above are a summary
> for reference.



--- 

### How to run:

```powershell
py main.py --build --release
```
---