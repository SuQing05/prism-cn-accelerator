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
import json, requests, hashlib
with tempfile.TemporaryDirectory(dir=here) as tmp:
    root=Path(tmp);exe=root/"ftb-test"
    subprocess.run([link[0], *flags,"-fno-access-control", "-include","include/base.pch.hpp", "-include","include/qtcore.pch.hpp", "-include","include/qtgui.pch.hpp",str(here/"ftb.cpp"),"-o",exe,*libs],cwd=build,check=True)
    (root/"ftb-bulk.py").symlink_to(here.parent/"prism-native-12/ftb-bulk.py")
    (root/".cache").mkdir();(root/".cache/prism-ftb-bulk").symlink_to(Path.home()/".cache/prism-ftb-bulk")
    d=requests.get("https://api.feed-the-beast.com/v1/modpacks/public/modpack/130/100694",timeout=15).json()
    d["files"]=[x for x in d["files"] if not x["serveronly"]]
    (root/"manifest.json").write_text(json.dumps(d))
    env=dict(os.environ,QT_QPA_PLATFORM="offscreen",HOME=tmp,XDG_RUNTIME_DIR=tmp,XDG_CONFIG_HOME=tmp,XDG_CACHE_HOME=tmp,XDG_DATA_HOME=tmp)
    subprocess.run([exe,"--offline","fixture"],env=env,cwd=root,timeout=450,check=True)
    for x in d["files"]:
        p=root/".minecraft"/x["path"].replace("!","-")/x["name"].replace("!","-");assert hashlib.sha256(p.read_bytes()).hexdigest()==x["hashes"]["sha256"],p
    print("verified",len(d["files"]))
