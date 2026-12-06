# POWSCRATE OS — Product Roadmap

**Date:** 2026-12-06  
**Goal:** Evolve Powscrate OS from a working experimental live prototype into a complete, modular, lightweight desktop OS identity, without restarting the project or breaking existing build/boot paths.

## Guiding Principles

- Preserve working components: GRUB ISO build, initramfs boot, framebuffer desktop, current apps, `make test/check/image/iso/live`.
- Prefer incremental refactors behind stable behavior.
- Add features as modules/services; avoid growing the monolith.
- Ship measurable improvements (boot, RAM, input latency, frame time).
- Keep "lightweight, calm, useful" identity (Madagascar / Pow'scrate).

## Phase 0 — Stabilize & Instrument (Foundation, 1-2 releases)

### Objectives
- Make current system measurable and safer to evolve.

### Work
- Add runtime metrics hooks (frame time, redraw count, input event latency, memory usage).
- Expand tests for file manager actions, dialogs, context menus, settings persistence, terminal key paths.
- Add crash-safe logging paths (`/var/log` in tmpfs, persisted when data disk mounted).
- Document known limits and supported hardware/VM targets.

### Exit criteria
- Baseline metrics captured on QEMU/VirtualBox.
- No regressions in `make test`, `make image`, `make check`, `make iso`.
- Boot marker and screenshot tests pass for direct and ISO.

## Phase 1 — Desktop Shell 2.0 (Core UX, 2-3 releases)

### Objectives
- Make the shell feel like a real daily desktop without heavy dependencies.

### Work
- **Taskbar (recommended direction): keep modern centered taskbar; do not revert to old heavy Windows-like bar.** 
  - Improve: app grouping/pinning, running indicators, tray area, clock/calendar popover, quick status icons (network/sound/power placeholders then real).
  - Optional auto-hide and small/medium size.
- Desktop Shell 2.0: better launcher search, keyboard navigation, recent apps/files, consistent context menus.
- Notification Center (in-shell, persistent queue).
- Quick Settings panel (display brightness stub, volume stub, network, power, theme quick toggle).
- Window UX: snap left/right/maximize, Alt+Tab UI polish, minimize/restore animations (respect animation setting).

### Exit criteria
- Taskbar + start + notifications + quick settings usable by keyboard/mouse.
- No shell crash on common app workflows.
- Frame-time budget maintained on 1024x768 VM target.

## Phase 2 — File & Settings Maturity (Usability, 2 releases)

### Objectives
- Make Files and Settings trustworthy for everyday use.

### Work
- Advanced File Manager: multi-select, properties dialog, search/filter, copy/move progress, conflict prompts, trash, bookmarks, mounts sidebar.
- Complete Settings Center: display, input, keyboard, appearance, storage, about/system, power; later network/sound/users.
- Notes improvements: selection, find, autosave recovery, better clipboard.
- Terminal improvements: mouse selection/copy/paste, profiles, better VT compatibility subset.

### Exit criteria
- Common file tasks complete without shell/terminal fallback.
- Settings cover all implemented system behaviors.
- Data-loss paths guarded (unsaved docs, conflicting saves, delete confirmations).

## Phase 3 — System Services & Connectivity (Real OS capabilities, 3-4 releases)

### Objectives
- Move from "local desktop demo" to useful connected OS.

### Work
- Service manager model (simple init-managed services or lightweight supervisor).
- Network service: wired DHCP/DNS first; Wi-Fi later (based on driver support).
- Storage service: USB/volume detection, mount/unmount, notifications.
- Time/battery/power service integration.
- Quick Settings + Settings wired to real services.

### Exit criteria
- Wired network works in supported VM/hardware profiles.
- USB storage mount/unmount visible in Files.
- Network status accurate in taskbar/quick settings.

## Phase 4 — App Platform & SDK (Extensibility, 3+ releases)

### Objectives
- Enable native/third-party apps without editing the shell monolith.

### Work
- Define App Manifest + App API (C first).
- App lifecycle: launch, focus, close, suspend hints, permissions.
- Internal app registry (built-ins become registered apps).
- Application Center (local package index first; signed repo later).
- Developer templates and docs for POWSCRATE app SDK.

### Exit criteria
- At least one built-in app runs through new app registration/lifecycle path.
- A sample external app can be packaged and launched.

## Phase 5 — Powscrate Signature Features (Differentiation)

### POW Command (Global Search / Command Palette)
- Search apps, files, settings, actions; extensible providers.
- Keyboard-first (`Ctrl+Space` or `Super`).

### POW Flow (Automation)
- Trigger/action rules (time, file event, device, power state).
- User-visible logs and safe sandboxed actions.

### POW Spaces (Workspace Profiles)
- Profiles for Study/Work/Personal with wallpaper/apps/settings/session layout.

### POW Restore (Backup/Recovery)
- Snapshots/backups of user data and config; restore wizard.

### POW Guard (Security Center)
- Permissions, update status, firewall/network exposure, integrity checks.

## Phase 6 — Graphics/Display Evolution (Major)

- Evaluate DRM/KMS backend while keeping framebuffer backend.
- Abstract display output/scanout/present path.
- Add multi-monitor, resolution switching, HiDPI scaling.
- Keep software-rendered fallback for low-end hardware.

## Suggested Release Cadence / Metrics

| Metric | Target (early) | Target (mature) |
|---|---:|---:|
| Boot to usable desktop (QEMU/VM profile) | < 10s | < 6s |
| Idle RAM (desktop only, 1024x768) | < 300 MB | < 220 MB |
| Input-to-visual response | < 50 ms | < 25 ms |
| Frame redraw (typical UI change) | < 16 ms | < 10 ms |
| Crash containment | shell survives app failure (phase 4+) | per-app isolation |

*Note:* Current RAM/boot figures are not benchmarked in this audit; targets require measurement on defined hardware/VM profiles.

## Dependencies / Risks

- Networking/audio/DRM require kernel+userspace + UI work (cross-layer).
- App SDK and sandboxing need clear IPC/permission design before ecosystem claims.
- Small team/single-binary codebase: prioritize modular refactor before feature sprawl.
- Keep VirtualBox compatibility as a first-class test target (user-validated path).
