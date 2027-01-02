"""Apply the 1.14.4 Widgets fix to a verified, extracted release overlay."""

import hashlib
from pathlib import Path
import sys


def backport(tag, port):
    if tag != "v1.14.4":
        return
    # Qt 6.10.2's private repaint probe loses PCRE2::16BIT in try_compile.
    # Pin the result so both consumer jobs and submission use the same recipe.
    recipe = port / "portfile.cmake"
    anchor = b"        -DFLUENT_QT_DEBUG_RELEASE_RUNTIME=OFF\n"
    fixed = recipe.read_bytes().replace(anchor, anchor + b"        -DFLUENT_QT_INTERFACE_ZOOM_LIVE=OFF\n", 1)
    if hashlib.sha256(fixed).hexdigest() != "d5acc03a2e643843d62cb8865675ed115724b1759ba4695e6256e16b12932480":
        raise ValueError("Unexpected v1.14.4 vcpkg recipe after the Widgets backport")
    recipe.write_bytes(fixed)
    print("Applied the v1.14.4 Widgets port backport (FLUENT_QT_INTERFACE_ZOOM_LIVE=OFF)")


if __name__ == "__main__":
    backport(sys.argv[1], Path(sys.argv[2]))
