# Release runtime DLLs

This document lists the DLLs that must ship next to `aurora.exe` in `dist/` so
the Release build runs on a machine without MSYS2 or Python installed.

The list is **derived automatically**, not hand-maintained: `pack_release.py`
runs `ldd dist/aurora.exe` under a non-login MSYS2 shell (`--noprofile --norc`
with an explicit `PATH` of `mingw64` + `ucrt64` + `/usr/bin`), copies every
non-system dependency into `dist/`, and writes `dist/dlls_manifest.txt` with the
exact list produced by that run. `pack()` is a **sync** operation: it first
removes the DLLs from the previous build so no stale file lingers, and it fails
hard if any dependency is unresolved or cannot be copied.

## Method

```bash
# Equivalent to what pack_release.py does (MSYS2 shell, non-login):
PATH=/mingw64/bin:/ucrt64/bin:/usr/bin:$PATH ldd /c/.../dist/aurora.exe
```

- **Direct dependencies** = DLLs listed in the executable's own import table
  (SDL2, SDL2_image, SDL2_mixer, SDL2_ttf, libpython3.14).
- **Transitive dependencies** = DLLs those dependents themselves need
  (image/audio/font codec chains).
- **System DLLs** (`C:\Windows\System32\*`, e.g. `KERNEL32`, `USER32`,
  `GDI32`, `DWrite`, `USP10`, `WINMM`, `ole32`) are **not** copied: every
  Windows installation provides them.

## Portability verification

After packing, `main.py` runs `verify_portable()` (Release only) and aborts if
`dist/` is missing any of the mandatory files (`aurora.exe`, the four SDL2 DLLs,
`libpython3.14.dll`) or the bundled Python stdlib
(`dist/python/lib/python3.14/os.py`). This is a cheap file-existence check; the
real proof is running `dist/aurora.exe` on a clean Windows VM.

---

### How to run:

```powershell
py main.py --build --release
```