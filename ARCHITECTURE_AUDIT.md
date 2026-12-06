# POWSCRATE OS — Architecture Audit

**Date:** 2026-12-06  
**Scope:** Repository inspection only (no working source files modified).  
**Method:** Direct inspection of source, build scripts, tests, docs, and config. Claims are marked **Verified** (seen in code/scripts) or **Observed limitation / risk**.

## 1. Executive Summary

Powscrate OS is a functional experimental Linux live prototype with a custom native framebuffer desktop shell written in C (`desktop/powscrate-desktop.c`, ~2123 lines) plus small header modules (`fb.h`, `editor.h`, `monitor.h`, `cursor.h`). It boots via GRUB + Linux kernel (`v6.12` target) + BusyBox initramfs, launches `/usr/bin/powscrate-desktop` on `/dev/fb0`, and falls back to a recovery shell loop if the desktop/framebuffer is unavailable.

**Verified strengths**
- Real boot chain scripts and artifacts paths: kernel build (`os/build-kernel.sh`), initramfs (`os/build-image.sh`), ISO (`os/build-iso.sh`), live pipeline (`Makefile`).
- Real native apps/features in one binary: window manager basics, taskbar/start/widgets/context menus/dialogs, PTY terminal, filesystem browser, text editor with file save/load, settings persistence, `/proc` monitor, about panel.
- Real validation present: `make test` (ASan/UBSan presentation/behavior test), `tools/check-image.py` structural initramfs checks, `tools/boot-test.py` QEMU boot marker + screenshot.

**Main constraints (verified)**
- Monolithic architecture: UI, input, app logic, state, rendering, dialogs, and some system actions are all in `desktop/powscrate-desktop.c`.
- No process isolation for apps (all built-in “apps” are internal modes in one desktop process).
- No network stack/userspace network UI, no installer, no package manager, no audio, no multi-user/security model.
- Terminal is PTY-backed but not a full VT emulator; editor is simple (no selection model).
- Persistence is opportunistic mount of an existing `POWSCRATE_DATA` ext2 volume; no installer/partitioning.

## 2. Repository Structure (Verified)

```text
.
├── Makefile                         # top-level build/test/image/iso/live targets
├── Dockerfile                       # build environment (not runtime OS)
├── README.md                        # project status/claims
├── docs/
│   ├── MILESTONE-2.md
│   ├── MILESTONE-3.md
│   └── VIRTUALBOX.md
├── desktop/
│   ├── Makefile                     # builds powscrate-desktop, generates font-data.h
│   ├── powscrate-desktop.c          # main desktop shell + apps + input + render loop
│   ├── fb.h                         # framebuffer primitives, clipping, blend, text rasterization
│   ├── editor.h                     # text buffer/file load/save/undo primitives
│   ├── monitor.h                    # /proc sampling (CPU/mem/uptime/process list)
│   ├── cursor.h                     # cursor bitmap/mask and cursor_paint()
│   ├── font8x8_basic.h              # legacy bitmap font data (present)
│   ├── font-data.h                  # generated embedded TTF data (build artifact/source-gen)
│   ├── fonts/AtkinsonHyperlegible-Regular.ttf
│   ├── vendor/stb_truetype.h        # embedded font rasterizer
│   └── THIRD_PARTY.md
├── os/
│   ├── build-image.sh               # static desktop build + initramfs assembly
│   ├── build-iso.sh                 # GRUB ISO build + grub.cfg + splash generation
│   ├── build-kernel.sh              # Linux v6.12 tinyconfig + merge + checks
│   ├── kernel.config                # kernel feature fragment
│   ├── rootfs/
│   │   ├── init                     # PID 1 init script
│   │   └── etc/{group,passwd}
│   ├── linux/                       # kernel source tree (present in workspace)
│   ├── bzImage                      # built kernel artifact (present)
│   ├── initramfs.cpio.gz            # built initramfs artifact (present)
│   └── powscrate-os.iso             # built ISO artifact (present)
├── tests/
│   └── test-presentation.c          # ASan/UBSan native behavior/presentation tests
├── tools/
│   ├── check-image.py               # initramfs structural validation
│   ├── boot-test.py                 # QEMU boot marker + QMP screenshot
│   ├── make-boot-splash.py          # generates GRUB splash PNG
│   ├── embed-font.py                # embeds TTF into font-data.h (referenced by Makefile)
│   ├── ppm2png.py / create-data-disk.sh / run-qemu.sh (present)
└── web/                             # browser preview (separate from native OS)
```

