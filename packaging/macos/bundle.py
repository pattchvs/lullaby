#!/usr/bin/env python3
"""Make the Mach-O files inside an app bundle independent of Homebrew.

Usage: bundle.py <Resources-dir> <original-prefix>

Copies every non-system library the bundle needs into Resources/lib, rewrites
the load commands to @loader_path and re-signs the files ad hoc (required on
Apple Silicon after any change).
"""
import os
import shutil
import subprocess
import sys
from pathlib import Path

SYSTEM = ("/usr/lib/", "/System/")


def run(*args):
    return subprocess.run(args, check=True, capture_output=True, text=True).stdout


def is_macho(path):
    with open(path, "rb") as stream:
        return stream.read(4) in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe")


def load_commands(path):
    """Return (dependencies, rpaths, install_id) of a Mach-O file."""
    deps, rpaths, install_id, command = [], [], None, None
    for line in run("otool", "-l", str(path)).splitlines():
        words = line.split()
        if not words:
            continue
        if words[0] == "cmd":
            command = words[1]
        elif words[0] in ("name", "path"):
            value = line.split(None, 1)[1].rsplit(" (offset", 1)[0]
            if command in ("LC_LOAD_DYLIB", "LC_LOAD_WEAK_DYLIB", "LC_REEXPORT_DYLIB"):
                deps.append(value)
            elif command == "LC_RPATH":
                rpaths.append(value)
            elif command == "LC_ID_DYLIB":
                install_id = value
    return deps, rpaths, install_id


def resolve(dep, origin, rpaths, search):
    """Find the file a load command points to, as seen from its original place."""
    def expand(text):
        return text.replace("@loader_path", str(origin.parent)).replace(
            "@executable_path", str(origin.parent))

    if dep.startswith("@rpath/"):
        candidates = [Path(expand(r)) / dep[7:] for r in rpaths]
    else:
        candidates = [Path(expand(dep))]
    candidates += [d / Path(dep).name for d in search]
    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve()
    return None


def main():
    resources = Path(sys.argv[1]).resolve()
    prefix = Path(sys.argv[2])
    libdir = resources / "lib"
    libdir.mkdir(exist_ok=True)
    search = [prefix / "lib", libdir]

    # file in the bundle -> where it came from
    queue = [(p, p) for p in resources.rglob("*")
             if p.is_file() and not p.is_symlink() and is_macho(p)]
    sources = {}  # library name in Resources/lib -> original file
    missing = []

    while queue:
        target, origin = queue.pop()
        target.chmod(target.stat().st_mode | 0o200)
        deps, rpaths, install_id = load_commands(target)
        changes = []
        for dep in deps:
            if dep.startswith(SYSTEM):
                continue
            found = resolve(dep, origin, rpaths, search)
            if found is None:
                missing.append(f"{target.relative_to(resources)}: {dep}")
                continue
            if resources in found.parents:
                copy = found
            else:
                copy = libdir / Path(dep).name
                if copy.name not in sources:
                    sources[copy.name] = found
                    if not copy.exists():
                        shutil.copy(found, copy)
                        queue.append((copy, found))
            relative = os.path.relpath(copy, target.parent)
            changes += ["-change", dep, f"@loader_path/{relative}"]
        for rpath in set(rpaths):
            changes += ["-delete_rpath", rpath]
        if install_id:
            changes += ["-id", f"@loader_path/{target.name}"]
        if changes:
            run("install_name_tool", *changes, str(target))
        run("codesign", "--force", "--sign", "-", str(target))

    if missing:
        sys.exit("Unresolved libraries:\n" + "\n".join(sorted(missing)))


if __name__ == "__main__":
    main()
