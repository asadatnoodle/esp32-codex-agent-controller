"""Local USB chat picker. Only open known chat IDs, never execute device input."""
import argparse
import json
from pathlib import Path
import queue
import re
import subprocess
import threading
import time
from uuid import UUID

import serial
from serial.tools.list_ports import comports


def ascii_label(text, limit):
    return ' '.join(re.sub(r'[^ -~]', ' ', text).split())[:limit]


def recent_chats(cwd=None):
    """Take one snapshot so the selected item never shifts under a finger."""
    proc = subprocess.Popen(['codex', 'app-server', '--stdio'], stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    replies = queue.Queue()

    def read():
        for line in proc.stdout:
            msg = json.loads(line)
            if 'id' in msg and 'method' not in msg:
                replies.put(msg)
        replies.put(None)

    def send(method, params, number=None):
        request = dict(method=method, params=params)
        if number:
            request['id'] = number
        proc.stdin.write(json.dumps(request)+'\n')
        proc.stdin.flush()
        if number:
            reply = replies.get(timeout=15)
            if not reply or reply.get('id') != number or 'error' in reply:
                raise RuntimeError('Codex could not complete '+method)
            return reply['result']

    threading.Thread(target=read, daemon=True).start()
    try:
        send('initialize', {'clientInfo': {'name':'esp32_dial', 'version':'0.1.0'}}, 1)
        send('initialized', {})
        options = dict(limit=12, sortKey='updated_at', archived=False)
        if cwd:
            options['cwd'] = str(Path(cwd).resolve())
        items = send('thread/list', options, 2)['data']
        chats = {}
        for i, item in enumerate(items):
            ident = str(UUID(item['id']))
            project = ascii_label(Path(item['cwd']).name, 26) or 'Codex'
            name = ascii_label(item.get('name') or '', 65) or f'Chat {i+1}'
            chats[ident] = (project, name)
        return chats
    finally:
        proc.stdin.close()
        try:
            proc.wait(timeout=2)
        except subprocess.TimeoutExpired:
            proc.terminate()
            proc.wait(timeout=3)


def open_known(ident, chats):
    if ident not in chats or str(UUID(ident)) != ident:
        return False
    result = subprocess.run(['/usr/bin/open', 'codex://threads/'+ident], timeout=5)
    return result.returncode == 0


def device():
    ports = [p.device for p in comports() if (p.vid, p.pid)==(0x1a86,0x55d3)]
    if len(ports)!=1:
        raise RuntimeError('Connect one Waveshare device or specify --port.')
    return ports[0]


def serve(port, chats):
    with serial.Serial(port, 115200, timeout=0.25, exclusive=True) as usb:
        def send(line):
            usb.write((line+'\n').encode('ascii'))

        def receive():
            return usb.read_until(b'\n', 256).decode('ascii', 'replace').strip()

        def sync():
            deadline = time.monotonic()+6
            while time.monotonic()<deadline:
                send('STATUS')
                if receive().startswith('DIAL 1 '):
                    break
            else:
                raise RuntimeError('No dial firmware identified. No titles sent.')
            send('HELLO')
            while time.monotonic()<deadline:
                if receive()=='DIAL READY':
                    break
            else:
                raise RuntimeError('No USB handshake')
            for ident, (project, name) in chats.items():
                send(f'ITEM {ident}\t{project}\t{name}')
                time.sleep(.025)
            send('END')

        sync()
        last_ping = 0
        while True:
            if time.monotonic()-last_ping>=3:
                send('PING')
                last_ping=time.monotonic()
            message=receive()
            if message=='HELLO?':
                sync()
            elif message.startswith('OPEN '):
                result = 'OPENED' if open_known(message[5:], chats) else 'FAILED'
                send(result)
                print('Chat handoff:', result, flush=True)
            elif message.startswith('DIAL 1 '):
                print(message, flush=True)


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cwd', help='Only include chats from this directory')
    parser.add_argument('--port')
    parser.add_argument('--list-only',action='store_true',help='Print counts without accessing USB')
    args = parser.parse_args()
    try:
        data = recent_chats(args.cwd)
        print(f'Found {len(data)} chats in {len(set(p for p,_ in data.values()))} projects, '
              f'{sum(not t.startswith("Chat ") for _,t in data.values())} named.', flush=True)
        if not args.list_only:
            serve(args.port or device(), data)
    except KeyboardInterrupt:
        pass