## 3. Build & Boot Chain (Verified)

### 3.1 Top-level commands (`Makefile`)
- `make desktop` -> builds native desktop.
- `make demo` -> runs desktop in demo capture mode and converts PPM.
- `make kernel` -> `os/build-kernel.sh`.
- `make image` -> `os/build-image.sh`.
- `make iso` -> `os/build-iso.sh`.
- `make test` -> compiles `tests/test-presentation.c` with `-fsanitize=address,undefined` and runs it.
- `make check` -> `tools/check-image.py`.
- `make boot-test` -> `tools/boot-test.py`.
- `make live` -> sequential `test`, `image`, `check`, `iso`, then sha256.

### 3.2 Kernel build (`os/build-kernel.sh`)
- Requires `gcc make flex bison bc git`.
- Clones Linux `v6.12` (depth 1) if missing; requires exact tag `v6.12`.
- Uses `tinyconfig` then merges `../kernel.config`; runs `olddefconfig`.
- Fails if required options are missing (`64BIT`, `BINFMT_ELF`, `BINFMT_SCRIPT`, `BLK_DEV_INITRD`, `RD_GZIP`, `DEVTMPFS`, `TTY`, `UNIX98_PTYS`, `INPUT_EVDEV`, `KEYBOARD_ATKBD`, `MOUSE_PS2`, `DRM_BOCHS`, `DRM_FBDEV_EMULATION`, `EXT2_FS`, `SCSI`, `BLK_DEV_SD`, `SATA_AHCI`).
- Builds `bzImage`.

### 3.3 Initramfs build (`os/build-image.sh`)
- Rebuilds desktop statically: `make -B -C ../desktop CFLAGS="-O2 -Wall -static"`.
- Assembles `rootfs-build` with `/usr/bin/powscrate-desktop`, `/etc`, `/init`.
- Requires BusyBox and rejects dynamic BusyBox (`readelf -l` checks for INTERP).
- Creates required applet symlinks (sh, ls, cp, mount, ps, reboot, etc.).
- Packs `cpio -H newc | gzip -9` to `os/initramfs.cpio.gz`.

### 3.4 ISO build (`os/build-iso.sh`)
- Requires `grub-mkrescue`, `xorriso`, existing `bzImage` and `initramfs.cpio.gz`.
- Generates GRUB splash via `python3 ../tools/make-boot-splash.py`.
- Writes `grub.cfg` with gfxterm + PNG background and 4 menu entries (recommended 1024x768, compact 800x600, large 1280x720, safe debug).
- Produces `os/powscrate-os.iso`.

### 3.5 Init/runtime (`os/rootfs/init`)
- PID 1 shell script; mounts `/proc`, `/sys`, devtmpfs, devpts; sets hostname.
- Scans `/dev/sd?` `/dev/vd?` for exact `LABEL="POWSCRATE_DATA"`; mounts ext2 read/write with `nosuid,nodev` to `/data`; sets `HOME=/data/home` and `POWSCRATE_PERSISTENT=1`.
- Creates default docs in `$HOME/Documents`.
- Waits for `/dev/fb0` (up to ~5s), then loops forever: launch desktop if available, else recovery shell; after exit, drops to `setsid sh -l -i`.

## 4. Desktop Runtime Architecture (Verified)

## 4.1 High-level model
- Single-process, single-binary desktop shell (`powscrate-desktop.c`).
- Immediate-mode style rendering to an in-memory framebuffer (`FB`) each frame; optional present-to-video framebuffer (`VIDEO`) with dirty-line memcpy optimization (`present_frame` compares line buffers against `last_frame`).
- Main loop polls mouse/keyboard, handles events, animates, polls PTY terminals, renders when needed or once per second.

