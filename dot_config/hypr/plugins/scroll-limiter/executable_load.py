#!/usr/bin/env python3
"""Build and load the local scrolling boundary plugin for the running Hyprland."""

import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile


def hyprctl(*args):
    return subprocess.check_output(["hyprctl", *args], text=True)


def main():
    source = Path(__file__).resolve().parent
    runtime = json.loads(hyprctl("-j", "version"))
    if any(plugin["name"] == "scroll-limiter" for plugin in json.loads(hyprctl("-j", "plugin", "list"))):
        return

    flags = shlex.split(subprocess.check_output(["pkg-config", "--cflags", "hyprland"], text=True))
    header_hash = json.loads(subprocess.check_output(
        ["c++", "-E", "-P", "-x", "c++", *flags, "-"],
        input="#include <hyprland/src/version.h>\nGIT_COMMIT_HASH\n", text=True).strip())
    if header_hash != runtime["commit"]:
        raise RuntimeError("Hyprland headers differ from the running compositor; restart Hyprland after the upgrade")

    sources = sorted([*source.glob("*.hpp"), *source.glob("*.cpp")], key=lambda p: p.name)
    plugin_sources = [p for p in sources if p.suffix == ".cpp" and not p.name.startswith("test_")]

    digest = hashlib.sha256(runtime["abiHash"].encode())
    for path in sources:
        digest.update(path.name.encode())
        digest.update(b"\0")
        digest.update(path.read_bytes())
    cache = Path(os.environ.get("XDG_CACHE_HOME", Path.home() / ".cache")) / "hyprland" / "scroll-limiter"
    cache.mkdir(parents=True, exist_ok=True)
    binary = cache / f"{digest.hexdigest()[:24]}.so"
    if not binary.exists():
        with tempfile.TemporaryDirectory(prefix="build-", dir=cache) as temporary:
            build = Path(temporary)
            subprocess.run(["c++", "-std=c++23", "-O2", str(source / "test_bounds.cpp"), "-o", str(build / "test")], check=True)
            subprocess.run([str(build / "test")], check=True)
            subprocess.run(["c++", "-std=c++26", "-O2", "-fPIC", "-fno-gnu-unique", "-shared", *flags,
                            *(str(p) for p in plugin_sources), "-o", str(build / "plugin.so")], check=True)
            (build / "plugin.so").replace(binary)
    subprocess.run(["hyprctl", "plugin", "load", str(binary)], check=True)
    if not any(plugin["name"] == "scroll-limiter" for plugin in json.loads(hyprctl("-j", "plugin", "list"))):
        raise RuntimeError("Hyprland did not load the limiter; check its log for the reason")


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, subprocess.SubprocessError, ValueError) as error:
        print(f"scroll-limiter: {error}", file=sys.stderr)
        sys.exit(1)
