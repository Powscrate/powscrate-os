# POWSCRATE OS — Application Framework & Product Component Spec

**Date:** 2026-12-06  
**Status:** Proposed specification (no implementation changes in this audit).  
**Baseline:** Current verified shell/apps in `desktop/powscrate-desktop.c`.

## 0. Design Rules

- Preserve current lightweight framebuffer desktop.
- Reuse existing visual language (calm, modern, low-contrast, Powscrate identity).
- Every new component must have keyboard + mouse path.
- Every component must define failure states and acceptance tests.

## 1. Desktop Shell 2.0

### Functionality
- Unified shell for desktop, launcher, taskbar, overlays, search, notifications, quick settings.
- App pinning, recent items, session state restore.
- Consistent context menus and system dialogs.

### UI
- **Taskbar recommendation: keep a modern centered taskbar (current direction), not a heavy legacy bar.**
- Style: slim, translucent/lightweight, calm colors, clear active indicator, minimal labels.
- Regions: left (Start + search), center (pinned/running apps), right (status tray + clock).
- Start menu: search field, pinned apps, recent files, power/session actions.

### Interactions
- Click/touch: launch, focus, minimize/restore.
- Right-click: pin/unpin, close, window actions.
- Keyboard: Super/Start opens launcher, Alt+Tab switch, Win+number launch pinned.

### Technical dependencies
- Window manager abstraction, app registry, settings service, notification service.
- Icon/theme tokens.

### Acceptance criteria
- Taskbar shows running/pinned state correctly for all windows.
- Launcher search returns apps/settings/files in <100 ms for local index (target).
- Keyboard-only navigation works for launcher and taskbar.
- No overlap/glitch at 800x600, 1024x768, 1280x720.

## 2. Advanced Window Manager

### Functionality
- Window states: normal, minimized, maximized, snapped-left/right, fullscreen (app).
- Snap assist, edge resize, focus rules, z-order, optional tiling mode.
- Window rules (min size, center/open position).

### UI
- Snap preview overlay when dragging near edges.
- Alt+Tab switcher with app icon/title (thumbnails later).
- Optional window animations respecting Settings animation toggle.

### Interactions
- Drag titlebar move; drag edges/corners resize.
- Double-click titlebar maximize/restore.
- Win+Left/Right snap; Win+Up maximize.

### Technical dependencies
- WM module, input dispatcher, renderer damage/clip regions.

### Acceptance criteria
- No content painting outside window clip.
- Resize/move does not lose input focus.
- Snap/restore returns to previous geometry.
- 16+ windows no state corruption.

## 3. Workspace Manager

### Functionality
- Multiple virtual workspaces (default 2-4).
- Move windows between workspaces.
- Per-workspace app/window layout persistence.

### UI
- Workspace switcher in taskbar/quick overlay.
- Minimal indicator (dots/names), no heavy animation.

### Interactions
- Ctrl+Alt+Left/Right switch workspace.
- Shift+Ctrl+Alt+Left/Right move focused window.
- Click workspace indicator.

### Technical dependencies
- WM workspace model, shell session state, config persistence.

### Acceptance criteria
- Windows isolated per workspace.
- Focus/workspace restore after app close.
- Workspace switch under 100 ms on reference VM.

## 4. Global Search / POW Command

### Functionality
- One command surface for apps, files, settings, actions, calculations, recent items.
- Extensible provider plugins (apps/files/settings/system actions).

### UI
- Centered palette overlay (calm, minimal).
- Result groups with icons, shortcuts, preview text.

### Interactions
- Open: `Super` or `Ctrl+Space`.
- Type-to-filter, arrows/enter, Esc close.
- Actions: open app, open file, toggle setting, run system command (safe set).

### Technical dependencies
- Search indexer (`searchd`), app registry, file index, settings schema.

### Acceptance criteria
- Query returns top results incrementally.
- Keyboard-only flow complete.
- No indexing blocks UI thread.
- Safe actions require confirmation where destructive.

## 5. Notification Center

### Functionality
- Unified notifications (system, storage, updates, app events).
- History, dismiss, clear all, do-not-disturb.

### UI
- Bell icon in taskbar tray.
- Right-side panel/list with timestamp and action buttons.

### Interactions
- Click bell to open.
- Click action (e.g. "Open Files", "Retry").
- DND toggle in quick settings.

### Technical dependencies
- `notifyd` service, event bus, app API.

### Acceptance criteria
- Notifications persist across shell redraws.
- DND suppresses popups but keeps history (configurable).
- Actions route correctly.

## 6. Quick Settings

### Functionality
- Fast toggles/status: Wi-Fi/network, volume, brightness (if supported), theme, power, notifications DND.
- Links to full Settings pages.

### UI
- Compact panel anchored to taskbar right side.
- Large toggle tiles + sliders.

### Interactions
- Click tray icons to open.
- One-click toggles, sliders for volume/brightness.

### Technical dependencies
- networkd/powerd/audio service/display backend/settings service.

### Acceptance criteria
- State reflects real service values.
- Changes apply immediately or show clear pending/error state.
- Accessible in one click/shortcut.

## 7. Advanced File Manager

