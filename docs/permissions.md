# Optional physical decisions

The [Codex PermissionRequest hook](https://developers.openai.com/codex/hooks/#permissionrequest) can answer an eligible approval before the normal prompt appears. This experimental adapter requires a Codex client that supports and trusts this hook. It cannot take over a prompt that Desktop has already shown. Local socket tests cover simulated requests. A live Desktop approval has yet to be verified.

**Only use a trusted dial, Mac account, repository and cable.** Anyone who can use the touchscreen or impersonate the serial device could answer a matching request. A USB serial number identifies the selected port and does not authenticate hardware. The hook and bridge run as the same macOS user. Keep that account and the script paths under your control. A short command such as `make test` may execute code defined by the project.

## Scope

Both ends must opt in to the same absolute working directory and one literal Bash command. The command must be at most 14 characters, using letters, numbers, underscores, hyphens and single spaces. Use a command that is safe to display. The bridge accepts a decision only for a current local chat and an outstanding hook connection. Each new request gets a fresh numeric key. No approval is remembered.

## Example setup

The following is an example for a trusted checkout. Substitute the actual absolute folder and USB serial number. Run the bridge from this project with the usual bridge stopped.

```sh
.venv/bin/python scripts/live.py --serial SERIAL_NUMBER --cwd /path/to/project --decision-command 'make test'
```

Review the adapter before adding a matching entry to your existing Codex hooks configuration. Keep other hooks intact. Replace both absolute paths below. Use a trusted copy of the adapter that the project being reviewed cannot modify.

```json
{
  "hooks": {
    "PermissionRequest": [{
      "matcher": "^Bash$",
      "hooks": [{
        "type": "command",
        "command": "python3 /trusted/path/permission.py --cwd /path/to/project --command 'make test'",
        "timeout": 50
      }]
    }]
  }
}
```

Only commands that already require permission can trigger this flow. The dial shows the exact configured command. **Allow once** and **Deny** send one decision. **Open on Mac** releases the hook to the normal prompt and opens the chat. **Later** moves the request behind other waiting items without extending the roughly 40-second hook timeout. On timeout, a scope mismatch, missing bridge or disconnection the adapter returns no decision. Codex then handles the request normally. Other policies or hooks can still block a command.

To disable, remove only this hook entry and restart the bridge without `--decision-command`. The adapter uses a per-user Unix socket in `~/.codex/esp32-dial/`. If an abrupt shutdown leaves a stale socket, verify no bridge is running before removing that socket.
