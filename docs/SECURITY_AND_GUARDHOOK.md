# GuardHook PreToolUse Security & Two-Way Approval Architecture

> **Origin Attribution**: Official security architecture guide of **ShuJi (`https://github.com/Haixiaz/shuji`)**.

## 1. Fail-Closed Kernel Hard Locks (`shujid.exe --guard-check`)

When registered in `hooks.json` under `PreToolUse`, `shujid.exe --guard-check` intercepts every shell command, file path, and MCP tool invocation in `< 5ms` before execution:

1. **`SECRET_KEY_LOCK`**: Blocks any agent attempt to read or tamper with `e2ee_devices.json`, `local_account_vault`, or `~/.ssh/id_*` private keys.
2. **`CALLER_UNAUTHORIZED_LOCK` & `SHUJI_WORKER_LOCK`**: Blocks worker seats (`SHUJI_WORKER=1`) or non-architect sessions from reading `state/director_auth.key` or invoking `hub_plan` / `hub_adopt`.
3. **`PRIVACY_VAULT_LOCK` (`state/guard_policy.json`)**: Users can define custom off-limits directories in `%LOCALAPPDATA%\ShuJi\state\guard_policy.json` (see [`config/guard_policy.example.json`](../config/guard_policy.example.json)):
   ```json
   {
     "protected_paths": [
       "C:\\Users\\YourName\\Documents\\PrivateVault",
       "D:\\Confidential"
     ]
   }
   ```
4. **`CATASTROPHIC_WIPE_LOCK`**: Unconditionally blocks root-drive or home-directory destructive wipes.
5. **`EXT_BROWSER_LOCK`**: Prevents background agents from spawning unprompted visible `chrome.exe` / `msedge.exe` / `firefox.exe` windows that steal focus (`--headless` automation remains permitted).
6. **`CLAUDE_FIREWALL_BLOCK`**: Enforces pure three-vendor isolation (`Antigravity`, `Codex`, `DeepSeek` only), rejecting prohibited engines at both the CLI/command layer and session binding layer.

## 2. Two-Way High-Risk Inline Approval Sync (`GuardHook Ask`)

For confirmable operations (`rm -rf` / `Remove-Item -Recurse`, `git push --force` / `reset --hard`, `Stop-Process` / `reg` / `netsh`), `GuardHook` returns `{"decision":"ask"}` and renders a smoked-crystal **High-Risk Confirmation Card** directly above the composer in `shuji-studio.exe`:

- **Studio -> Host IDE**: Clicking `[1] 是，仅本次允许` or `[2] No` in `shuji-studio.exe` invokes the host language server's `HandleCascadeUserInteraction` (`PERMISSION_SCOPE_ONCE`) natively without echoing shell text into the chat queue.
- **Host IDE -> Studio**: Approving or skipping the prompt inside the host IDE automatically resolves and dismisses the card in `shuji-studio.exe` within `< 1s`.
