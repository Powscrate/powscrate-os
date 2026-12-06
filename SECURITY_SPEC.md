# POWSCRATE OS — Security Specification

**Date:** 2026-12-06  
**Status:** Proposed security model for evolution (current prototype is not security-hardened).  
**Baseline:** Verified current state from audit.

## 1. Current Security Posture (Verified)

- Live prototype boots into custom initramfs and launches desktop as a simple system environment.
- `init` falls back to interactive shell (`setsid sh -l -i`) on desktop exit/missing framebuffer.
- No user account/login/lock flow in desktop.
- No app sandbox, no permission broker, no signed update mechanism.
- Persistence mounts a disk by label `POWSCRATE_DATA` (ext2, `nosuid,nodev`) when present; no encryption.
- Terminal provides real shell command execution (powerful by design).
- File/editor operations are local and basic; no privilege separation.

**Conclusion:** suitable for controlled prototype/demo use, not for untrusted daily-use security claims.

## 2. Security Goals

- Protect user data and system integrity by default.
- Make risky actions explicit and auditable.
- Contain app/service failures and limit blast radius.
- Enable safe extensibility (SDK/apps/automation) without root-by-default behavior.
- Keep performance/lightweight footprint.

## 3. Threat Model (Initial)

### Assets
- User files (`$HOME/Documents`, etc.), settings, credentials (future Wi-Fi), backups.
- System binaries/config in image.
- App packages and update metadata.

### Threats
- Malicious or buggy app/script damaging user files.
- Unauthorized privilege escalation from app to system.
- Tampered update/package.
- Data theft/loss from lost removable media.
- Unsafe automation rules (POW Flow) causing destructive actions.

### Out of scope (initial prototype)
- Full enterprise hardening / certified secure boot chain.
- Advanced malware defense/EDR.
- Multi-tenant server security.

## 4. Security Architecture Principles

1. **Least privilege**: apps/services get only required capabilities.
2. **Explicit trust boundaries**: shell/UI, services, apps, system tools.
3. **Secure defaults**: no silent risky actions.
4. **User-visible decisions**: clear prompts for destructive/sensitive operations.
5. **Auditable actions**: logs for security-relevant events.

## 5. Identity & Session Model (Proposed)

### Phase S1
- Introduce named local user (non-root default session).
- Login screen and lock screen.
- Session manager separates system startup from user desktop session.

### Phase S2
- Optional admin account for system maintenance.
- Password/PIN policy and lockout delay.

### Acceptance criteria
- Desktop session runs as non-root user.
- Lock screen required after idle timeout (configurable).
- System actions requiring admin rights prompt for authentication.

## 6. Permission Model (POW Guard)

### Capability set (initial)
- `fs.home.read`, `fs.home.write`
- `fs.removable.read`, `fs.removable.write`
- `network.access`
- `power.manage`
- `settings.read`, `settings.write`
- `notifications.post`
- `automation.run`
- `apps.install`

### Rules
- Built-in apps declare capabilities in manifest.
- External apps request capabilities at install/runtime.
- Deny by default for sensitive capabilities.
- Revocation takes effect immediately.

### UI requirements
- Permission prompt includes app name, action, scope, "Allow once / Allow always / Deny".
- POW Guard page lists grants and last use.

## 7. App Containment / IPC

### Phase A (near-term)
- In-process apps but API-brokered access checks.
- No direct shell-global mutation from app modules.

### Phase B (target)
- Separate process per app.
- Unix domain socket IPC with authenticated app identity.
- Service broker enforces permissions before file/network/power operations.
- Resource limits (CPU/mem/fd/process count) per app.

### Acceptance criteria
- App crash does not terminate shell.
- App without `fs.home.write` cannot modify user documents via broker.
- IPC messages validated (schema/size limits).

## 8. Storage & Data Protection

- Keep atomic writes for config/docs (`temp + fsync + rename`).
- Add trash/restore workflow to reduce accidental deletion risk.
- Add optional encryption for persistent data volume (LUKS or equivalent, future).
- Validate mount targets and filesystem types before mounting.
- Never auto-run executables from removable media.

### Acceptance criteria
- Power loss during save does not corrupt previous config file.
- Removable media mount is read-only by default (configurable).
- Encrypted volume option documented and tested.

## 9. Update & Package Security

- Package format with manifest + checksums.
- Signed package/repo metadata (required before public app catalog).
- Update flow: verify -> stage -> apply -> health check -> rollback.
- System image and app updates separated.

### Acceptance criteria
- Unsigned/invalid package is rejected.
- Failed update rolls back to previous working version.
- Update channel and version visible in Settings/POW Guard.

## 10. Network Security (when networking is added)

- Firewall default deny inbound.
- DHCP/DNS via trusted system service only.
- Wi-Fi credentials stored with least privilege.
- No telemetry by default; any telemetry must be explicit opt-in.

### Acceptance criteria
- New network connection requires user intent.
- Open ports visible in POW Guard.
- Credentials not readable by unprivileged apps.

## 11. Automation Safety (POW Flow)

- Rules run with declared permissions.
- Destructive actions (delete/move/exec) require confirmation template or pre-approved grant.
- Execution log with timestamp, trigger, action, result.
- Rate limits / loop protection.

### Acceptance criteria
- Rule cannot escalate privileges beyond its grants.
- User can disable all automations quickly.
- Dry-run/test mode available.

## 12. Logging & Audit

- Security log categories: auth/session, permission grants, mounts, app installs, updates, power actions, automation runs.
- Local-only by default.
- Log rotation/size limits to protect low-end systems.

### Acceptance criteria
- Sensitive events are recorded with minimal necessary data.
- Logs are readable in POW Guard/System diagnostics.

## 13. Secure Development Controls

- Keep `make test` (ASan/UBSan) in CI and local live build flow.
- Add static checks (warning hygiene, shell script lint, Python checks) progressively.
- Fuzz parsers for config/manifest/message formats.
- Reproducible build metadata (version, commit, hashes).

## 14. Phased Implementation Plan

### Phase 1 (low-risk foundation)
- Permission manifest schema (design only) + policy stubs.
- Audit logging primitives.
- Non-root session plan and service boundaries.

### Phase 2
- User session + lock screen.
- Service broker for storage/settings/power.
- App capability prompts.

### Phase 3
- Process-isolated apps + IPC enforcement.
- Signed app packages/updates.
- Encrypted persistence option.

## 15. Non-Goals / Honest Limits

- This spec does not claim the current prototype is secure for daily use.
- No "unhackable" or absolute security claims.
- Security features must be implemented and tested before being advertised as active.
