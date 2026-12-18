"""Read-only bridge for older debug Preview builds without a backup page."""
import os
from pathlib import Path, PurePosixPath
import re
import shlex
import sqlite3
import subprocess
import tempfile
import time
from zipfile import ZipFile, ZIP_DEFLATED

PREVIEW = "io.github.oanderso.kritaflow.debug"
REGULAR = "io.github.oanderso.kritaflow"
EXTERNAL = f"/sdcard/Android/data/{PREVIEW}/files"
PREFIXES = ("files", EXTERNAL)
ASSETS = {"paintoppresets","brushes","patterns","input","shortcuts","palettes","workspaces",
          "windowlayouts","gradients","gamutmasks","tasksets","profiles","color-schemes","bundles","tags"}
FORMATS = {"profile","shortcuts","kws","kwl","kpl","gpl","pal","aco","ase","ggr","svg","kgm",
           "kts","colors","icc","icm","xml","tag","kpp","gbr","gih","abr","asl","pat","png",
           "jpg","jpeg","webp","bmp","bundle"}


def archive_name(path):
    parts = PurePosixPath(path).parts
    if not parts or any(part.startswith(".") or ":" in part or "\\" in part for part in parts):
        return None
    name = parts[-1]
    ext = name.rsplit(".", 1)[-1].lower()
    if parts[0] in ("share","cache","lib","plugins","pykrita","bin"):
        return None
    if name.lower() in ("krita.conf","krita.ini"):
        return "qt/flow.conf"
    if re.fullmatch(r"krita[a-z0-9_-]*rc|klanguageoverridesrc|kglobalshortcutsrc", name, re.I):
        return "config/"+name
    if len(parts)==1 and ext in ("bundle","abr","asl"):
        return "data/"+name
    if parts[0] in ASSETS and len(parts)>1 and ext in FORMATS:
        return "data/"+"/".join(parts)
    return None


def run(*cmd):
    return subprocess.check_output(["adb",*cmd],timeout=180)


def read_device(root,*cmd):
    prefix = ["run-as",PREVIEW] if root=="files" else []
    return run("exec-out",shlex.join(prefix+list(cmd)))


def tags(database):
    with tempfile.TemporaryDirectory() as tmp:
        file=Path(tmp)/"cache.sqlite"
        file.write_bytes(database)
        con=sqlite3.connect(file.as_uri()+"?mode=ro&immutable=1",uri=True)
        try:
            con.execute("PRAGMA trusted_schema=OFF")
            rows=con.execute("""SELECT t.id,rt.name,t.url,t.name,group_concat(r.filename)
                FROM tags t JOIN resource_types rt ON rt.id=t.resource_type_id
                JOIN resource_tags m ON m.tag_id=t.id JOIN resources r ON r.id=m.resource_id
                WHERE t.active=1 AND m.active=1 AND rt.name IN ('brushes','paintoppresets')
                GROUP BY t.id""")
            for ident,kind,url,name,files in rows:
                if not isinstance(ident,int) or kind not in ("brushes","paintoppresets"):
                    continue
                if any(not v or "\n" in v or "\r" in v for v in (url,name,files)):
                    continue
                yield f"data/{kind}/flow-migrated-{ident}.tag",(
                    f"[Desktop Entry]\nType=Tag\nURL={url}\nResourceType={kind}\n"
                    f"Name={name}\nComment=\nDefault Resources={files}\n").encode()
        finally:
            con.close()


def main():
    os.umask(0o077)
    if run("get-state").strip()!=b"device":
        raise SystemExit("Connect one authorized Android device.")
    if run("shell","pidof",PREVIEW,"||","true").strip():
        raise SystemExit("Save your work and close Preview fully before copying its saved settings.")
    out=Path.home()/time.strftime("Krita-Flow-Preview-%Y%m%d-%H%M%S.zip")
    seen=set()
    with ZipFile(out,"x",ZIP_DEFLATED,allowZip64=True) as z:
        z.writestr("manifest.json",'{"format":"Krita Flow","version":1,"brushes":true}')
        for root in PREFIXES:
            listing=read_device(root,"find",root,"-type","f","-print0")
            for raw in listing.split(b"\0"):
                path=raw.decode("utf-8",errors="replace")
                if not path.startswith(root+"/"): continue
                relative=path[len(root)+1:]
                key=archive_name(relative)
                if not key and relative!="resourcecache.sqlite": continue
                payload=read_device(root,"cat",path)
                if payload.startswith((b"cat: ",b"run-as: ")):
                    print("Skipped an unreadable file.")
                    continue
                if relative=="resourcecache.sqlite":
                    try:
                        for tag,content in tags(payload):
                            if tag not in seen:
                                z.writestr(tag,content)
                                seen.add(tag)
                    except sqlite3.Error:
                        print("Tag database unavailable. Existing .tag files will still be copied.")
                elif key not in seen:
                    if key.startswith(("config/","qt/")):
                        payload=payload.replace(PREVIEW.encode(),REGULAR.encode())
                    z.writestr(key,payload)
                    seen.add(key)
        z.writestr("complete.txt",str(len(seen)))
    if not seen:
        out.unlink()
        raise SystemExit("No readable Preview settings. Verify that the installed package is a debug Preview.")
    print(f"Copied {len(seen)} files into {out}")
    if "config/kritarc" not in seen:
        print("Main preferences were inaccessible. This is a partial migration.")
    print("Copy the ZIP to Android and choose Settings → Backup and Restore in regular Krita Flow.")
    print("Keep Preview until you have checked the imported settings and brushes.")


if __name__=="__main__":
    main()
