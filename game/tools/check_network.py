"""Runs the native LAN tests as separate host and guest processes on TCP loopback.

    python game/tools/check_network.py build
"""
import argparse
import pathlib
import queue
import re
import subprocess
import sys
import tempfile
import threading
from concurrent.futures import ThreadPoolExecutor

PAIRS = [("town_network",), ("civic_network",), ("encounter", "melee"), ("encounter", "bow"), ("encounter", "shield"),
         ("encounter", "death"), ("raid",), ("raid", "--direct"), ("war_network",), ("war_network", "--settle")]
READY, LIMIT = 15, 180  # seconds
HIDDEN = {"creationflags": subprocess.CREATE_NO_WINDOW} if sys.platform == "win32" else {}


def program(build: pathlib.Path, name: str) -> pathlib.Path:
    for folder in ("bin/Release", "bin"):
        for file in (f"test_{name}.exe", f"test_{name}"):
            if (path := build / folder / file).is_file():
                return path
    sys.exit(f"There is no test_{name} in {build}. Build the project first.")


def play(build: pathlib.Path, logs: pathlib.Path, name: str, *scenario: str) -> str:
    exe = program(build, name)
    title = "-".join([name, *(part.strip("-") for part in scenario)])
    running = []

    def start(role: str, port: int, output):
        with open(logs / f"{title}-{role}.err", "wb") as errors:
            running.append(subprocess.Popen([exe, *scenario, role, str(port)], stdin=subprocess.DEVNULL, stdout=output,
                                            stderr=errors, cwd=exe.parent, **HIDDEN))
        return running[-1]

    try:
        # The system assigns a free port. The host tells which. Probing it would use up the guest's connection.
        host = start("host", 0, subprocess.PIPE)
        said = queue.Queue()

        def listen():
            with open(logs / f"{title}-host.log", "wb") as log:
                for line in host.stdout:
                    log.write(line)
                    said.put(line.decode(errors="replace"))
            said.put("")

        threading.Thread(target=listen, daemon=True).start()
        try:
            port = re.fullmatch(r"LISTENING ([1-9]\d{0,4})\s*", said.get(timeout=READY))
        except queue.Empty:
            port = None
        if not port:
            raise RuntimeError("the host did not start")
        with open(logs / f"{title}-guest.log", "wb") as output:
            guest = start("guest", int(port[1]), output)
        for role, process in ("guest", guest), ("host", host):
            if code := process.wait(LIMIT):
                raise RuntimeError(f"the {role} ended with exit code {code}")
        return f"Passed  {title}, port {port[1]}"
    except (RuntimeError, subprocess.TimeoutExpired) as error:
        lines = [f"FAILED  {title}: {error}"]
        for file in sorted(logs.glob(f"{title}-*.err")):
            lines += [f"        {line}" for line in file.read_text(errors="replace").splitlines()[-8:]]
        return "\n".join(lines)
    finally:
        for process in running:
            if process.poll() is None:
                process.kill()
                process.wait()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("build", type=pathlib.Path, help="the CMake build directory")
    build = parser.parse_args().build.resolve()
    if not build.is_dir():
        sys.exit(f"There is no directory {build}")
    logs = pathlib.Path(tempfile.mkdtemp(prefix="network-", dir=build))
    print(f"Host and guest logs in {logs}")
    with ThreadPoolExecutor(4) as pool:
        results = [pool.submit(play, build, logs, *pair) for pair in PAIRS]
        for result in results:
            print(result.result(), flush=True)
    return any(result.result().startswith("FAILED") for result in results)


if __name__ == "__main__":
    sys.exit(main())
