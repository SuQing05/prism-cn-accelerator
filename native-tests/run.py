#!/usr/bin/env python3
"""Compile only the offline MCIM driver against an already-built Prism 12 archive."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

here = Path(__file__).resolve().parent
build = here.parent / "prism-native-build" / "launcher"
cmake = build / "CMakeFiles"
flags = []
for line in (cmake / "Launcher_logic.dir/flags.make").read_text().splitlines():
    name, _, value = line.partition(" = ")
    if name in {"CXX_DEFINES", "CXX_INCLUDES", "CXX_FLAGS"}:
        flags.extend(shlex.split(value))
link = shlex.split((cmake / "PrismLauncher.dir/link.txt").read_text())
libs = link[link.index("libLauncher_logic.a"):]
if not (build / libs[0]).is_file():
    raise SystemExit("Build PrismLauncher first: missing libLauncher_logic.a")

cases = ("hit", "forge", "corrupt", "timeout", "http204", "both-corrupt",
         "none", "empty", "query", "disabled", "cancel", "game-429", "game-reverse",
         "game-corrupt", "game-lib", "game-query", "game-hit", "game-both-limited")
failures = []
with tempfile.TemporaryDirectory(dir=here) as tmp:
    exe = Path(tmp) / "mcim-test"
    # Do not replay the generated -o or linker dependency-file flags.
    subprocess.run([link[0], *flags, "-fno-access-control", "-include", "include/base.pch.hpp",
                    "-include", "include/qtcore.pch.hpp", "-include", "include/qtgui.pch.hpp",
                    str(here / "mcim.cpp"), "-o", exe, *libs], cwd=build, check=True,
                   env=dict(os.environ, TMPDIR=tmp))
    # A separate process per scenario isolates the thread-local mirror cooldown.
    for case in cases:
        root = Path(tmp) / case
        root.mkdir(mode=0o700)
        env = dict(os.environ, TEST_CASE=case, QT_QPA_PLATFORM="offscreen",
                   HOME=str(root), TMPDIR=str(root), XDG_RUNTIME_DIR=str(root),
                   XDG_DATA_HOME=str(root), XDG_CACHE_HOME=str(root), XDG_CONFIG_HOME=str(root))
        env.pop("PRISM_NO_MCIM", None)
        if case == "disabled":
            env["PRISM_NO_MCIM"] = "1"
        result = subprocess.run([exe, "--offline", "fixture"], cwd=root, env=env, timeout=15,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        print("FAIL" if result.returncode else "PASS", case, flush=True)
        if result.returncode:
            print(result.returncode, result.stdout)
            failures.append(case)
if failures:
    raise SystemExit("Failed: " + ", ".join(failures))
print(f"All {len(cases)} MCIM tests passed")
