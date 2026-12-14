from pathlib import Path
import sys

from fetch import collection, write
from edits import adapt, changes

build = Path(sys.argv[1])
layer = "src/t2k_runtime/app/vlm_layer.h"
game = "src/t2k_runtime/game/"
pictures = "tests/t2kn_pictures.cpp"


class Inputs:
    def __contains__(self, name):
        return name in (layer, pictures) or name.startswith(game)


for name, data in collection(build, "Tempest", "3532b9f6c291790b5760d428f57a32282e935a90",
        "a25bb754add07b2bd05ecd3e83dd040a2dd393fdbc82a585aacb280b8afbe7e8", Inputs()):
    if name == layer:
        # Keep the rotation and effect names from the original VLM layer.
        lines = data.decode().splitlines(keepends=True)
        catalog = ("#pragma once\n#include <algorithm>\n#include <iterator>\n"
                   "#include <string>\n#include <vector>\nnamespace vlm_catalog {\n"
                   + "".join(lines[40:41] + lines[45:68] + lines[70:73] + lines[76:84]) + "}\n")
        write(build / "include/vlm_catalog.h", catalog)
    if name in changes:
        data = adapt(name, data)
    write(build / name, data)
