# POWSCRATE OS — System Architecture (Target)

**Date:** 2026-12-06  
**Status:** Proposed target architecture based on verified current prototype.  
**Constraint:** Preserve existing framebuffer implementation and bootable build targets.

## 1. Current Baseline (Verified)

Current implementation is a single-process framebuffer desktop (`desktop/powscrate-desktop.c`) that owns:
- rendering (`fb.h` primitives + present loop)
- input (evdev/PS2 polling)
- window management
- app logic/UI for terminal/files/notes/settings/monitor/about
- dialogs/menus/settings persistence

This works and is simple, but couples all concerns.

## 2. Architecture Goals

- Keep current desktop boot path and visual identity.
- Split monolith into modular components with clear interfaces.
- Enable new OS features (notifications, quick settings, services, app platform) without rewrites.
- Keep software framebuffer path as default fallback.
- Prepare for optional DRM/KMS backend later.

## 3. Proposed Layered Architecture

```text
+----------------------------------------------------------------------------------+
|                               POWSCRATE Desktop Shell                            |
|  Launcher | Taskbar | Window Manager | Notifications | Quick Settings | Overlays |
+----------------------------------------------------------------------------------+
|                                App Framework / SDK                               |
|   App manifest | App lifecycle | UI toolkit helpers | Shell APIs | Permissions   |
+---------------------------+------------------------------+-----------------------+
|      Built-in Apps        |      External Native Apps    |   Future Scripted Apps |
| terminal files notes ...  |   packaged .powapp binaries  |   (optional later)     |
+---------------------------+------------------------------+-----------------------+
|                               System Services Layer                               |
| settingsd | storaged | powerd | networkd | notifyd | searchd | updated (future) |
+----------------------------------------------------------------------------------+
|                                 Core Platform APIs                                |
| Event Bus | IPC | VFS/Storage API | Config API | Theme API | Device/Power API    |
+----------------------------------------------------------------------------------+
|                         OS Base (Linux + BusyBox/init + tools)                    |
| initramfs/init | kernel | devtmpfs/input/fb | /proc/sys | optional persistence   |
+----------------------------------------------------------------------------------+
|                                 Hardware / VM                                     |
| framebuffer (now) | DRM/KMS (future) | input devices | disks | network | audio    |
+----------------------------------------------------------------------------------+
```

## 4. Module Boundaries (Proposed)

### 4.1 Desktop Shell
Responsibilities:
- session composition, desktop wallpaper/icons, taskbar/start menu, overlays.
- window placement policy and shell chrome.
- routes user intents to apps/services.

Does not own:
- low-level device/network logic.
- package management.
- app-specific document formats.

### 4.2 Window Manager (WM) module
Extract from current `win_t`/focus/drag/resize logic:
- window registry (id, app_id, title, rect, state, z, flags).
- hit-testing, focus/stacking, move/resize/max/min/snap.
- input-to-window dispatch.
- damage/dirty region hints.

Interface (conceptual):
```c
wm_create_window(desc) -> win_id
wm_apply_action(win_id, WM_ACT_CLOSE/MIN/MAX/FOCUS/MOVE/RESIZE)
wm_hit_test(x,y) -> hit_result
wm_list_windows() -> ordered list
```

### 4.3 Renderer / Compositor module
Keep `fb.h` as backend primitive layer initially.
- owns frame buffer(s), present, clipping, damage merge.
- draws shell + window surfaces + cursor.
- exposes drawing context to shell widgets and app views.

Near-term refactor:
- split `render()` into `render_desktop()`, `render_window()`, `render_overlays()`, `present()`.
- keep line-diff present optimization.

### 4.4 Input module
- unify evdev + PS/2 mouse + keyboard into normalized events.
- keymap/layout abstraction (US/FR now; extensible).
- gesture shortcuts map (taskbar/launcher/POW Command later).

Event output:
```c
typedef enum { EV_POINTER_MOVE, EV_POINTER_DOWN, EV_POINTER_UP, EV_SCROLL,
               EV_KEY_DOWN, EV_KEY_UP, EV_TEXT, EV_WINDOW, EV_DEVICE } ev_type_t;
```

### 4.5 App Runtime
- in-process module registry first (to preserve stability), process isolation later.
- app manifest + lifecycle callbacks.
- app surface/render + input handler + command handler.

### 4.6 System Services
Small focused services (can start as in-process modules, later separate processes):
- `settingsd`: load/save/notify config changes.
- `storaged`: mounts, volume metadata, file operations jobs.
- `powerd`: shutdown/reboot/suspend/battery.
- `networkd`: link state, DHCP, DNS, Wi-Fi (later).
- `notifyd`: notifications queue, history, do-not-disturb.
- `searchd` / POW Command provider index.

## 5. Event Bus & Communication

