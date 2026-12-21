"""Verify the live agent browser on USB without dispatching any Mac actions."""
import argparse
import os
from pathlib import Path
import time

import serial

from live import Desktop, Link


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port')
    parser.add_argument('--frames', action='store_true', help='Save private display frames under .tools')
    args = parser.parse_args()
    desktop = Desktop(Path(os.environ.get("CODEX_HOME") or Path.home()/".codex"))
    with serial.Serial(args.port, 115200, timeout=.15, write_timeout=1, exclusive=True) as usb:
        time.sleep(1.4)
        usb.reset_input_buffer()
        link = Link(usb)
        link.handle = lambda line: None
        link.handshake()

        def check(command, expected):
            result = link.command(command, 'DIAL 1 ')
            if expected not in result or 'slot=app1' not in result or 'touch=b5' not in result:
                raise RuntimeError(f'Expected {expected}, got {result}')
            print(result, flush=True)

        def frame(name):
            if not args.frames:
                return
            usb.timeout=3
            usb.write(b'FRAME\n')
            header=usb.readline().strip()
            if header != b'RGB565 240 240':
                raise RuntimeError('Missing frame header: '+repr(header[:36]))
            # This read takes ten seconds. Queue a heartbeat behind the frame.
            usb.write(b'BEAT\n')
            usb.timeout=18
            pixels=usb.read(115200)
            if len(pixels)!=115200 or usb.readline().strip():
                raise RuntimeError('Incomplete display capture')
            reply=usb.readline().strip()
            usb.timeout=.15
            Path('.tools').mkdir(exist_ok=True)
            Path('.tools', name+'.rgb565').write_bytes(pixels)
            if reply!=b'ALIVE':raise RuntimeError('Missed capture heartbeat: '+repr(reply[:36]))

        # Controlled fixtures test the hardware UI only. No Mac action handler
        # is installed and injected gestures cannot send decisions or deep links.
        check('RESET', 'attention=1')
        def fixture(two):
            link.command('BEGIN 3 '+('2' if two else '1'), 'READY')
            if two:
                link.command('ROW 42 3\tStudio\tCart\tReply requested', 'ROW OK 42')
            link.command('ROW 41 8\tDesk\tRun command?\tmake test', 'ROW OK 41')
            link.command('COMMIT', 'SYNC 3')

        fixture(False)
        check('GESTURE 120 120 0 0', 'screen=request selected=41')
        fixture(True)
        check('STATUS', 'screen=request selected=41')
        check('GESTURE 120 158 0 0', 'screen=request selected=41')
        check('GESTURE 120 201 0 0', 'screen=options')
        check('GESTURE 120 143 0 0', 'screen=receipt')
        check('GESTURE 120 182 0 0', 'screen=request selected=42')
        check('GESTURE 171 47 0 0', 'screen=request selected=41')
        check('GESTURE 120 120 0 -60', 'screen=request selected=42')
        check('GESTURE 69 47 0 0', 'screen=home')
        usb.write(b'OFFLINE\n')
        check('STATUS','live=0')
        state=desktop.sample(time.time())
        link.sync(state,desktop.agents)
        check('GESTURE 120 120 0 -60', 'screen=agents')
        frame('live-agents')
        if state[1]:
            check('GESTURE 120 93 0 0', 'screen=request' if state[2] else 'screen=detail')
            frame('live-detail')
            check('GESTURE 69 47 0 0', 'screen=agents')
        check('GESTURE 142 47 0 0','screen=filters')
        check('GESTURE 120 143 0 0',f'rows={state[2]} ')
        check('GESTURE 142 47 0 0','screen=filters')
        check('GESTURE 120 193 0 0','screen=agents')
        check('GESTURE 69 47 0 0','screen=home')
        usb.write(b'OFFLINE\n')
        check('STATUS','live=0')


if __name__ == '__main__':
    main()
