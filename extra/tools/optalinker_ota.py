#!/usr/bin/env python3
"""
OptaLinker OTA tool.

Build an Arduino Opta sketch and create its OTA file (.ota) in one step.

- Uses Arduino IDE 2 when it is installed (its arduino-cli, board cores and libraries),
  otherwise installs its own arduino-cli, Opta board core and libraries on first run (in its own folder).
- Compiles the sketch with OptaLinker settings (Opta, flash split 2MB M7, main core, no security).
- Compresses the binary (LZSS) and adds the OTA header (magic number, length, CRC32).

No other dependency than Python 3.8+ (or the Windows .exe built from this file).

Usage:
  Without argument: opens a small window.
  optalinker-ota SKETCH [SKETCH...] [-o OUTPUT_DIR] [-l LIBRARY_DIR] [--no-ide]
  optalinker-ota --examples [-l LIBRARY_DIR] [-o OUTPUT_DIR]
  optalinker-ota --bin firmware.bin [-o firmware.ota]

License: CERN-OHL-P-2.0 (same as OptaLinker).
LZSS encoder ported from Haruhiko Okumura's public domain lzss.c (as used by Arduino_Portenta_OTA).
"""

import argparse
import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import urllib.request
import zipfile
import zlib

TOOL_VERSION = "1.3.0"

ARDUINO_CLI_VERSION = "1.6.0"
CORE = "arduino:mbed_opta"
CORE_VERSION = "4.6.0"
FQBN = "arduino:mbed_opta:opta:split=100_0,target_core=cm7,security=none"
OPTA_MAGIC = 0x23410064  # Opta VID/PID

# ---------------------------------------------------------------------------
# LZSS encoder (byte identical to lzss.c with EI=11, EJ=4, P=1)
# ---------------------------------------------------------------------------

EI = 11
EJ = 4
P = 1
N = 1 << EI
F = (1 << EJ) + 1


def lzss_encode(data: bytes) -> bytes:
    """Compress data, same output as lzss.c encode()."""
    out = bytearray()
    bitbuf = 0
    nbits = 0

    def put(value, count):
        nonlocal bitbuf, nbits
        bitbuf = (bitbuf << count) | value
        nbits += count
        while nbits >= 8:
            nbits -= 8
            out.append((bitbuf >> nbits) & 0xFF)
        bitbuf &= (1 << nbits) - 1

    size = len(data)
    pos = 0  # next byte of data to read
    buffer = bytearray(b" " * (N - F)) + bytearray(N * 2 - (N - F))
    # initial fill
    chunk = data[pos:pos + (N * 2 - (N - F))]
    buffer[N - F:N - F + len(chunk)] = chunk
    pos += len(chunk)
    bufferend = N - F + len(chunk)
    r = N - F
    s = 0

    while r < bufferend:
        f1 = F if F <= bufferend - r else bufferend - r
        c = buffer[r]
        x = 0
        y = 1
        # Longest match in [s, r-1], the closest one (highest index) for this length.
        # A match of length L implies a match of length L-1, so binary search on length.
        if r > s and f1 >= 2:
            lo, hi = 2, f1
            best_i = -1
            best_len = 1
            while lo <= hi:
                mid = (lo + hi) // 2
                i = buffer.rfind(buffer[r:r + mid], s, r - 1 + mid)
                if i >= 0:
                    best_i, best_len = i, mid
                    lo = mid + 1
                else:
                    hi = mid - 1
            if best_i >= 0:
                x, y = best_i, best_len
        if y <= P:
            y = 1
            put(1, 1)
            put(c, 8)
        else:
            put(0, 1)
            put(x & (N - 1), EI)
            put(y - 2, EJ)
        r += y
        s += y
        if r >= N * 2 - F:
            buffer[0:N] = buffer[N:2 * N]
            bufferend -= N
            r -= N
            s -= N
            need = N * 2 - bufferend
            chunk = data[pos:pos + need]
            buffer[bufferend:bufferend + len(chunk)] = chunk
            pos += len(chunk)
            bufferend += len(chunk)

    if nbits > 0:
        out.append((bitbuf << (8 - nbits)) & 0xFF)
    return bytes(out)


