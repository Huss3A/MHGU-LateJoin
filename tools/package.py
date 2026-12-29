"""package.py PLUGIN.nro : release/LateJoin-<version>.zip, the folder a player drops into the mods folder."""
import json, os, re, sys, zipfile
here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
nro = open(sys.argv[1], "rb").read()
manifest = open(os.path.join(here, "manifest.json"), "rb").read()
version = json.loads(manifest)["version"]
told = re.search(r"p->major = (\d+), p->minor = (\d+), p->patch = (\d+);", open(os.path.join(here, "src", "latejoinmod.cpp"), encoding="utf8").read())
assert version == ".".join(told.groups()), "manifest.json says %s, latejoinmod.cpp %s" % (version, ".".join(told.groups()))
assert any(nro[0x40:0x54]), "zero build id"
assert b"this is the PC port: not started" in nro, "a TEST=1 build"
out = os.path.join(here, "release", "LateJoin-%s.zip" % version)
os.makedirs(os.path.dirname(out), exist_ok=True)
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for name, data in (("LateJoin/manifest.json", manifest), ("LateJoin/romfs/nativeNX/plugins/latejoinmod.nro", nro)):
        info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))  # (the same files make the same zip)
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, data)
print("wrote release/LateJoin-%s.zip, build id %s" % (version, nro[0x40:0x54].hex()))
