#!/usr/bin/env bash
set -euo pipefail

evidence=${1:?expected the evidence directory}
export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software LIBGL_ALWAYS_SOFTWARE=1

python3 .github/scripts/verify-linux-gallery-icon.py

# The Gallery scopes its settings and single-instance lock to its application data directory.
gallery_data=$(mktemp -d)
export XDG_DATA_HOME="$gallery_data"
gallery_pid=
search_pid=
cleanup() {
    local pid
    for pid in "$search_pid" "$gallery_pid"; do
        if [[ -n $pid ]]; then
            if kill "$pid" 2>/dev/null && ! timeout --kill-after=1 2 tail --pid="$pid" -s 0.1 -f /dev/null; then
                kill -KILL "$pid" 2>/dev/null || true
            fi
            wait "$pid" 2>/dev/null || true
        fi
    done
    rm -rf -- "$gallery_data"
}
trap cleanup EXIT
env --default-signal=TERM /usr/bin/fluent_qt_gallery > "$evidence/home.log" 2>&1 &
gallery_pid=$!
timeout --kill-after=2 45 xdotool search --sync --onlyvisible --all --pid "$gallery_pid" --name '^Fluent-Qt Gallery$' \
    > "$gallery_data/window-id" &
search_pid=$!
while kill -0 "$search_pid" 2>/dev/null; do
    if ! kill -0 "$gallery_pid" 2>/dev/null; then
        status=0
        wait "$gallery_pid" || status=$?
        gallery_pid=
        echo "Gallery exited with status $status before showing its window." >&2
        cat "$evidence/home.log" >&2
        exit 1
    fi
    sleep 0.2
done
status=0
wait "$search_pid" || status=$?
search_pid=
if (( status != 0 )); then
    echo "Could not find the installed Gallery window (search status $status)." >&2
    cat "$evidence/home.log" >&2
    exit 1
fi
window=$(<"$gallery_data/window-id")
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
