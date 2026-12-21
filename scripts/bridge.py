"""Trusted Mac handoff. The live bridge owns the session allowlist and USB link."""
import re
import subprocess
from uuid import UUID


def ascii_label(text, limit):
    return ' '.join(re.sub(r'[^ -~]', ' ', text).split())[:limit]


def open_known(ident, chats):
    if ident not in chats or str(UUID(ident)) != ident:
        return False
    try:
        result = subprocess.run(['/usr/bin/open', 'codex://threads/'+ident], timeout=5)
    except subprocess.TimeoutExpired:
        return False
    return result.returncode == 0


if __name__ == "__main__":
    from live import main
    try:
        main()
    except KeyboardInterrupt:
        pass
