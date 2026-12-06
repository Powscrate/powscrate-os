# POWSCRATE OS — Feature Gap Analysis

**Date:** 2026-12-06  
**Baseline:** Current verified implementation (see `ARCHITECTURE_AUDIT.md`).  
**Rule:** Distinguishes **Verified** current behavior from **Gap/Proposed** evolution.

## 1. Baseline (Verified)

Powscrate OS currently provides:
- Bootable Linux live prototype (GRUB + kernel + BusyBox initramfs) with recovery shell fallback.
- Native framebuffer desktop shell (single process) with wallpaper/taskbar/start/widgets/context menus/dialogs.
- Basic window manager: move, resize grip, minimize/maximize/close, focus, z-order, Alt+Tab.
- Built-in apps: PTY Terminal, Files, Notes, Settings, System monitor, About.
- Basic persistence: optional mount of pre-labeled `POWSCRATE_DATA` ext2 volume; settings/config and documents in `$HOME`.
- Native tests/checks: ASan/UBSan presentation/behavior tests, initramfs structural check, QEMU boot marker+screenshot test.

## 2. Gap Matrix (Modern Desktop OS Comparison)

| Area | Current (Verified) | Gap | Severity | Change Size |
|---|---|---|---|---|
| Boot/install | Live ISO only; no installer; manual external data disk flow | Installer, disk partitioning, update/rollback-safe install, first-run setup | High | Major |
| User/session | Single root-oriented environment; no login/session manager UI | User accounts, login/lock screen, sessions, fast user switch | High | Major |
| Networking | No network stack integration in UI; ISO build/boot scripts default to `-nic none` tests | Ethernet/Wi-Fi, DHCP/DNS, network status, captive portal hooks, VPN basics | High | Major |
| Storage UX | Files app basic; persistence only if labeled disk exists | Volume mount manager, automount USB, disk manager, trash, permissions UI | High | Medium/Major |
| File manager | List/grid, rename/copy/paste/delete/properties status, basic open | Multi-select, drag/drop, search, tabs, previews, archive support, progress dialogs | High | Medium |
| App platform | Built-in apps hardcoded in one binary | App packaging/install/update, app metadata, sandboxed process model, SDK | Critical | Major |
| Window manager | Basic move/resize/min/max/z-order; no tiling/snapping/workspaces | Snap zones, tiling, animations policy, multi-monitor placement, workspace manager | Medium | Medium/Major |
| Desktop shell | Taskbar/start/widgets/context menus exist but static feature set | Notification center, quick settings, global search/command palette, tray services | High | Medium |
| Terminal | PTY + shell, scrollback, key forwarding, basic color cues | Full VT/xterm compatibility, selection/copy mouse, tabs/profiles, Unicode width/render fidelity | Medium | Medium |
| Text editor (Notes) | Open/save/undo(1)/basic clipboard | Selection, find/replace, tabs, line numbers toggle, autosave/recovery, syntax/plaintext helpers | Medium | Medium |
| Settings | Theme/accent/wallpaper/anim/pointer speed/keyboard only | Full settings center (display, network, sound, users, power, storage, privacy, updates) | High | Medium/Major |
| System monitor | Read-only `/proc` CPU/RAM/uptime/process list | Process actions (policy-gated), history graphs, services, disks, temps, GPU | Medium | Medium |
| Accessibility | Basic UI only; no a11y infrastructure | Screen reader hooks, focus navigation, high-contrast themes, scaling, text size, captions | High | Major |
| Localization | Mostly French UI strings hardcoded | i18n/l10n framework, locale selection, RTL support, translations | Medium | Medium |
| Security | No sandbox, no permission model, no update trust chain | Capability/permission model, signed updates, service isolation, secure defaults | Critical | Major |
| Reliability | No crash reporting/recovery sessions | App/shell restart isolation, crash logs, state restore, watchdogs | High | Medium/Major |
| Performance observability | No frame/input metrics | Instrumentation, frame-time budget, memory profiling, boot-time metrics | Medium | Medium |
| Graphics backend | Linux framebuffer only (`/dev/fb0`) | DRM/KMS backend, vsync, multi-display, GPU acceleration options | High | Major |
| Input | Mouse/keyboard (evdev+PS/2), basic wheel/click | Touchpad gestures, IME, compose/dead keys/AltGr, hotplug UX, gamepad optional | Medium | Major |
| Audio | No audio stack/UI | ALSA/PipeWire integration, volume/mute devices, media keys routing | High | Major |
| Power/battery | Shutdown/reboot actions only | Battery/AC state, suspend/resume, power profiles, lid/display policies | Medium | Major |

## 3. Incomplete Features (Verified)

### 3.1 File Manager
- **Implemented:** list/grid view, navigate, open `.txt`, create file/folder, rename, delete (with confirmation), copy/paste files, properties in status line, refresh.
- **Incomplete:** no directory copy/move, no multi-select, no drag/drop, no trash, no progress/error UI for large operations, no free-space/size column sorting, no keyboard type-ahead search, no file permissions/ownership UI.

