#!/usr/bin/env python3
"""Interactive serial console for Pocket Sensei.

Usage:
    python tools/sensei_cli.py <port> [baud]

Example:
    python tools/sensei_cli.py COM5

Type a command (e.g. "help", "list", "show 6", "event friday") and press Enter.
Type /quit or press Ctrl+C to exit. Requires pyserial (pip install pyserial).
"""
import sys
import threading
import time

import serial


def reader(ser, stop):
    buf = b""
    while not stop.is_set():
        try:
            data = ser.read(256)
        except Exception:
            break
        if data:
            buf += data
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                print(line.decode("utf-8", errors="replace").replace("\r", ""), flush=True)


def main():
    if len(sys.argv) < 2:
        print("Usage: python tools/sensei_cli.py <port> [baud]")
        return 1
    port = sys.argv[1]
    baud = int(sys.argv[2]) if len(sys.argv) > 2 else 115200

    ser = serial.Serial()
    ser.port = port
    ser.baudrate = baud
    ser.dtr = False
    ser.rts = False
    ser.timeout = 0.2
    ser.open()

    stop = threading.Event()
    thread = threading.Thread(target=reader, args=(ser, stop), daemon=True)
    thread.start()

    print(f"Connected to {port} @ {baud}.")
    print("Type a command and press Enter ('help' for commands, /quit to exit).")
    try:
        while True:
            line = input()
            if line.strip() in ("/quit", "/exit"):
                break
            if line.strip():
                ser.write((line.strip() + "\n").encode())
    except (KeyboardInterrupt, EOFError):
        pass
    finally:
        stop.set()
        time.sleep(0.1)
        ser.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
