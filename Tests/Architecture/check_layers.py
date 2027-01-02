"""Checks the modularity rules of the specification (section 3.1).

A tier may only include headers of the tiers it is allowed to know, calls that
are specific to FreeBSD stay in Platform/FreeBSD, and the Core names neither
Steam nor Wine.
"""

import pathlib
import re
import sys

ALLOWED = {
    "Core": {"Core"},
    "Application": {"Core", "Application"},
    "Platform": {"Core", "Platform"},
    "Backends": {"Core", "Platform", "Backends"},
    "Tools/Diagnostics": {"Core", "Application", "Tools/Diagnostics"},
    "Tools/CLI": {"Core", "Application", "Platform", "Backends", "Tools/Diagnostics", "Tools/CLI"},
}
TIERS = {"Core", "Application", "Platform", "Backends", "Tools", "Tests"}
INCLUDE = re.compile(r'^\s*#\s*include\s*["<]([^">]+)[">]')
FREEBSD_ONLY = re.compile(
    r"__FreeBSD__|sysctlbyname|#\s*include\s*<(sys/(sysctl|pciio|linker|capsicum|jail|event)|dev/)"
)
CORE_FORBIDDEN = re.compile(r"steam|wine|linuxulator", re.IGNORECASE)


def component(path):
    parts = path.split("/")
    return "/".join(parts[:2]) if parts[0] == "Tools" else parts[0]


def violations(root):
    for file in sorted(root.rglob("*.[ch]pp")):
        name = file.relative_to(root).as_posix()
        owner = component(name)
        if owner not in ALLOWED:
            continue
        for number, line in enumerate(file.read_text(encoding="utf-8").splitlines(), 1):
            place = f"{name}:{number}"
            include = INCLUDE.match(line)
            if include and include.group(1).split("/")[0] in TIERS:
                target = component(include.group(1))
                if target not in ALLOWED[owner]:
                    yield f"{place}: {owner} must not depend on {target}"
            if FREEBSD_ONLY.search(line) and not name.startswith("Platform/FreeBSD/"):
                yield f"{place}: FreeBSD-specific code belongs in Platform/FreeBSD"
            if owner == "Core" and CORE_FORBIDDEN.search(line):
                yield f"{place}: the Core must not know Steam, Wine or Linuxulator"


def main():
    root = pathlib.Path(sys.argv[1])
    if not (root / "Core").is_dir():
        sys.exit(f"{root}: not the ProtonBSD source tree")
    found = list(violations(root))
    print("\n".join(found) if found else "Layer rules respected.")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