### 3.2 Terminal
- **Implemented:** PTY shell, resize/winsize, scrollback, arrows/home/end/delete/page keys, Ctrl char forwarding, Ctrl+Shift+C/V helpers, basic output styling.
- **Incomplete:** not full VT100/xterm (cursor addressing/screen modes/alt buffer incomplete), no mouse selection, no copy-on-select, no tabs, no profile/config UI, no Unicode width/grapheme handling.

### 3.3 Notes
- **Implemented:** real file open/save/undo (single snapshot), cursor movement, UTF-8-aware prev/next/delete, dirty guard on close/power.
- **Incomplete:** no text selection range, clipboard copies whole buffer only, no search/replace, no autosave/recovery swap, no large-file strategy, no multi-document UI.

### 3.4 Settings
- **Implemented:** theme/accent/wallpaper/animation/pointer speed/keyboard layout; persisted to config.
- **Incomplete:** no display/network/sound/power/users/privacy/time/storage sections; no apply/cancel model for risky settings; no validation/diagnostics beyond save error.

### 3.5 Window/Desktop Shell
- **Implemented:** borderless windows, drag/resize/max/min/close, right-click menus, dialogs, taskbar/start/widgets.
- **Incomplete:** no snap/layout assist, no workspace/virtual desktops, no window thumbnails/alt-tab previews, no notification tray/service area, no quick settings panel.

### 3.6 Boot/Persistence
- **Implemented:** GRUB menu/splash, init script mounts labeled ext2 data disk, recovery shell loop.
- **Incomplete:** no boot splash progress tied to real service readiness, no filesystem repair UX, no encryption, no A/B update, no installer.

## 4. Architectural Limitations

1. **Monolithic binary (`desktop/powscrate-desktop.c`)**: rendering, input, state, business logic, app UIs, and system actions are coupled.
2. **Global mutable state**: makes isolation/testing of features difficult and increases regressions.
3. **No event bus / message schema**: all interactions are direct function calls and shared globals.
4. **No window/app abstraction**: app behavior is switch-based; adding apps scales code complexity linearly in the same file.
5. **No service layer**: storage, power, settings, notifications, devices have no daemon/service boundary.
6. **No process model for apps**: no crash isolation, no per-app permissions, no IPC.
7. **Framebuffer-only present path**: no DRM/KMS plane/output abstraction, no multi-monitor model.
8. **Fixed-capacity data structures**: safe bounds but rigid limits (windows/files/lines/processes/text size).

## 5. Security Weaknesses (Current Prototype)

- Runs as minimal live system with recovery root shell path; no user account separation model.
- No sandboxing for apps/commands launched from terminal.
- No permission model for filesystem/network/device access (network not implemented, but architecture has no hooks).
- No secure update mechanism, signature verification, or package trust chain.
- Persistence mount trusts volume label only (`POWSCRATE_DATA`) and mounts ext2 directly (no encryption/authentication).
- No lock screen/session authentication.
- No audit logs/security center.

## 6. Performance Risks

- Full-frame UI composition in software each redraw (with line-diff present optimization) can scale poorly at high resolutions.
- Poll loop uses fixed `usleep(16000)` and redraw-on-change/once-per-second clock; no frame pacing metrics.
- Font glyph raster cache is fixed and simple; no atlas/eviction metrics.
- Process monitor scans `/proc` directory and process files; cheap now but needs budget under load.
- Terminal parser stores full raw buffer and reparses; acceptable for prototype, risky for long sessions.
- No benchmark suite for boot time, memory footprint, input latency, FPS.

## 7. Technical Debt

- Monolithic source file (~2k+ lines) with mixed concerns.
- Duplicated logic patterns (file path assembly, menu action dispatch, status formatting).
- Limited error-surface UX (status strings, no structured error model).
- Documentation drift in places (older visual descriptions vs current code).
- Test coverage is good for selected behaviors but not comprehensive (no fuzzing, no integration for all UI flows).
- Generated/build artifacts present in working tree (`os/linux`, binaries/images) can confuse audits.

## 8. Features Requiring Major Architectural Changes

- Network management and connected experiences (requires services + privilege boundaries + UI).
- Install/update/rollback system.
- Multi-user login/session/lock and permission model.
- App packaging/runtime with sandboxing/IPC.
- DRM/KMS multi-output compositor/backend.
- Audio stack integration.
- Accessibility infrastructure.
- Full notification/service framework and global command index.
- Reliable backup/restore with snapshots and integrity checks.

## 9. Priority Gaps (Recommended)

### P0 (product foundation)
- Modularize shell internals (window/app/input/render/service interfaces) without changing UX.
- Add notification/service primitives and quick settings scaffold.
- Add robust file operations UX (progress/conflicts/trash).
- Add observability (frame/input/memory/boot metrics).

### P1 (real OS usability)
- Networking stack + basic UI.
- Storage/device management UX.
- Full settings center.
- App runtime/SDK foundation.

### P2 (differentiating POWSCRATE platform)
- POW Command, POW Flow, POW Spaces, POW Restore, POW Guard.