def lzss_decode(data: bytes) -> bytes:
    """Decompress data, same as lzss.c decode() (used to check encoding)."""
    out = bytearray()
    buffer = bytearray(b" " * N)
    r = N - F
    bitpos = 0
    total = len(data) * 8

    def get(n):
        nonlocal bitpos
        if bitpos + n > total:
            return None
        v = 0
        for _ in range(n):
            v = (v << 1) | ((data[bitpos >> 3] >> (7 - (bitpos & 7))) & 1)
            bitpos += 1
        return v

    while True:
        c = get(1)
        if c is None:
            break
        if c:
            c = get(8)
            if c is None:
                break
            out.append(c)
            buffer[r] = c
            r = (r + 1) & (N - 1)
        else:
            i = get(EI)
            if i is None:
                break
            j = get(EJ)
            if j is None:
                break
            for k in range(j + 2):
                c = buffer[(i + k) & (N - 1)]
                out.append(c)
                buffer[r] = c
                r = (r + 1) & (N - 1)
    return bytes(out)


def make_ota(bin_data: bytes, check: bool = True) -> bytes:
    """Create OTA file content from a sketch binary (same as lzss.py + bin2ota.py OPTA)."""
    compressed = lzss_encode(bin_data)
    if check and lzss_decode(compressed)[:len(bin_data)] != bin_data:
        raise RuntimeError("LZSS check failed")
    # magic number + version (compression flag set)
    payload = OPTA_MAGIC.to_bytes(4, "little") + bytes([0, 0, 0, 0, 0, 0, 0, 0x40]) + compressed
    return len(payload).to_bytes(4, "little") + zlib.crc32(payload).to_bytes(4, "little") + payload


# ---------------------------------------------------------------------------
# arduino-cli management
# ---------------------------------------------------------------------------

def tool_home() -> str:
    if os.name == "nt":
        base = os.environ.get("LOCALAPPDATA") or os.path.expanduser("~")
        return os.path.join(base, "OptaLinkerOta")
    return os.path.join(os.path.expanduser("~"), ".local", "share", "optalinker-ota")


def _ide_cli_candidates():
    """Places where Arduino IDE 2 keeps its bundled arduino-cli."""
    sub = os.path.join("resources", "app", "lib", "backend", "resources")
    result = []
    if os.name == "nt":
        for var in ("ProgramFiles", "ProgramW6432", "ProgramFiles(x86)"):
            base = os.environ.get(var)
            if base:
                result.append(os.path.join(base, "Arduino IDE", sub, "arduino-cli.exe"))
        local = os.environ.get("LOCALAPPDATA")
        if local:
            result.append(os.path.join(local, "Programs", "Arduino IDE", sub, "arduino-cli.exe"))
    elif platform.system() == "Darwin":
        for base in ("/Applications", os.path.expanduser("~/Applications")):
            result.append(os.path.join(base, "Arduino IDE.app", "Contents", "Resources", "app", "lib", "backend", "resources", "arduino-cli"))
    else:
        for base in ("/opt/arduino-ide", "/opt/Arduino IDE", "/usr/share/arduino-ide", os.path.expanduser("~/arduino-ide")):
            result.append(os.path.join(base, sub, "arduino-cli"))
    return result


