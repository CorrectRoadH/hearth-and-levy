"""Cuts the characters that the translations use out of the Noto fonts.

    python -m pip install fonttools
    python game/tools/cut_fonts.py NotoSansSC[wght].ttf NotoSerifSC[wght].ttf

Get both fonts from https://github.com/google/fonts, in ofl/notosanssc and
ofl/notoserifsc. Run this again whenever a new translation brings a character
that game/art/fonts lacks. The test "i18n" names such characters.
"""
import argparse
import io
import pathlib

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

GAME = pathlib.Path(__file__).resolve().parent.parent
FIRST = 0x2E80  # the interface fonts cover everything before the scripts of East Asia


def characters():
    used = set()
    for file in sorted((GAME / "art" / "lang").glob("*.lang")):
        used.update(ord(c) for c in file.read_text("utf-8") if ord(c) >= FIRST)
    return used


def cut(source, weight, used, target):
    font = TTFont(source)
    options = subset.Options()
    options.layout_features = []
    options.hinting = False
    options.notdef_outline = True
    options.name_IDs = ["*"]
    options.drop_tables += ["BASE", "GDEF", "GPOS", "GSUB", "vhea", "vmtx", "VORG"]
    cutter = subset.Subsetter(options)
    cutter.populate(unicodes=used)
    cutter.subset(font)
    font = instancer.instantiateVariableFont(font, {"wght": weight})
    for table in ("STAT", "MVAR", "HVAR", "VVAR", "avar", "gasp", "prep"):
        if table in font:
            del font[table]
    # Nothing here depends on the day of the cut.
    font.recalcTimestamp = False
    lacking = used - set(font.getBestCmap())
    if lacking:
        raise SystemExit(f"{source.name} has no " + " ".join(f"U+{c:04X}" for c in sorted(lacking)))
    buffer = io.BytesIO()
    font.save(buffer)
    target.write_bytes(buffer.getvalue())
    print(f"{target.name}: {len(used)} characters, {len(buffer.getvalue())} bytes")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("sans", type=pathlib.Path)
    parser.add_argument("serif", type=pathlib.Path)
    parser.add_argument("--out", type=pathlib.Path, default=GAME / "art" / "fonts")
    choice = parser.parse_args()
    used = characters()
    cut(choice.sans, 400, used, choice.out / "NotoSansSC-Regular.ttf")
    cut(choice.sans, 600, used, choice.out / "NotoSansSC-SemiBold.ttf")
    cut(choice.serif, 500, used, choice.out / "NotoSerifSC-Medium.ttf")


if __name__ == "__main__":
    main()
