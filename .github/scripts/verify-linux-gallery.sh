#!/usr/bin/env bash
set -euo pipefail

evidence=${1:?expected the evidence directory}
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software LIBGL_ALWAYS_SOFTWARE=1

python3 .github/scripts/verify-linux-gallery-icon.py

/usr/bin/fluent_qt_gallery > "$evidence/home.log" 2>&1 &
gallery_pid=$!
trap 'kill "$gallery_pid" 2>/dev/null || true' EXIT
window=$(timeout 45 xdotool search --sync --onlyvisible --all --pid "$gallery_pid" --name '^Fluent-Qt Gallery$')
# The splash uses the same top-level window as Home. Check the captured frame.
deadline=$((SECONDS + 45))
capture=(import)
if command -v magick >/dev/null; then capture=(magick import); fi
while true; do
    "${capture[@]}" -window "$window" "$evidence/home.png"
    tesseract "$evidence/home.png" stdout -l eng --psm 11 > "$evidence/home.txt"
    if grep -Eiq 'Featured[[:space:]]+components' "$evidence/home.txt"; then
        break
    fi
    if (( SECONDS >= deadline )); then
        echo 'Timed out waiting for the Featured components heading in the Gallery home screenshot.' >&2
        exit 1
    fi
    sleep 1
done

python3 .github/scripts/verify-packaged-gallery.py /usr/bin/fluent_qt_gallery \
    --installed --evidence-dir "$evidence"