def find_arduino_ide():
    """Find Arduino IDE 2: {cli, data, user, downloads} or None.

    Folders come from the IDE configuration (~/.arduinoIDE/arduino-cli.yaml), with IDE defaults."""
    cli = next((c for c in _ide_cli_candidates() if os.path.isfile(c)), None)
    if not cli:
        return None
    if os.name == "nt":
        data = os.path.join(os.environ.get("LOCALAPPDATA") or os.path.expanduser("~"), "Arduino15")
    elif platform.system() == "Darwin":
        data = os.path.expanduser("~/Library/Arduino15")
    else:
        data = os.path.expanduser("~/.arduino15")
    dirs = {"data": data, "user": os.path.join(os.path.expanduser("~"), "Documents", "Arduino"), "downloads": None}
    config = os.path.join(os.path.expanduser("~"), ".arduinoIDE", "arduino-cli.yaml")
    if os.path.isfile(config):
        section = False
        with open(config, encoding="utf-8", errors="replace") as f:
            for line in f:
                if re.match(r"^directories:\s*$", line):
                    section = True
                    continue
                if section and re.match(r"^\S", line):
                    section = False
                m = re.match(r"^\s+(data|user|downloads):\s*(.+?)\s*$", line)
                if section and m:
                    dirs[m.group(1)] = m.group(2).strip("'\"")
    if not dirs["downloads"]:
        dirs["downloads"] = os.path.join(dirs["data"], "staging")
    dirs["cli"] = cli
    return dirs