## 4.2 Core modules/APIs

### `fb.h` (graphics/platform primitive layer)
- Types: `fb_t`, `fb_clip_t`.
- Responsibilities: framebuffer open/map/close (`fb_open`/`fb_close`), RAM capture mode, clipping stack (`fb_clip_save/intersect/restore`), pixel put/get, primitives (rect/rrect/circle/line/gradient/blob), alpha blending, UTF-8 decode, TrueType glyph raster/cache (`stb_truetype` + embedded font), text measurement/drawing (`fb_text*`), PPM dump.
- Design property: primitives draw into memory buffer; no direct hardware drawing API beyond mapped framebuffer memory.

### `cursor.h`
- Static cursor mask/bitmap and `cursor_paint()`; exposes `cursor_pixels()` for tests.

### `editor.h`
- `editor_t` document model (fixed 64 KiB text buffer, undo snapshot, path/message/state, file stat snapshot).
- Functions for UTF-8-aware movement/editing, load/save with safety checks (regular file, size limit, binary/NUL rejection, symlink/conflict protection on save path, atomic temp+fsync+rename).

### `monitor.h`
- `monitor_t` / `process_row_t`; samples `/proc/stat`, `/proc/meminfo`, `/proc/uptime`, `/proc/[pid]/comm|statm` once per second max.
- Keeps top RSS processes (bounded array 256).

### `powscrate-desktop.c` (monolith)
- Global state: theme/settings, framebuffer surfaces, input state, window array, dialogs, clipboard, context menu.
- App model: enum `APP_TERM/FILES/SETTINGS/ABOUT/EDITOR/MONITOR`; per-window `void *st` allocated by app type.
- Window manager: open/close/focus/z-order, drag move, resize grip, maximize/minimize/restore, titlebar controls.
- UI systems: wallpaper, boot splash, taskbar, start menu, widgets panel, context menus, confirm/prompt dialogs.
- Input: evdev mouse + PS/2 `/dev/input/mice` fallback; evdev keyboard; custom keymap handling (US/AZERTY), shortcuts.
- Apps: PTY terminal, file browser, settings, about, notes editor, system monitor.

## 4.3 Rendering architecture
- `render()` clears/draws wallpaper, windows in z-order, taskbar, start/widgets overlays, dialogs, cursor, then `present_frame()`.
- `present_frame()` copies only changed lines to `VIDEO` (line memcmp) for 32bpp; fallback per-pixel for non-32bpp path.
- Clipping is used for window content (`fb_clip_intersect`/restore) to prevent overdraw outside window bounds.
- Boot splash has its own draw+present loop (`draw_boot_splash()`), blocking for ~1.8s total.

## 4.4 Event/input architecture
- Polling loop (`usleep(16000)`) reads input devices nonblocking.
- Mouse: evdev relative + wheel + buttons (`mouse_poll`) and PS/2 packet parser (`mice_poll`); right-click mapped to context menu.
- Keyboard: evdev key events (`kbd_poll`) -> `key_handle()` with global shortcuts, dialog handling, app-specific dispatch.
- Mouse click dispatch (`mouse_event`) handles dialogs, start/widgets/taskbar, desktop icons, window controls/resize/move/content clicks.
- No centralized event bus; handlers mutate global state directly.

## 4.5 Memory management
- Mostly static globals and fixed-size buffers.
- Heap allocations: wallpaper (`wall`), per-window app state (`calloc`), terminal/editor/monitor structs, framebuffer backing buffer and last-frame diff buffer.
- Fixed limits: `MAX_WIN=16`, files list 300 entries, terminal raw 64 KiB / 600 lines, editor 64 KiB, monitor 256 processes.
- Window close frees `w->st` and clears window slot; terminal child is SIGTERM'd and master fd closed.

