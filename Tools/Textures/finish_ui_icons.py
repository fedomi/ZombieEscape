"""
Last Descent - finish the baked HUD icons.

Reads SourceArt/UI/Icons/<Name>.rgba (written by the BakeHudIcons console command of the game, which renders the
3D meshes of the POLYGON Icons pack: width, height, then float RGBA linear scene colour) and writes SourceArt/UI/Icons/T_Icon_<Name>.png: sRGB colour, alpha from the capture
(opaque where the model is), cropped to the model and centred on a square 128 x 128 canvas with a thin dark
outline so the icons read over any background.
    UnrealEditor.exe ZombieEscape.uproject /Game/Levels/L_Dungeon -game -windowed -noxgeshadercompile
        -ExecCmds="BakeHudIcons"        (wait ~15 s, close it)
    python Tools/Textures/finish_ui_icons.py
Then import them with Tools/Python/setup_ui_textures.py.
"""

import glob
import os
import struct

import numpy as np
from PIL import Image, ImageFilter

FOLDER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "SourceArt", "UI", "Icons")
OUT_SIZE = 128
PADDING = 10          # px around the model on the final canvas
OUTLINE = 3           # px of dark outline
TARGET_BRIGHT = 1.0   # the 95th percentile of the icon's brightness is scaled to this (auto exposure)
ALPHA_IS_INVERTED = False  # baked alpha: 1 where the model is (from the depth capture)


def to_srgb(linear):
    linear = np.clip(linear, 0.0, 1.0)
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * np.power(linear, 1 / 2.4) - 0.055)


def finish(path):
    with open(path, "rb") as f:
        width, height = struct.unpack("<II", f.read(8))
        data = np.frombuffer(f.read(), dtype="<f4").reshape(height, width, 4)
    alpha = 1.0 - data[..., 3] if ALPHA_IS_INVERTED else data[..., 3]
    alpha = np.clip(alpha, 0.0, 1.0)
    linear = np.maximum(data[..., :3], 0.0)
    lum = linear.max(axis=2)[alpha > 0.5]
    exposure = TARGET_BRIGHT / max(np.percentile(lum, 95), 1e-6) if lum.size else 1.0
    rgb = to_srgb(linear * exposure)
    rgba = np.dstack([rgb, alpha])
    image = Image.fromarray((rgba * 255).round().astype(np.uint8), "RGBA")

    box = image.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    if box is None:
        print("Empty: " + path)
        return
    image = image.crop(box)
    inner = OUT_SIZE - 2 * PADDING
    scale = inner / max(image.size)
    image = image.resize((max(1, round(image.width * scale)), max(1, round(image.height * scale))), Image.LANCZOS)

    canvas = Image.new("RGBA", (OUT_SIZE, OUT_SIZE), (0, 0, 0, 0))
    canvas.paste(image, ((OUT_SIZE - image.width) // 2, (OUT_SIZE - image.height) // 2), image)
    outline_alpha = canvas.getchannel("A").filter(ImageFilter.MaxFilter(OUTLINE * 2 + 1))
    outline = Image.new("RGBA", canvas.size, (12, 10, 10, 0))
    outline.putalpha(outline_alpha.point(lambda a: int(a * 0.85)))
    outline.alpha_composite(canvas)

    name = os.path.splitext(os.path.basename(path))[0]
    out = os.path.join(FOLDER, "T_Icon_%s.png" % name)
    outline.save(out)
    print("Wrote " + os.path.normpath(out))


def main():
    for path in sorted(glob.glob(os.path.join(FOLDER, "*.rgba"))):
        finish(path)


if __name__ == "__main__":
    main()
