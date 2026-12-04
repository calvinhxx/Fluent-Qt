#!/usr/bin/env bash
set -euo pipefail

evidence=${1:?expected the evidence directory}
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software LIBGL_ALWAYS_SOFTWARE=1

/usr/bin/fluent_qt_gallery > "$evidence/home.log" 2>&1 &
gallery_pid=$!
trap 'kill "$gallery_pid" 2>/dev/null || true' EXIT
window=$(timeout 45 xdotool search --sync --onlyvisible --all --pid "$gallery_pid" --name '^Fluent-Qt Gallery$')
magick import -window "$window" "$evidence/home.png"
test -s "$evidence/home.png"

python .github/scripts/verify-packaged-gallery.py /usr/bin/fluent_qt_gallery \
    --installed --evidence-dir "$evidence"