### Functionality
- Browse, create, rename, copy/move/delete, trash, search, bookmarks.
- List/grid/details views, properties, open-with.

### UI
- Toolbar: back/forward/up, path breadcrumb, search, view mode.
- Sidebar: Home, Documents, Downloads, mounted volumes, trash.
- Main pane: list/grid; status bar with selection count/size.

### Interactions
- Double-click open, right-click context menu.
- Multi-select (Ctrl/Shift), drag/drop move/copy.
- Keyboard: Enter, F2, Delete, Ctrl+C/X/V, Ctrl+L path.

### Technical dependencies
- storage API, mount service, thumbnailer (optional), trash spec.

### Acceptance criteria
- Copy/move shows progress and conflict resolution.
- Trash restore works.
- No UI freeze during large copy (async job).

## 8. Complete Settings Center

### Functionality
- Categories: Appearance, Desktop, Display, Keyboard/Pointer, Network, Sound, Power, Storage, Users/Security, System/About.
- Search within settings.

### UI
- Left navigation + right content pane.
- Clear sections/cards, inline descriptions, safe defaults.

### Interactions
- Immediate apply for safe visual settings.
- Confirm/apply for disruptive settings (display/network/reset).

### Technical dependencies
- settings schema/registry, service backends, permission checks.

### Acceptance criteria
- Every implemented subsystem has a settings page or explicit "not available yet" state.
- Settings persist and reload correctly.
- Invalid config never crashes shell.

## 9. System Monitor / POW Pulse

### Functionality
- Real-time CPU/RAM/disk/network/process overview.
- App/process list, sort, details; optional safe process stop (gated).

### UI
- Dashboard cards + process table + history graphs.
- Calm color-coded charts.

### Interactions
- Sort by CPU/RAM/name; search process.
- Select process -> details.

### Technical dependencies
- `/proc` + service metrics, optional cgroup/app runtime stats.

### Acceptance criteria
- Sampling at bounded interval (default 1s).
- UI remains responsive while sampling.
- Read-only mode default; process kill requires confirmation and permission.

## 10. Application Framework / SDK

### Functionality
- Native app packaging, manifest, lifecycle, shell APIs.
- Built-ins migrate to same framework.

### UI
- No direct end-user UI except app launcher integration and permissions prompts.

### Interactions
- App install/open/update/remove through Application Center/CLI tools.

### Technical dependencies
- app manifest format, IPC/event bus, storage/theme/notification APIs.

### Acceptance criteria
- Sample app builds against SDK.
- App can open window, receive input, use file picker and notifications.
- Crash in isolated app does not kill shell (phase 2 isolation).

## 11. Application Center

### Functionality
- Browse/install/update/remove Powscrate apps.
- Local/offline package install first.

### UI
- Categories, app pages, install button, update badges.

### Interactions
- Install/remove/update with progress and clear permissions summary.

### Technical dependencies
- package format, signature verification, storage service, permissions model.

### Acceptance criteria
- Install/uninstall is transactional.
- Signatures verified before install (when signing enabled).
- App appears in launcher after install.

## 12. POW Flow (Automation Engine)

### Functionality
- Simple "when X happens, do Y" automations.
- Triggers: time, file change, network state, battery/power, device mount.
- Actions: notify, move file, run safe command, switch workspace/profile.

### UI
- Rule builder (list + simple form), run history/logs.

### Interactions
- Create/enable/disable/delete rules.
- Test-run action with confirmation.

### Technical dependencies
- event bus, scheduler, permission model, storaged/networkd/powerd.

### Acceptance criteria
- Rules execute deterministically and are logged.
- Disabled rules never run.
- Unsafe actions require explicit permission.

## 13. POW Spaces (Workspace Profiles)

### Functionality
- Named profiles (Study/Work/Personal) with wallpaper/theme/apps/layout/preferences.
- Quick switch.

### UI
- Spaces panel in taskbar/start/settings.

### Interactions
- Create from current setup, switch, edit, delete.

### Technical dependencies
- workspace manager, settings service, app launcher/session restore.

### Acceptance criteria
- Switching profile restores configured layout/settings.
- Profile switch does not affect other users/data.

## 14. POW Restore (Backup & Recovery)

### Functionality
- Backup user docs/config; optional system snapshot metadata.
- Restore selected files or full profile.

### UI
- Restore center with backup list, size/date, restore wizard.

### Interactions
- Create backup now, schedule backup, restore.

### Technical dependencies
- storage service, mount detection, checksums, optional encryption.

### Acceptance criteria
- Backup integrity verified by checksum.
- Restore is previewable and confirmable.
- Failed restore does not corrupt existing profile.

## 15. POW Guard (Security Center)

### Functionality
- Security status dashboard: updates, permissions, network exposure, disk encryption status, integrity.
- Permission manager for apps.

### UI
- Simple green/amber/red status cards + action buttons.

### Interactions
- Review app permissions, revoke grants, run checks.

### Technical dependencies
- permission model, update service, network/firewall config, audit logs.

### Acceptance criteria
- Shows real status from sources (no fake "secure" badge).
- Permission revocation takes effect immediately.
- Security events logged.
