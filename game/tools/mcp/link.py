"""Local-only, single-player-view transport for the opt-in --mcp game window."""
from __future__ import annotations

import errno
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import threading
import time
import zlib

WINDOWS = sys.platform == "win32"
if WINDOWS:
    import pywintypes
    import win32file
    import winerror
    import win32pipe

REPLY_LIMIT = 128 * 1024 * 1024 + 8


def png(frame: bytes) -> bytes:
    width, height = struct.unpack_from('<II', frame)
    pitch = width * 4
    if not width or not height or len(frame) != 8 + height * pitch:
        raise ValueError("Invalid RGBA reply")

    def chunk(name, data):
        return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))

    pixels = b''.join(b'\0' + frame[i:i + pitch] for i in range(8, len(frame), pitch))
    header = struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0)
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(pixels, 2)) + chunk(b'IEND', b'')


class Game:
    def __init__(self):
        self.pid = 0
        self.exe: Path | None = None
        self.lock = threading.RLock()
        self.process: subprocess.Popen | None = None
        self.hidden = False

    def start(self, args: list[str]) -> dict:
        with self.lock:
            if self.exe is None or not self.exe.is_file():
                raise ValueError("Set --exe to the trusted HearthAndLevy program in the server configuration")
            if self.process and self.process.poll() is None:
                raise ValueError("A game launched by this server is already running")
            self.process = subprocess.Popen(
                [str(self.exe), '--screen', 'town', '--mcp', *args], cwd=self.exe.parent,
                stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                creationflags=subprocess.CREATE_NO_WINDOW if WINDOWS else 0)
            self.pid = self.process.pid
            self.hidden = '--hidden' in args
            try:
                return self.command("state", timeout=300)
            except RuntimeError as exc:
                if self.ended():
                    raise
                raise TimeoutError("The game is still preparing its world. Call game_state in a minute.") from exc

    def stop(self) -> dict:
        with self.lock:
            if not self.process or self.process.poll() is not None:
                raise ValueError("No game launched by this server is running")
            try:
                self.pid = self.process.pid
                self.command("quit")
                self.process.wait(15)
            except (OSError, EOFError, RuntimeError, ValueError, subprocess.TimeoutExpired):
                self.process.kill()
                self.process.wait(15)
            return {"closed": True, "status": self.process.returncode}

    def abandon(self) -> None:
        """A game without a window must not outlive the server that controls it."""
        if self.hidden and self.process and self.process.poll() is None:
            self.stop()

    def exchange(self, *args, timeout=6) -> bytes:
        if self.pid <= 0:
            raise ValueError("Start a town or attach to a game started with --mcp")
        payload = ' '.join(map(str, args)).encode('ascii')
        if len(payload) > 4096:
            raise ValueError("Request too large")
        deadline = time.monotonic() + timeout
        return self.through_pipe(payload, deadline) if WINDOWS else self.through_socket(payload, deadline)

    def ended(self) -> bool:
        return bool(self.process and self.pid == self.process.pid and self.process.poll() is not None)

    def through_socket(self, payload: bytes, deadline: float) -> bytes:
        path = f"{os.environ.get('XDG_RUNTIME_DIR') or '/tmp'}/hearth-and-levy-{self.pid}.sock"
        while True:
            link = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            try:
                link.connect(path)
                break
            except OSError as exc:
                link.close()
                if self.ended():
                    raise RuntimeError(f"Game exited with status {self.process.returncode}") from exc
                if exc.errno not in (errno.ENOENT, errno.ECONNREFUSED, errno.EAGAIN) or time.monotonic() > deadline:
                    raise RuntimeError(f"No available --mcp town for PID {self.pid} ({exc.strerror})") from exc
                time.sleep(.012)

        def read(count: int) -> bytes:
            parts = bytearray()
            while len(parts) < count:
                # As on Windows, a slow frame must never repeat an order.
                link.settimeout(max(.01, deadline - time.monotonic()))
                try:
                    data = link.recv(min(count - len(parts), 1024 * 1024))
                except TimeoutError as exc:
                    raise TimeoutError("The game has not replied. Inspect state before repeating this action.") from exc
                if not data:
                    raise EOFError("Incomplete game response")
                parts += data
            return bytes(parts)

        with link:
            link.sendall(struct.pack('<I', len(payload)) + payload)
            length = struct.unpack('<I', read(4))[0]
            if length > REPLY_LIMIT:
                raise ValueError("Reply too large")
            return read(length)

    def through_pipe(self, payload: bytes, deadline: float) -> bytes:
        pipe = rf'\\.\pipe\hearth-and-levy-{self.pid}'
        while True:
            try:
                handle = win32file.CreateFile(pipe, win32file.GENERIC_READ | win32file.GENERIC_WRITE,
                                               0, None, win32file.OPEN_EXISTING, 0, None)
                break
            except pywintypes.error as exc:
                if self.ended():
                    raise RuntimeError(f"Game exited with status {self.process.returncode}") from exc
                if exc.winerror not in (2, 231) or time.monotonic() > deadline:
                    raise RuntimeError(f"No available --mcp town for PID {self.pid} ({exc.winerror})") from exc
                time.sleep(.012)
        try:
            win32file.WriteFile(handle, payload)
            # The renderer is asynchronous. A short timeout must never
            # repeat an order after a slow frame or a shader compilation.
            while win32pipe.PeekNamedPipe(handle, 0)[1] < 4:
                if time.monotonic() > deadline:
                    raise TimeoutError("The game has not replied. Inspect state before repeating this action.")
                time.sleep(.004)
            length = struct.unpack('<I', win32file.ReadFile(handle, 4)[1])[0]
            if length > REPLY_LIMIT:
                raise ValueError("Reply too large")
            parts = []
            while length:
                data = win32file.ReadFile(handle, min(length, 1024 * 1024))[1]
                if not data:
                    raise EOFError("Incomplete game response")
                parts.append(data)
                length -= len(data)
            # Quit can close the native endpoint after the full reply is in
            # our hands. Only the final acknowledgement is then redundant.
            try:
                win32file.WriteFile(handle, b'.')
            except pywintypes.error as exc:
                if exc.winerror not in (winerror.ERROR_BROKEN_PIPE, winerror.ERROR_NO_DATA):
                    raise
            return b''.join(parts)
        finally:
            handle.Close()

    def command(self, *args, **options) -> dict:
        with self.lock:
            result = json.loads(self.exchange(*args, **options))
            if 'error' in result:
                raise ValueError(result['error'])
            return result

    def frame(self) -> bytes:
        with self.lock:
            reply = self.exchange("frame", timeout=12)
            if reply.startswith(b'{"error":'):
                raise ValueError(json.loads(reply)['error'])
            return png(reply)
