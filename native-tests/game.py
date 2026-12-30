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
import json,hashlib
objects=json.loads((Path.home()/".local/share/PrismLauncher/assets/indexes/17.json").read_bytes())["objects"]
hashes=[h for n,h in sorted(set((v["size"],v["hash"]) for v in objects.values() if 12000<v["size"]<64000))[::42][:12]]+["29589b5f87ed335a6c7e7ee6a5775f81f97ecb84"]
with tempfile.TemporaryDirectory(dir=here) as tmp:
    root=Path(tmp);exe=root/"game-test"
    subprocess.run([link[0], *flags,"-fno-access-control", "-include","include/base.pch.hpp", "-include","include/qtcore.pch.hpp", "-include","include/qtgui.pch.hpp",str(here/"game.cpp"),"-o",exe,*libs],cwd=build,check=True)
    env=dict(os.environ,QT_QPA_PLATFORM="offscreen",HOME=tmp,XDG_RUNTIME_DIR=tmp,XDG_CONFIG_HOME=tmp,XDG_CACHE_HOME=tmp,XDG_DATA_HOME=tmp)
    (root/"hashes").write_text("\n".join(hashes))
    subprocess.run([exe,"--offline","fixture"],env=env,cwd=root,timeout=140,check=True)
    for h in hashes:assert hashlib.sha1((root/h).read_bytes()).hexdigest()==h
    print("verified",len(hashes))