class Builder:
    def __init__(self, log=print, use_ide=True):
        self.log = log
        self.home = tool_home()
        self.ide = find_arduino_ide() if use_ide else None
        self.env = dict(os.environ)
        if self.ide:
            self.cli = self.ide["cli"]
            data, downloads, user = self.ide["data"], self.ide["downloads"], self.ide["user"]
        else:
            self.cli = os.path.join(self.home, "arduino-cli.exe" if os.name == "nt" else "arduino-cli")
            data = os.path.join(self.home, "data")
            downloads = os.path.join(self.home, "staging")
            user = os.path.join(self.home, "user")
        self.env["ARDUINO_DIRECTORIES_DATA"] = data
        self.env["ARDUINO_DIRECTORIES_DOWNLOADS"] = downloads
        self.env["ARDUINO_DIRECTORIES_USER"] = user
        self.env["ARDUINO_UPDATER_ENABLE_NOTIFICATION"] = "false"
        if self.ide:
            self.log("Using Arduino IDE: " + self.cli)
            self.log("  boards: %s, libraries: %s" % (data, os.path.join(user, "libraries")))
        else:
            self.log("Using OptaLinker OTA environment: " + self.home)

    def run(self, args, check=True):
        self.log("> arduino-cli " + " ".join(args))
        kwargs = {}
        if os.name == "nt":
            kwargs["creationflags"] = 0x08000000  # CREATE_NO_WINDOW
        proc = subprocess.Popen([self.cli] + args, env=self.env, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", **kwargs)
        lines = []
        for line in proc.stdout:
            line = line.rstrip()
            # skip download progress lines
            if line and "%" not in line:
                self.log(line)
            lines.append(line)
        proc.wait()
        if check and proc.returncode != 0:
            raise RuntimeError("arduino-cli failed (" + " ".join(args[:2]) + ")")
        return proc.returncode, lines

    def install_cli(self):
        if self.ide or os.path.isfile(self.cli):
            return
        os.makedirs(self.home, exist_ok=True)
        system = platform.system()
        if system == "Windows":
            name = "arduino-cli_%s_Windows_64bit.zip" % ARDUINO_CLI_VERSION
        elif system == "Darwin":
            name = "arduino-cli_%s_macOS_64bit.tar.gz" % ARDUINO_CLI_VERSION
        else:
            name = "arduino-cli_%s_Linux_64bit.tar.gz" % ARDUINO_CLI_VERSION
        url = "https://downloads.arduino.cc/arduino-cli/" + name
        self.log("Downloading " + url)
        with tempfile.TemporaryDirectory() as tmp:
            archive = os.path.join(tmp, name)
            urllib.request.urlretrieve(url, archive)
            exe = os.path.basename(self.cli)
            if name.endswith(".zip"):
                with zipfile.ZipFile(archive) as z:
                    with z.open(exe) as src, open(self.cli, "wb") as dst:
                        shutil.copyfileobj(src, dst)
            else:
                with tarfile.open(archive) as t:
                    member = t.getmember(exe)
                    with t.extractfile(member) as src, open(self.cli, "wb") as dst:
                        shutil.copyfileobj(src, dst)
                os.chmod(self.cli, 0o755)
        self.log("arduino-cli %s installed in %s" % (ARDUINO_CLI_VERSION, self.home))

    def install_core(self):
        _, lines = self.run(["core", "list"], check=False)
        for line in lines:
            parts = line.split()
            if len(parts) >= 2 and parts[0] == CORE:
                if parts[1] == CORE_VERSION:
                    return
                if self.ide:
                    # Keep the board core version of Arduino IDE, do not change user installation
                    self.log("WARNING: Arduino IDE has %s %s, OptaLinker is tested with %s" % (CORE, parts[1], CORE_VERSION))
                    return
        if self.ide:
            self.log("Installing %s %s in Arduino IDE" % (CORE, CORE_VERSION))
        self.run(["core", "update-index"])
        self.run(["core", "install", "%s@%s" % (CORE, CORE_VERSION)])

    def install_libraries(self, library_dir):
        wanted = read_depends(library_dir)
        if not wanted:
            return
        _, lines = self.run(["lib", "list"], check=False)
        installed = set()
        for line in lines:
            m = re.match(r"^(\S+)\s+(\d[\w.\-]*)", line)
            if m:
                installed.add((m.group(1).lower(), m.group(2)))
        missing = []
        for name, version in wanted:
            key = name.replace(" ", "_").lower()
            present = [v for k, v in installed if k == key]
            if version is None:
                if not present:
                    missing.append(name)
            elif version not in present:
                if self.ide and present:
                    # Keep the library version of Arduino IDE, do not change user installation
                    self.log("WARNING: Arduino IDE has %s %s, OptaLinker is tested with %s" % (name, present[0], version))
                else:
                    missing.append("%s@%s" % (name, version))
        if missing:
            if self.ide:
                self.log("Installing missing libraries in Arduino IDE: " + ", ".join(missing))
            self.run(["lib", "update-index"])
            self.run(["lib", "install"] + missing)

    def setup(self, library_dir):
        self.install_cli()
        self.install_core()
        self.install_libraries(library_dir)

    def update_index(self):
        """Refresh boards and libraries index once a day (to know newer versions), never fails."""
        stamp = os.path.join(self.home, "index-update")
        try:
            if time.time() - os.path.getmtime(stamp) < 86400:
                return
        except OSError:
            pass
        rc1, _ = self.run(["core", "update-index"], check=False)
        rc2, _ = self.run(["lib", "update-index"], check=False)
        if rc1 == 0 and rc2 == 0:
            os.makedirs(self.home, exist_ok=True)
            with open(stamp, "w") as f:
                f.write(time.strftime("%Y-%m-%d %H:%M:%S"))

    def check_updates(self, library_dir):
        """Return newer versions than OptaLinker tested ones: [(name, tested, newer, installed or None)]."""
        self.update_index()
        result = []
        _, lines = self.run(["core", "list"], check=False)
        for line in lines:
            parts = line.split()
            if len(parts) >= 3 and parts[0] == CORE:
                newer = newest(parts[1], parts[2])
                if version_key(newer) > version_key(CORE_VERSION):
                    result.append((CORE, CORE_VERSION, newer, parts[1]))
        wanted = [(n, v) for n, v in read_depends(library_dir) if v]
        if wanted:
            _, lines = self.run(["lib", "list"], check=False)
            libs = {}
            for line in lines:
                parts = line.split()
                if len(parts) >= 3 and re.match(r"^\d", parts[1]):
                    libs[parts[0].lower()] = (parts[1], parts[2])
            for name, version in wanted:
                info = libs.get(name.replace(" ", "_").lower())
                installed, available = info if info else (None, None)
                # newer version may also exist in index for libraries not installed (own environment always has them)
                newer = newest(installed or "0", available or "-")
                if version_key(newer) > version_key(version):
                    result.append((name, version, newer, installed))
        return result

    def compile(self, sketch, library_dir, build_dir):
        args = ["compile", "-b", FQBN, "--build-path", build_dir]
        if library_dir:
            args += ["--library", library_dir]
        args.append(sketch)
        self.run(args)
        name = os.path.basename(os.path.normpath(sketch))
        binary = os.path.join(build_dir, name + ".ino.bin")
        if not os.path.isfile(binary):
            raise RuntimeError("Binary not found: " + binary)
        return binary


def version_key(version):
    """Comparable key of a version string: '1.10.2' > '1.9.0'. Unknown parts count as 0."""
    return tuple(int(x) if x.isdigit() else 0 for x in re.split(r"[.\-+]", version or "0"))


def newest(*versions):
    """Newest of version strings, '-' (none) ignored."""
    found = [v for v in versions if v and v != "-" and re.match(r"^\d", v)]
    return max(found, key=version_key) if found else "0"


def format_updates(updates):
    lines = []
    for name, tested, newer, installed in updates:
        line = "  %s %s (OptaLinker is tested with %s" % (name, newer, tested)
        if installed and installed != tested:
            line += ", %s installed and used" % installed
        lines.append(line + ")")
    return lines


def read_firmware_version(library_dir):
    """Read OptaLinker version (firmware version) from library source, as a number: 1.4.1 = 10401. 0 if not found."""
    if not library_dir:
        return 0
    path = os.path.join(library_dir, "src", "OptaLinker.h")
    if not os.path.isfile(path):
        return 0
    with open(path, encoding="utf-8", errors="replace") as f:
        m = re.search(r"OptaLinkerVersion\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)", f.read())
    if not m:
        return 0
    return int(m.group(1)) * 10000 + int(m.group(2)) * 100 + int(m.group(3))


def write_version_file(ota_path, ota_data, version):
    """Write the version file next to the OTA file: firmware.json for firmware.ota, read by OptaLinker."""
    content = {"sha256": hashlib.sha256(ota_data).hexdigest()}
    if version > 0:
        content = {"version": version, "sha256": content["sha256"]}
    target = os.path.splitext(ota_path)[0] + ".json"
    with open(target, "w", encoding="utf-8") as f:
        json.dump(content, f)
    return target


def read_depends(library_dir):
    """Read 'depends' of library.properties: [(name, version or None)]."""
    if not library_dir:
        return []
    path = os.path.join(library_dir, "library.properties")
    if not os.path.isfile(path):
        return []
    result = []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("depends="):
                for item in line[len("depends="):].split(","):
                    item = item.strip()
                    if not item:
                        continue
                    m = re.match(r"^(.+?)\s*\(\s*=\s*([^)]+)\)$", item)
                    if m:
                        result.append((m.group(1).strip(), m.group(2).strip()))
                    else:
                        result.append((item, None))
    return result


def find_library_dir(start):
    """Find OptaLinker library folder (with library.properties) from a path, going up."""
    path = os.path.abspath(start)
    if os.path.isfile(path):
        path = os.path.dirname(path)
    while True:
        props = os.path.join(path, "library.properties")
        if os.path.isfile(props):
            with open(props, encoding="utf-8", errors="replace") as f:
                if "OptaLinker" in f.read().replace(" ", ""):
                    return path
        parent = os.path.dirname(path)
        if parent == path:
            return None
        path = parent


def sketch_dir(sketch):
    sketch = os.path.abspath(sketch)
    if os.path.isfile(sketch):
        sketch = os.path.dirname(sketch)
    return sketch


def build_ota(sketches, library_dir=None, output_dir=None, log=print, use_ide=True, updates=None):
    """Compile sketches and create their .ota files. Return list of created files.

    Newer versions of board core and libraries are added to updates list if given."""
    created = []
    builder = Builder(log, use_ide)
    if not library_dir and sketches:
        library_dir = find_library_dir(sketches[0])
    if library_dir:
        log("OptaLinker library: " + library_dir)
    builder.setup(library_dir)
    firmware_version = read_firmware_version(library_dir)
    if firmware_version:
        log("Firmware version: %d" % firmware_version)
    for sketch in sketches:
        sketch = sketch_dir(sketch)
        name = os.path.basename(sketch)
        log("== " + name)
        build_dir = os.path.join(builder.home, "build", name)
        binary = builder.compile(sketch, library_dir, build_dir)
        with open(binary, "rb") as f:
            bin_data = f.read()
        log("Creating OTA file...")
        ota = make_ota(bin_data)
        out_dir = output_dir or sketch
        os.makedirs(out_dir, exist_ok=True)
        target = os.path.join(out_dir, name + ".ota")
        with open(target, "wb") as f:
            f.write(ota)
        json_file = write_version_file(target, ota, firmware_version)
        log("%s: %d bytes -> %s (%d bytes) + %s" % (name, len(bin_data), target, len(ota), os.path.basename(json_file)))
        created.append(target)
    try:
        found = builder.check_updates(library_dir)
    except Exception as e:  # informative only, never fail a build for it
        log("Could not check newer versions: %s" % e)
        found = []
    if found:
        log("Newer versions available:")
        for line in format_updates(found):
            log(line)
    else:
        log("Board core and libraries are up to date with OptaLinker tested versions.")
    if updates is not None:
        updates.extend(found)
    return created


def examples_of(library_dir):
    base = os.path.join(library_dir, "examples")
    return [os.path.join(base, d) for d in sorted(os.listdir(base))
            if os.path.isfile(os.path.join(base, d, d + ".ino"))]


# ---------------------------------------------------------------------------
# Window
# ---------------------------------------------------------------------------

def gui():
    import tkinter as tk
    from tkinter import filedialog, messagebox, scrolledtext

    root = tk.Tk()
    root.title("OptaLinker OTA " + TOOL_VERSION)
    root.geometry("760x520")

    here = os.path.dirname(os.path.abspath(sys.executable if getattr(sys, "frozen", False) else __file__))
    default_lib = find_library_dir(here) or ""

    sketch_var = tk.StringVar()
    lib_var = tk.StringVar(value=default_lib)
    out_var = tk.StringVar()
    ide = find_arduino_ide()
    ide_var = tk.BooleanVar(value=ide is not None)

    def row(label, var, command, r):
        tk.Label(root, text=label).grid(row=r, column=0, sticky="w", padx=6, pady=4)
        tk.Entry(root, textvariable=var).grid(row=r, column=1, sticky="we", padx=6)
        tk.Button(root, text="...", width=4, command=command).grid(row=r, column=2, padx=6)

    def pick_sketch():
        path = filedialog.askopenfilename(title="Sketch (.ino)", filetypes=[("Arduino sketch", "*.ino")])
        if path:
            sketch_var.set(path)
            if not lib_var.get():
                lib_var.set(find_library_dir(path) or "")

    def pick_lib():
        path = filedialog.askdirectory(title="OptaLinker library folder")
        if path:
            lib_var.set(path)

    def pick_out():
        path = filedialog.askdirectory(title="Output folder")
        if path:
            out_var.set(path)

    row("Sketch (.ino)", sketch_var, pick_sketch, 0)
    row("OptaLinker library", lib_var, pick_lib, 1)
    row("Output folder (empty = sketch folder)", out_var, pick_out, 2)
    ide_check = tk.Checkbutton(root, text="Use Arduino IDE (boards and libraries)" if ide else "Arduino IDE not found", variable=ide_var)
    if not ide:
        ide_check.configure(state="disabled")
    ide_check.grid(row=5, column=0, columnspan=3, sticky="w", padx=6)
    root.columnconfigure(1, weight=1)

    logbox = scrolledtext.ScrolledText(root, height=20, state="disabled", font=("Consolas", 9))
    logbox.grid(row=4, column=0, columnspan=3, sticky="nsew", padx=6, pady=6)
    root.rowconfigure(4, weight=1)

    def log(text):
        def append():
            logbox.configure(state="normal")
            logbox.insert("end", text + "\n")
            logbox.see("end")
            logbox.configure(state="disabled")
        root.after(0, append)

    buttons = tk.Frame(root)
    buttons.grid(row=3, column=0, columnspan=3, sticky="w", padx=6)

    def start(sketches):
        lib = lib_var.get() or None
        out = out_var.get() or None
        for b in buttons.winfo_children():
            b.configure(state="disabled")
        ide_check.configure(state="disabled")

        def work():
            try:
                updates = []
                files = build_ota(sketches, lib, out, log, ide_var.get(), updates)
                log("Done: %d OTA file(s)" % len(files))
                text = "Done:\n" + "\n".join(files)
                if updates:
                    text += "\n\nNewer versions available:\n" + "\n".join(format_updates(updates))
                root.after(0, lambda: messagebox.showinfo("OptaLinker OTA", text))
            except Exception as e:
                log("ERROR: %s" % e)
                root.after(0, lambda: messagebox.showerror("OptaLinker OTA", str(e)))
            finally:
                root.after(0, lambda: [b.configure(state="normal") for b in buttons.winfo_children()])
                if ide:
                    root.after(0, lambda: ide_check.configure(state="normal"))

        threading.Thread(target=work, daemon=True).start()

    def build_one():
        if not sketch_var.get():
            messagebox.showwarning("OptaLinker OTA", "Choose a sketch first")
            return
        start([sketch_var.get()])

    def build_examples():
        lib = lib_var.get()
        if not lib or not os.path.isdir(os.path.join(lib, "examples")):
            messagebox.showwarning("OptaLinker OTA", "Choose OptaLinker library folder first")
            return
        start(examples_of(lib))

    tk.Button(buttons, text="Build sketch OTA", command=build_one).pack(side="left", padx=4, pady=4)
    tk.Button(buttons, text="Build all examples OTA", command=build_examples).pack(side="left", padx=4, pady=4)

    if ide:
        log("Arduino IDE found: " + ide["cli"])
        log("Its board cores and libraries are used (missing ones are installed in Arduino IDE).")
        log("Uncheck \"Use Arduino IDE\" to use OptaLinker OTA own environment instead (%s)." % tool_home())
    else:
        log("Arduino IDE not found. First build downloads arduino-cli, Opta core %s and libraries" % CORE_VERSION)
        log("(a few hundred MB) into %s, next builds reuse them." % tool_home())
    root.mainloop()


# ---------------------------------------------------------------------------
# Command line
# ---------------------------------------------------------------------------

def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if not argv:
        try:
            gui()
            return 0
        except ImportError:
            pass  # no tkinter: fall back to command line help

    parser = argparse.ArgumentParser(prog="optalinker-ota", description="Build Arduino Opta sketches and create their OTA files.")
    parser.add_argument("sketch", nargs="*", help="sketch folder or .ino file")
    parser.add_argument("-l", "--library", help="OptaLinker library folder (default: found from sketch path)")
    parser.add_argument("-o", "--output", help="output folder (default: sketch folder), or output file with --bin")
    parser.add_argument("--examples", action="store_true", help="build all OptaLinker examples")
    parser.add_argument("--no-ide", action="store_true", help="do not use Arduino IDE, use OptaLinker OTA own environment")
    parser.add_argument("--bin", help="only convert an existing .bin to .ota (no compilation)")
    parser.add_argument("--version", action="version", version="%(prog)s " + TOOL_VERSION)
    args = parser.parse_args(argv)

    try:
        if args.bin:
            with open(args.bin, "rb") as f:
                bin_data = f.read()
            target = args.output or os.path.splitext(args.bin)[0].replace(".ino", "") + ".ota"
            ota = make_ota(bin_data)
            with open(target, "wb") as f:
                f.write(ota)
            # Firmware version is the OptaLinker version of the library given with --library
            json_file = write_version_file(target, ota, read_firmware_version(args.library))
            print("%s -> %s + %s" % (args.bin, target, os.path.basename(json_file)))
            return 0

        sketches = list(args.sketch)
        library = args.library
        if args.examples:
            library = library or find_library_dir(os.path.dirname(os.path.abspath(sys.executable if getattr(sys, "frozen", False) else __file__))) or find_library_dir(os.getcwd())
            if not library:
                parser.error("OptaLinker library folder not found, use --library")
            sketches += examples_of(library)
        if not sketches:
            parser.error("no sketch given")
        build_ota(sketches, library, args.output, use_ide=not args.no_ide)
        return 0
    except Exception as e:
        print("ERROR: %s" % e, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
