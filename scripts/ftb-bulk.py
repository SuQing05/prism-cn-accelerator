#!/usr/bin/python3
"""Optional FTB bulk cache. Only accepts verified, manifest-listed bytes."""
import hashlib, json, os, re, sys, tempfile, zipfile
from pathlib import Path
from urllib.parse import quote
import requests

base = Path.home()/".cache/prism-ftb-bulk"
base.mkdir(mode=0o700,parents=True,exist_ok=True)
data = json.load(sys.stdin)
pack,version=int(data["parent"]),int(data["id"])
name=data["name"]
items={str(Path(x["path"])/x["name"]):x for x in data["files"]
       if not x.get("serveronly") and x.get("url") and x.get("sha1")
       and x.get("hashes",{}).get("sha256")}
mc=next(x["version"] for x in data["targets"] if x["type"]=="game")
session=requests.Session()
session.headers["User-Agent"]="PrismLauncher-Local/12.0.0 (FTB archive cache)"

def get(url):
    r=session.get(url, timeout=(5,10)); r.raise_for_status();return r.json()

def download(url, target, length, sha):
    with session.get(url,stream=True,timeout=(6,12)) as r:
        r.raise_for_status(); h=hashlib.sha1(); count=0
        with tempfile.TemporaryDirectory(dir=base) as td:
            part=Path(td)/"client.zip"
            with part.open("xb") as dst:
                for block in r.iter_content(524288):
                    count+=len(block)
                    if count>length:raise ValueError("oversize")
                    dst.write(block);h.update(block)
                    print(count,length,flush=True)
            if count!=length or h.hexdigest()!=sha or not zipfile.is_zipfile(part):raise ValueError("archive mismatch")
            part.replace(target)

def archive():
    cache=base/f"{pack}-{version}.zip"
    if cache.is_file() and zipfile.is_zipfile(cache):return cache
    info=get(f"https://api.feed-the-beast.com/v1/modpacks/public/modpack/{pack}")
    pid=int(info["meta"]["curseforgeProjectId"])
    listing=get(f"https://mod.mcimirror.top/curseforge/v1/mods/{pid}/files")["data"]
    for f in listing:
        if mc not in f["gameVersions"] or not f["fileName"].lower().endswith(".zip") or "server" in f["fileName"].lower():continue
        if not re.search(r"(?<![0-9.])"+re.escape(name)+r"(?![0-9.])",f["displayName"]):continue
        fid=str(int(f["id"]));length=int(f["fileLength"])
        if not 0<length<=2*1024**3:continue
        sha=next(h["value"] for h in f["hashes"] if h["algo"]==1)
        path=f"/files/{fid[:-3]}/{int(fid[-3:])}/"+quote(f["fileName"],safe="")
        for host in ("mod.mcimirror.top","edge.forgecdn.net"):
            try:
                download("https://"+host+path,cache,length,sha);return cache
            except (requests.RequestException,ValueError):continue
    raise ValueError("no matching pack")

def unpack(src, prefix):
    # Store by digest, never by archive path. Prism checks the digest again before using it.
    with zipfile.ZipFile(src) as z:
        for key,x in items.items():
            entry=z.NameToInfo.get(prefix+key)
            if not entry or entry.file_size!=x["size"] or entry.file_size>256*1024**2:continue
            sha=x["hashes"]["sha256"]
            if not re.fullmatch("[0-9a-f]{64}",sha):continue
            content=z.read(entry)
            if hashlib.sha256(content).hexdigest()!=sha:continue
            dest=Path.cwd()/sha
            if not dest.exists():dest.write_bytes(content)

# Optional local seed for a pack previously downloaded on this machine.
seed=base/f"{pack}-{version}.prism.zip"
if seed.is_file():
    try:
        unpack(seed,".minecraft/")
        if all((Path.cwd()/x["hashes"]["sha256"]).is_file() for x in items.values() if re.fullmatch("[0-9a-f]{64}",x["hashes"]["sha256"])):
            sys.exit(0)
    except (OSError,zipfile.BadZipFile):pass
try:
    unpack(archive(),"overrides/")
except Exception as exc:
    print("Bulk cache unavailable:",type(exc).__name__,file=sys.stderr);sys.exit(1)