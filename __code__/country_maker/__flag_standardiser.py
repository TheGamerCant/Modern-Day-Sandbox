from pathlib import Path
from PIL import Image
import os

LOCAL_FLAG_FILES: list[Path] = [f for ext in [".jpg", ".jpeg", ".tga", ".bmp"] for f in Path(Path.cwd() / "flags").glob(f"**/*{ext}")]

def main():
    for flag_path in LOCAL_FLAG_FILES:
        img: Image.Image = Image.open(str(flag_path)).convert('RGBA')
        img.save(f"flags/{flag_path.stem}.png")
        img.close()

        os.remove(str(flag_path))

if __name__ == "__main__":
    main()