## 5.1 Event bus (internal)
Use a simple publish/subscribe bus for decoupling shell/apps/services.

Event categories:
- input events
- window events
- settings changed
- storage mount/unmount/file job progress
- network/power/battery status
- notifications
- app lifecycle

Suggested model:
- synchronous UI-thread dispatch for core input/render events.
- queued async jobs for file copy/scan/index/network operations.
- bounded queues + drop/coalesce policy for noisy events (mouse move, progress ticks).

## 5.2 App-to-shell communication
Phase A (in-process):
- direct API calls through shell context struct (`shell_api` function table).

Phase B (isolated apps):
- Unix domain socket IPC with small binary/JSON message envelope.
- request/response + event stream.

Message envelope (conceptual):
```json
{"type":"window.set_title","app_id":"notes","win_id":3,"title":"Notes — modifié"}
```

## 6. Window Management Abstraction

Introduce `wm.h`/`wm.c` (or equivalent) with:
- window state machine: normal/minimized/maximized/snapped.
- geometry constraints (min size, screen bounds, taskbar/work area).
- focus policy and z-order.
- per-output work areas (future multi-monitor).

Compatibility requirement:
- keep current behavior as default policy.
- move existing logic from `mouse_event()/drag_update()/render()` incrementally.

## 7. Native Application API (Proposed)

### 7.1 App manifest
```ini
id=org.powscrate.notes
name=Notes
icon=notes
exec=/usr/apps/notes
permissions=files.home
```

### 7.2 C SDK surface (phase 1)
```c
typedef struct {
    const char *id;
    const char *name;
    int (*init)(app_ctx_t *ctx);
    void (*draw)(app_ctx_t *ctx, pow_surface_t *s, pow_rect_t r);
    void (*on_event)(app_ctx_t *ctx, const pow_event_t *e);
    void (*tick)(app_ctx_t *ctx, uint32_t ms);
    void (*destroy)(app_ctx_t *ctx);
} pow_app_v1;
```

Shell-provided services:
- open/save dialogs, notifications, clipboard, settings, storage jobs.
- window controls (title, dirty state, close guard).

## 8. Theme Engine

Current `theme_t` + `settings_t` becomes a theme engine module:
- tokens: colors, radius, spacing, typography scale, shadows, motion on/off.
- theme packs: dark/light + accent + wallpaper.
- runtime theme change event (`theme.changed`).

Proposed token groups:
- surface/panel/window/text/accent/danger/success.
- elevation/shadow.
- component metrics (taskbar height, titlebar, corner radius).

## 9. Storage Abstraction

Create a storage API used by Files/Notes/Settings:
- path helpers (`home()`, `documents()`, `config_dir()`).
- safe file write (temp+fsync+rename) shared utility.
- file metadata and directory listing abstraction.
- async file jobs for copy/move/delete/index with progress events.

This removes duplicated path and file-operation logic from UI code.

## 10. Permission Model (Proposed)

Start simple, explicit, and local:
- app capabilities: `fs.home`, `fs.removable`, `net`, `power`, `settings.write`, `notifications`.
- per-app grant store in config.
- shell prompts for sensitive actions (delete outside home, exec network, power control).

Enforcement phases:
- Phase 1: policy checks in shell/service APIs (in-process).
- Phase 2: process isolation + IPC broker enforcement.

## 11. DRM/KMS Backend Evaluation (Future, No Implementation Now)

### Option A: Keep Linux framebuffer (`/dev/fb0`) — current
Pros: simple, already working, low dependency, good for VM/legacy.
Cons: limited multi-monitor, limited modesetting, no modern scanout/composition features.

### Option B: DRM/KMS backend
Pros: proper display modesetting, multi-monitor, hotplug, possible vsync/page flip.
Cons: more complex, requires KMS device handling/input integration/testing.

### Recommended path
- Define `display_backend` interface now:
  - `open()`, `get_outputs()`, `create_surface()`, `present()`, `close()`
- Keep `fbdev_backend` as reference implementation (current code path).
- Add `kms_backend` later behind build/runtime selection.
- Do **not** remove fbdev until KMS path passes VirtualBox + hardware smoke tests.

## 12. Migration Plan (No Rewrite)

1. Extract pure modules first: `theme`, `config`, `storage`, `wm`, `input` (headers + C files) while keeping behavior.
2. Keep `powscrate-desktop.c` as orchestrator until parity confirmed.
3. Introduce event bus and service interfaces internally.
4. Move built-in apps to app registry interfaces.
5. Add external app process model after API stabilizes.

## 13. Compatibility Guardrails

- Keep `make desktop/demo/test/image/check/iso/live` working.
- Keep GRUB ISO boot and `POWSCRATE: desktop ready` marker.
- Keep recovery shell fallback.
- Keep framebuffer mode as default supported backend.
