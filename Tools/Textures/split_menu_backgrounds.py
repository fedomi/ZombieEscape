"""
Last Descent - main menu backgrounds.

Splits SourceArt/MenuBackgrounds/MenuBackgrounds_Sheet.png (four scenes in a 2 x 2 grid separated by thin white
lines) into T_MenuBackground_1..4.png next to it. The separators are found automatically (rows/columns that are
almost white) and a small margin is trimmed so no white edge remains. Then import them with
Tools/Python/setup_ui_textures.py.
    python Tools/Textures/split_menu_backgrounds.py
"""

import os

import numpy as np
from PIL import Image

FOLDER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "SourceArt", "MenuBackgrounds")
SHEET = os.path.join(FOLDER, "MenuBackgrounds_Sheet.png")
WHITE = 225     # mean brightness of a separator line
MARGIN = 2      # px trimmed on each side of a separator


def separator(profile):
    """Middle index of the run of near-white lines closest to the centre."""
    size = len(profile)
    candidates = [i for i, value in enumerate(profile) if value > WHITE and size * 0.3 < i < size * 0.7]
    if not candidates:
        return size // 2, size // 2
    return min(candidates), max(candidates)


def main():
    image = Image.open(SHEET).convert("RGB")
    pixels = np.asarray(image).astype(float)
    x0, x1 = separator(pixels.mean(axis=(0, 2)))
    y0, y1 = separator(pixels.mean(axis=(1, 2)))
    width, height = image.size
    boxes = [
        (0, 0, x0 - MARGIN, y0 - MARGIN),
        (x1 + 1 + MARGIN, 0, width, y0 - MARGIN),
        (0, y1 + 1 + MARGIN, x0 - MARGIN, height),
        (x1 + 1 + MARGIN, y1 + 1 + MARGIN, width, height),
    ]
    for index, box in enumerate(boxes, start=1):
        out = os.path.join(FOLDER, "T_MenuBackground_%d.png" % index)
        image.crop(box).save(out)
        print("Wrote %s %s" % (os.path.normpath(out), box))


if __name__ == "__main__":
    main()
