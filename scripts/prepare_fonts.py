"""Rebuild bundled static UI font subsets from the pinned upstream files.

Requires Python fonttools (development only). Place the files recorded in
data/fonts/FONT_SOURCES.json in build-game/font-sources, or pass that cache path.
The normal CMake build uses the committed TTFs and does not need Python/network.
"""
from pathlib import Path
from copy import deepcopy
import hashlib
import json
import sys

from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools import subset

ROOT = Path(__file__).resolve().parents[1]
CACHE = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build-game/font-sources"
DEST = ROOT / "data/fonts"
manifest = json.loads((DEST / "FONT_SOURCES.json").read_text(encoding="utf-8"))
corpus = "".join(chr(n) for n in range(32, 127))
for folder, suffixes in (("src", {".h", ".cpp"}), ("data/levels", {".json"}), ("data/showcases", {".json"})):
    for path in sorted((ROOT / folder).rglob("*")):
        if path.suffix in suffixes:
            corpus += path.read_text(encoding="utf-8")
corpus += (DEST / "glyphs.txt").read_text(encoding="utf-8")
points = sorted(set(range(32, 127)) | {ord(c) for c in corpus if ord(c) > 127 and not c.isspace()})

def source(name):
    path = CACHE / name
    actual = hashlib.sha256(path.read_bytes()).hexdigest()
    if actual != manifest["files"][name]["sha256"]:
        raise ValueError(f"Upstream checksum mismatch: {name}")
    return TTFont(path)

def trim(font, chars):
    options = subset.Options()
    options.layout_features = ["*"]
    worker = subset.Subsetter(options=options)
    worker.populate(unicodes=chars)
    worker.subset(font)
    return font

def write(font, filename, family, style, weight):
    font = instantiateVariableFont(deepcopy(font), {"wght": weight}, inplace=True)
    # Modified fonts use new family/PostScript names; retain upstream copyright.
    font["name"].names = [n for n in font["name"].names if n.nameID not in {1, 2, 3, 4, 6, 16, 17}]
    for name_id, value in {1:family, 2:style, 3:f"{family}-{style}-UNWEAVE", 4:f"{family} {style}", 6:family.replace(" ", "")+"-"+style, 16:family, 17:style}.items():
        font["name"].setName(value, name_id, 3, 1, 0x409)
    path = DEST / filename
    font.save(path)
    return {"sha256":hashlib.sha256(path.read_bytes()).hexdigest(), "bytes":path.stat().st_size, "weight":weight}

sans = source("NotoSansSC-variable.ttf")
supported = set(sans.getBestCmap())
# Store only glyphs present upstream; unsupported decorative symbols use line icons.
glyphs = [p for p in points if p in supported]
(DEST / "glyphs.txt").write_text("".join(map(chr, glyphs)), encoding="utf-8")
trim(sans, glyphs)
outputs = {}
outputs["UnweaveSans-Regular.ttf"] = write(sans, "UnweaveSans-Regular.ttf", "UNWEAVE Sans", "Regular", 400)
outputs["UnweaveSans-Semibold.ttf"] = write(sans, "UnweaveSans-Semibold.ttf", "UNWEAVE Sans", "Semibold", 600)
for upstream, filename, family, style, weight in [
    ("SpaceGrotesk-variable.ttf", "UnweaveDisplay-Semibold.ttf", "UNWEAVE Display", "Semibold", 600),
    ("JetBrainsMono-variable.ttf", "UnweaveMono-Regular.ttf", "UNWEAVE Mono", "Regular", 400),
]:
    outputs[filename] = write(trim(source(upstream), range(32, 127)), filename, family, style, weight)
manifest["outputs"] = outputs
manifest["glyph_count"] = len(glyphs)
manifest["fonttools_version"] = __import__("fontTools").__version__
(DEST / "FONT_SOURCES.json").write_text(json.dumps(manifest, indent=2)+"\n", encoding="utf-8")
print(json.dumps({"glyphs":len(glyphs), "outputs":outputs}, indent=2))
