"""Resolve the installed Gallery launcher's icon through GTK and KDE."""

from pathlib import Path
import shutil
import subprocess

import gi

gi.require_version("GdkPixbuf", "2.0")
gi.require_version("Gtk", "3.0")
from gi.repository import GdkPixbuf, Gio, Gtk


def main():
    desktop_id = "com.fluentqt.gallery.desktop"
    entry = next((app for app in Gio.AppInfo.get_all() if app.get_id() == desktop_id), None)
    if entry is None or not entry.should_show():
        raise SystemExit(f"Gallery is missing from the installed application list: {desktop_id}")
    icon = entry.get_icon()
    names = icon.get_names() if isinstance(icon, Gio.ThemedIcon) else []
    if not names or names[0] + ".desktop" != desktop_id:
        raise SystemExit(f"Unexpected theme icon for {desktop_id}: {names}")
    name = names[0]

    theme = Gtk.IconTheme.new()
    theme.set_custom_theme("hicolor")
    paths = set()
    for size in (48, 256):
        expected = Path(f"/usr/share/icons/hicolor/{size}x{size}/apps/{name}.png")
        match = theme.lookup_by_gicon(icon, size, Gtk.IconLookupFlags(0))
        found = match.get_filename() if match else None
        if found != str(expected):
            raise SystemExit(f"GTK lookup for {name} at {size}px returned {found!r}, expected {expected}")
        image = GdkPixbuf.Pixbuf.new_from_file(found)
        if (image.get_width(), image.get_height()) != (size, size):
            raise SystemExit(f"Unexpected PNG dimensions in {found}")
        paths.add(found)
        print(f"GTK {size}px: {found}")

    finder = shutil.which("kiconfinder6") or shutil.which("kiconfinder5")
    if not finder:
        raise SystemExit("KDE icon finder is missing")
    found = subprocess.check_output([finder, name], text=True).strip()
    if found not in paths:
        raise SystemExit(f"KDE lookup for {name} returned {found!r}, expected a Gallery launcher icon")
    print(f"KDE: {found}")


if __name__ == "__main__":
    main()
