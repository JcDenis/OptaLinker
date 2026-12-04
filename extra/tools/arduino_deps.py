#!/usr/bin/env python3
"""
Check newer versions of OptaLinker Arduino dependencies (like Dependabot, for Arduino).

Compares versions of:
- libraries in library.properties `depends` (Arduino library index)
- board core arduino:mbed_opta (CORE_VERSION of extra/tools/optalinker_ota.py, Arduino boards index)

Usage (from repository root):
  python extra/tools/arduino_deps.py                 print newer versions
  python extra/tools/arduino_deps.py --write         also update versions in repository files
  python extra/tools/arduino_deps.py --report r.md   write a markdown report (pull request body)

Exit code 0. With GITHUB_OUTPUT, sets output `changed` (true/false) and `core` (core version to use).
"""

import argparse
import gzip
import json
import os
import re
import sys
import urllib.request

LIBRARY_INDEX = "https://downloads.arduino.cc/libraries/library_index.json.gz"
PACKAGE_INDEX = "https://downloads.arduino.cc/packages/package_index.json"
CORE_PACKAGER = "arduino"
CORE_ARCH = "mbed_opta"

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
PROPERTIES = os.path.join(ROOT, "library.properties")
TOOL = os.path.join(ROOT, "extra", "tools", "optalinker_ota.py")


def version_key(version):
    return tuple(int(x) if x.isdigit() else 0 for x in re.split(r"[.\-+]", version))


def is_release(version):
    """Stable version only (no beta, rc...)."""
    return re.match(r"^\d+(\.\d+)*$", version) is not None


def newest(versions):
    stable = [v for v in versions if is_release(v)]
    return max(stable, key=version_key) if stable else None


def download(url):
    req = urllib.request.Request(url, headers={"User-Agent": "OptaLinker-deps-check"})
    with urllib.request.urlopen(req, timeout=120) as r:
        data = r.read()
    if url.endswith(".gz"):
        data = gzip.decompress(data)
    return json.loads(data)


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def write(path, content):
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(content)


def read_depends():
    m = re.search(r"^depends=(.*)$", read(PROPERTIES), re.M)
    result = []
    for item in m.group(1).split(","):
        d = re.match(r"^\s*(.+?)\s*\(\s*=\s*([^)]+?)\s*\)\s*$", item)
        if d:
            result.append((d.group(1), d.group(2)))
    return result


def read_core_version():
    return re.search(r'^CORE_VERSION = "([^"]+)"', read(TOOL), re.M).group(1)


def check():
    """Return [(kind, name, current, newer)]."""
    updates = []

    libs = {}
    for lib in download(LIBRARY_INDEX)["libraries"]:
        libs.setdefault(lib["name"].lower(), []).append(lib["version"])
    for name, current in read_depends():
        latest = newest(libs.get(name.lower(), []))
        if latest is None:
            print("WARNING: library %s not found in Arduino index" % name, file=sys.stderr)
        elif version_key(latest) > version_key(current):
            updates.append(("library", name, current, latest))

    core = read_core_version()
    versions = []
    for package in download(PACKAGE_INDEX)["packages"]:
        if package["name"] == CORE_PACKAGER:
            versions = [p["version"] for p in package["platforms"] if p["architecture"] == CORE_ARCH]
    latest = newest(versions)
    if latest and version_key(latest) > version_key(core):
        updates.append(("core", "%s:%s" % (CORE_PACKAGER, CORE_ARCH), core, latest))
    return updates


def sub(path, pattern, repl, flags=0):
    """Regex replace in a file (if the file exists), keep line endings."""
    if not os.path.isfile(path):
        return
    content = read(path)
    new = re.sub(pattern, repl, content, flags=flags)
    if new != content:
        write(path, new)


def apply(updates):
    for kind, name, current, newer in updates:
        if kind == "library":
            # library.properties: Name (=x.y.z)
            sub(PROPERTIES, r"(\b%s\s*\(\s*=\s*)%s(\s*\))" % (re.escape(name), re.escape(current)),
                r"\g<1>%s\g<2>" % newer, re.I)
            # docs: "* Name 1.2.3" or "* Name (Author) 1.2.3"
            sub(os.path.join(ROOT, "docs", "getting-started.md"),
                r"(\*\s+%s(?:\s+\([^)]*\))?\s+)%s\b" % (re.escape(name), re.escape(current)),
                r"\g<1>%s" % newer, re.I)
        else:
            v = re.escape(current)
            sub(TOOL, r'^(CORE_VERSION = ")%s(")' % v, r"\g<1>%s\g<2>" % newer, re.M)
            sub(os.path.join(ROOT, "README.md"), r"(Opta Boards` __)%s(__)" % v, r"\g<1>%s\g<2>" % newer)
            sub(os.path.join(ROOT, "docs", "getting-started.md"), r"(Opta Boards` version )%s\b" % v, r"\g<1>%s" % newer)
            sub(os.path.join(ROOT, "extra", "tools", "README.md"), r"(core |Opta Boards` )%s\b" % v, r"\g<1>%s" % newer)


def report(updates):
    lines = ["Newer versions of OptaLinker Arduino dependencies are available:", "",
             "| Type | Name | Current | New |", "| --- | --- | --- | --- |"]
    for kind, name, current, newer in updates:
        lines.append("| %s | %s | %s | %s |" % (kind, name, current, newer))
    lines += ["", "Versions are updated in `library.properties`, OTA tool (core) and documentation.", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Check newer versions of OptaLinker Arduino dependencies.")
    parser.add_argument("--write", action="store_true", help="update versions in repository files")
    parser.add_argument("--report", help="write a markdown report to this file")
    args = parser.parse_args()

    updates = check()
    if updates:
        for kind, name, current, newer in updates:
            print("%s %s: %s -> %s" % (kind, name, current, newer))
    else:
        print("All dependencies are up to date.")
    if args.write and updates:
        apply(updates)
    if args.report:
        write(args.report, report(updates) if updates else "All dependencies are up to date.\n")
    output = os.environ.get("GITHUB_OUTPUT")
    if output:
        with open(output, "a", encoding="utf-8") as f:
            f.write("changed=%s\n" % ("true" if updates else "false"))
            f.write("core=%s\n" % read_core_version())
    return 0


if __name__ == "__main__":
    sys.exit(main())
