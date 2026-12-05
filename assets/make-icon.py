"""Build the Windows application and tray icon from the supplied DIsland artwork."""
from pathlib import Path

from PIL import Image

ASSETS = Path(__file__).resolve().parent
SIZES = (16, 20, 24, 32, 40, 48, 64, 128, 256)


def write():
    with Image.open(ASSETS / "disland-logo.png") as source:
        image = source.convert("RGBA")
    frames = [image.resize((size, size), Image.Resampling.LANCZOS) for size in SIZES]
    frames[-1].save(ASSETS / "disland.ico", sizes=[f.size for f in frames],
                    append_images=frames[:-1])


if __name__ == "__main__":
    write()