## 4.6 Filesystem interactions
- Settings: `~/.config/powscrate.conf` (`POWSCRATE1 ...`) load/save with temp+fsync+rename.
- Files app: `opendir/readdir/stat`, create file/dir, rename, unlink/rmdir, basic file copy (`fread/fwrite`), open `.txt` in Notes.
- Editor: real file load/save with safety checks.
- Monitor: `/proc` reads only.
- No VFS abstraction layer; direct libc/syscall usage in app logic.

## 4.7 App/desktop coupling
- Tight coupling by design: app rendering/input/storage logic lives in same file and switches on `app` enum.
- Shared `win_t` has generic fields plus app-specific `void *st`.
- No plugin ABI, no external app manifest/registration, no IPC.

## 5. Tests & Validation (Verified)

### 5.1 Native test (`tests/test-presentation.c`)
Compiles desktop with `#define main desktop_entrypoint` and validates:
- offscreen rendering does not touch video buffer until `present_frame()`
- dirty-line present optimization and padding preservation for 16/24/32bpp paths
- UTF-8/accent rendering coverage, proportional width, glyph existence
- rounded-rect alpha blend behavior (no double-blend regression case)
- clipping intersection restore behavior
- settings save/load and corrupted-config rejection
- PTY spawn/output capture/resize parsing behavior
- small-window clipping regression (no paint outside content)
- mouse input scaling/wheel/button behavior (synthetic evdev pipe)
- editor UTF-8/edit/undo/save/load/binary+symlink refusal/conflict guard
- file creation/open flow and monitor sampling/ordering behavior (test file contains these later sections; file is 236 lines)

### 5.2 Image validation (`tools/check-image.py`)
- Parses initramfs cpio newc structure without extraction.
- Verifies `init`, `bin/busybox`, `usr/bin/powscrate-desktop` exist, executable, ELF64, no dynamic INTERP.
- Verifies init starts with shebang and contains recovery loop marker.
- Verifies selected BusyBox applet symlinks.

### 5.3 Boot test (`tools/boot-test.py`)
- Boots QEMU (direct kernel/initrd or ISO mode) with serial+QMP.
- Waits for serial marker `POWSCRATE: desktop ready` (after desktop first render).
- Captures screenshot via QMP `screendump`.
- Explicitly notes this is not a hardware benchmark and does not validate input/apps.

### 5.4 CI (`.github/workflows/build-os.yml`, present)
- Workflow exists (installs deps/build/tests/artifacts per README). Not executed from this audit session.

## 6. Documentation vs Implementation (Verified/Drift Notes)

- README/MILESTONE docs generally match major implemented features (PTY terminal, files, notes, monitor, settings persistence, GRUB menu, boot test/check-image).
- Docs correctly state prototype limits (no install, no network/browser/package manager, no security hardening for daily use).
- Some historical docs still mention older visual details (e.g. "bordered windows" in places / older cursor wording) while code has evolved (borderless windows, simple arrow cursor). This is documentation drift, not a runtime failure.
- `web/` preview is explicitly separate from native OS (README states this).

## 7. Key Technical Risks / Limitations (Observed)

- **Monolith coupling:** high change risk; feature additions increase regression surface in one file.
- **No app isolation/crash containment:** a bug in one app path can crash whole shell.
- **Input/render busy loop:** fixed 16ms sleep + polling; no explicit frame budget instrumentation.
- **Fixed-size buffers:** truncation/limits (editor 64K, terminal buffers, path buffers) are safe-ish but constrain UX.
- **No accessibility layer:** no screen reader/accessible tree/focus semantics beyond basic visual UI.
- **No networking stack integration:** major product gap for "real OS" use.
- **Limited security model:** root shell, no user separation, no permission prompts, no sandbox.
- **No update/recovery/installer story:** live prototype only.

## 8. Audit Conclusion

The codebase is a coherent **single-node framebuffer desktop prototype** with real, testable foundations (boot scripts, static image packaging, PTY terminal, file/editor persistence, /proc monitor, native tests). It is suitable for incremental product evolution if the next phase introduces internal modular boundaries (services, window/app abstractions, event/state separation) without replacing the working framebuffer shell.
