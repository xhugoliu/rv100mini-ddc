#!/usr/bin/python3
import argparse
import shutil
import sys
from pathlib import Path
from tempfile import TemporaryDirectory


MEDIA_KEYS_SCHEMA = "org.gnome.settings-daemon.plugins.media-keys"
SHORTCUT_SCHEMA = f"{MEDIA_KEYS_SCHEMA}.custom-keybinding"
SHORTCUTS_KEY = "custom-keybindings"
SHORTCUT_PATH = f"/{MEDIA_KEYS_SCHEMA.replace('.', '/')}/{SHORTCUTS_KEY}/rv100mini-input/"
ACCELERATOR = "<Control><Alt>semicolon"
RUNTIME = "rv100mini-input"


def install_runtime(source, destination):
    destination.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=destination.parent) as temporary_directory:
        staged = Path(temporary_directory) / destination.name
        shutil.copyfile(source, staged)
        staged.chmod(0o755)
        staged.replace(destination)


def main():
    parser = argparse.ArgumentParser(description="Set up the RV100mini GNOME shortcut.")
    parser.add_argument("--uninstall", action="store_true", help="remove the shortcut and command")
    args = parser.parse_args()

    try:
        import gi

        gi.require_version("Gtk", "4.0")
        from gi.repository import Gio, GLib, Gtk
    except (ImportError, ValueError) as error:
        raise RuntimeError("GNOME setup requires PyGObject and GTK 4 (Fedora: python3-gobject-base and gtk4).") from error

    schemas = Gio.SettingsSchemaSource.get_default()
    if not schemas or not all(schemas.lookup(schema, True) for schema in (MEDIA_KEYS_SCHEMA, SHORTCUT_SCHEMA)):
        raise RuntimeError("The GNOME keyboard shortcut settings are unavailable.")

    media_keys = Gio.Settings.new(MEDIA_KEYS_SCHEMA)
    shortcut = Gio.Settings.new_with_path(SHORTCUT_SCHEMA, SHORTCUT_PATH)
    source = Path(__file__).resolve().parents[1] / "Sources" / "LinuxHotkey" / RUNTIME
    destination = Path.home() / ".local" / "bin" / RUNTIME
    command = f"{GLib.shell_quote(str(destination))} --notify"
    shortcut_paths = media_keys.get_strv(SHORTCUTS_KEY)
    stored_command = shortcut.get_string("command")
    if stored_command and stored_command != command:
        raise RuntimeError("The RV100mini shortcut entry already points to another command.")

    managed_runtime = stored_command == command or (
        destination.is_file() and source.is_file() and destination.read_bytes() == source.read_bytes()
    )
    keys = {"name": "RV100mini: Switch to Mac", "command": command, "binding": ACCELERATOR}
    if not media_keys.is_writable(SHORTCUTS_KEY) or not all(shortcut.is_writable(key) for key in keys):
        raise RuntimeError("The GNOME keyboard shortcut settings are read-only.")

    if args.uninstall:
        if SHORTCUT_PATH in shortcut_paths and not media_keys.set_strv(
            SHORTCUTS_KEY, [path for path in shortcut_paths if path != SHORTCUT_PATH]
        ):
            raise RuntimeError("Could not remove the RV100mini shortcut.")
        for key in keys:
            shortcut.reset(key)
        Gio.Settings.sync()
        if managed_runtime:
            destination.unlink(missing_ok=True)
        print("Removed the RV100mini GNOME shortcut.")
        return

    target_binding = Gtk.accelerator_parse(ACCELERATOR)
    for path in shortcut_paths:
        if path == SHORTCUT_PATH:
            continue
        other_shortcut = Gio.Settings.new_with_path(SHORTCUT_SCHEMA, path)
        if Gtk.accelerator_parse(other_shortcut.get_string("binding")) == target_binding:
            name = other_shortcut.get_string("name") or path
            raise RuntimeError(f"Ctrl+Alt+; is already assigned to {name}.")

    if destination.is_symlink() or (destination.exists() and not managed_runtime):
        raise RuntimeError(f"The command path already exists: {destination}")
    install_runtime(source, destination)

    shortcut.delay()
    for key, value in keys.items():
        if not shortcut.set_string(key, value):
            shortcut.revert()
            raise RuntimeError(f"Could not update the RV100mini shortcut {key}.")
    shortcut.apply()
    if SHORTCUT_PATH not in shortcut_paths and not media_keys.set_strv(SHORTCUTS_KEY, [*shortcut_paths, SHORTCUT_PATH]):
        raise RuntimeError("Could not register the RV100mini shortcut.")
    Gio.Settings.sync()

    print(f"Installed {destination}")
    print("Press Ctrl+Alt+; while the RV100mini is displaying Linux to switch to HDMI.")


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, OSError) as error:
        sys.exit(f"RV100mini: {error}")
