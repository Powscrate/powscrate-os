#!/usr/bin/env python3
"""Boot QEMU sans écran hôte ; preuve série + capture du framebuffer invité."""
import argparse
import json
import socket
import shutil
import subprocess
import time
from pathlib import Path

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument("--iso", action="store_true", help="Tester le chemin GRUB de l'ISO")
parser.add_argument("--timeout", type=int, default=120)
args = parser.parse_args()
if not shutil.which("qemu-system-x86_64"):
    parser.exit(1, "QEMU manquant : installez qemu-system-x86 pour tester le démarrage.\n")
out = root / "os/test-results" / ("iso" if args.iso else "direct")
out.mkdir(parents=True, exist_ok=True)
serial = out / "serial.log"
qmp = out / "qmp.sock"
qmp.unlink(missing_ok=True)
command = ["qemu-system-x86_64", "-m", "256M", "-smp", "1", "-vga", "std",
           "-display", "none", "-no-reboot", "-nic", "none",
           "-serial", f"file:{serial}", "-qmp", f"unix:{qmp},server=on,wait=off"]
if args.iso:
    command += ["-cdrom", str(root / "os/powscrate-os.iso"), "-boot", "d"]
else:
    command += ["-kernel", str(root / "os/bzImage"), "-initrd", str(root / "os/initramfs.cpio.gz"),
                "-append", "console=tty0 console=ttyS0,115200 panic=-1"]
started = time.monotonic()
with (out / "qemu.log").open("w") as log:
    process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT)
    try:
        while True:
            text = serial.read_text(errors="replace") if serial.exists() else ""
            if "Kernel panic" in text:
                raise RuntimeError(f"Kernel panic : consulter {serial}")
            if "POWSCRATE: desktop ready" in text:
                break
            if process.poll() is not None:
                raise RuntimeError(f"QEMU terminé ({process.returncode}), voir {out}")
            if time.monotonic() - started > args.timeout:
                raise TimeoutError(f"Bureau non démarré après {args.timeout}s, voir {serial}")
            time.sleep(0.2)
        with socket.socket(socket.AF_UNIX) as connection:
            connection.settimeout(10)
            connection.connect(str(qmp))
            stream = connection.makefile("rwb")
            json.loads(stream.readline())  # greeting

            def request(execute, arguments=None):
                message = {"execute": execute}
                if arguments:
                    message["arguments"] = arguments
                stream.write(json.dumps(message).encode() + b"\n")
                stream.flush()
                while True:
                    reply = json.loads(stream.readline())
                    if "error" in reply:
                        raise RuntimeError(str(reply))
                    if "return" in reply:
                        return reply["return"]

            request("qmp_capabilities")
            request("screendump", {"filename": str(out / "desktop.ppm")})
        elapsed = time.monotonic() - started
        assert (out / "desktop.ppm").stat().st_size > 1000
        result = {"status": "desktop-ready", "mode": "iso" if args.iso else "direct",
                  "host_elapsed_seconds": round(elapsed, 2), "guest_ram_mib": 256,
                  "note": "Temps de test TCG, pas un benchmark matériel. Entrées et applications non validées."}
        (out / "result.json").write_text(json.dumps(result, indent=2) + "\n")
        print(json.dumps(result, indent=2))
    finally:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
        qmp.unlink(missing_ok=True)
