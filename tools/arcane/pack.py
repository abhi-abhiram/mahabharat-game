"""Raw painter output to image files. Rows arrive bottom first, as Blender stores them."""

import sys
from pathlib import Path

import numpy as np
from PIL import Image

work, size, out = Path(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
for name, kind in ("base", "jpg"), ("orm", "jpg"), ("normal", "png"):
    a = np.fromfile(work / f"{name}.rgb", np.uint8).reshape(size, size, 3)[::-1]
    Image.fromarray(a).save(f"{out}_{name}.{kind}", **({"quality": 93, "subsampling": 0} if kind == "jpg" else {}))
