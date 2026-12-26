# Security Policy

## Supported Versions

| Version | Supported | Platform |
| :--- | :---: | :--- |
| `1.1.x` | Yes | Windows 10 / Windows 11 (`x64`) |

## Built-In Cryptographic & Kernel Security Controls

1. **Constant-Time `HMAC-SHA256` Authority Lock (`DirectorAuth`)**:
   - Privileged orchestration tools (`hub_plan` and `hub_adopt`) reject unauthenticated `--mcp` or Named Pipe callers even if a caller spoofs `caller_session_id`. Callers must present a valid `HMAC-SHA256` `director_token` derived from `state/director_auth.key` (`256-bit` Windows CNG CSPRNG secret).
2. **`PreToolUse` Physical GuardHook (`shujid.exe --guard-check`)**:
   - Protects local credential vaults (`SECRET_KEY_LOCK` on `e2ee_devices.json`, `local_account_vault`, `.ssh/id_*`), blocks unauthorized reads of `director_auth.key`, enforces user-defined `state/guard_policy.json` (`PRIVACY_VAULT_LOCK`), blocks catastrophic root directory wipes (`CATASTROPHIC_WIPE_LOCK`), prevents unprompted external browser popups (`EXT_BROWSER_LOCK`), and enforces three-vendor engine isolation (`CLAUDE_FIREWALL_BLOCK`).
3. **LAN Companion E2EE (`:18792`)**:
   - Uses Windows CNG `BCryptEncrypt` / `BCryptDecrypt` (`AES-256-GCM`) with `96-bit` random nonces, authenticated `AAD` binding (`v1|dev_id|ts_ms|seq`), `±120s` clock-skew bounds, and a `256-packet` bitmask sliding anti-replay window.
4. **Offline Installer Integrity (`ShuJi-Setup-v1.1.0-win64.exe`)**:
   - Verifies the decompressed Zstd archive against an embedded Windows CNG `SHA-256` digest prior to writing any byte to disk.

## Reporting a Vulnerability

Please report security vulnerabilities privately via GitHub's **Report a vulnerability** (Private Security Advisory) tab on `https://github.com/Haixiaz/shuji/security/advisories/new`. Do not open public issues containing active exploit payloads.
