#!/bin/bash
# Build the ready-to-use .deb (engine + Electron GUI + docs).
# Requirements:
#   - packaging/build-engine.sh must have been run first (build/debian/soul)
#   - gui/node_modules with the Electron runtime:
#       cd gui && npm install --omit=dev
# The produced package declares qemu-system-x86 and adb as Depends, so
# `apt install ./soul-android-emulator_*.deb` installs everything needed.
set -e

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
VERSION=1.0.0-3
PKG="$REPO_ROOT/build/pkg/soul-android-emulator_${VERSION}_amd64"
OUT_DEB="${REPO_ROOT}/soul-android-emulator_${VERSION}_amd64.deb"
GUI="$REPO_ROOT/gui"
BIN_DIR="$REPO_ROOT/build/debian"

[ -x "$BIN_DIR/soul" ] || { echo "error: run packaging/build-engine.sh first" >&2; exit 1; }
[ -x "$GUI/node_modules/electron/dist/electron" ] || { echo "error: Electron runtime missing in gui/node_modules (npm install)" >&2; exit 1; }

rm -rf "$PKG" "$OUT_DEB"

# --- Filesystem layout ---
mkdir -p "$PKG/DEBIAN" \
         "$PKG/usr/bin" \
         "$PKG/usr/lib/soul-android-emulator" \
         "$PKG/usr/share/doc/soul-android-emulator" \
         "$PKG/usr/share/man/man1" \
         "$PKG/usr/share/applications" \
         "$PKG/usr/share/pixmaps"

install -m 755 "$BIN_DIR/soul"          "$PKG/usr/bin/soul"
install -m 755 "$BIN_DIR/soul_android"  "$PKG/usr/bin/soul_android"

install -d -m 755 "$PKG/usr/lib/soul-android-emulator/app"
for f in main.js engine.js renderer.js index.html styles.css package.json package-lock.json; do
  install -m 644 "$GUI/$f" "$PKG/usr/lib/soul-android-emulator/app/$f"
done
cp -r "$GUI/assets" "$PKG/usr/lib/soul-android-emulator/app/assets"
cp -r "$GUI/node_modules" "$PKG/usr/lib/soul-android-emulator/app/node_modules"

# --- GUI launcher wrapper ---
cat > "$PKG/usr/bin/soul-android-gui" <<'EOF'
#!/bin/sh
# Launcher for the Soul Android Electron GUI
APP_DIR=/usr/lib/soul-android-emulator/app
ELECTRON="$APP_DIR/node_modules/electron/dist/electron"
if [ ! -x "$ELECTRON" ]; then
    echo "soul-android-gui: Electron runtime not found at $ELECTRON" >&2
    exit 1
fi
# Chrome's sandbox needs extra privileges when running as root
if [ "$(id -u)" = "0" ]; then
    exec "$ELECTRON" --no-sandbox "$APP_DIR" "$@"
else
    exec "$ELECTRON" "$APP_DIR" "$@"
fi
EOF
chmod 755 "$PKG/usr/bin/soul-android-gui"

# --- Desktop entry and icon ---
cat > "$PKG/usr/share/applications/soul-android-emulator.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Version=1.0
Name=Soul Android
GenericName=Android Emulator Manager
Comment=High-performance Android emulator manager (Electron GUI)
Exec=soul-android-gui
TryExec=soul-android-gui
Icon=soul-android
Terminal=false
Categories=System;Emulator;Development;
Keywords=android;emulator;adb;apk;
StartupWMClass=Soul Android
EOF
install -m 644 "$GUI/assets/icon.png" "$PKG/usr/share/pixmaps/soul-android.png"

# --- Docs ---
install -m 644 "$REPO_ROOT/README.md" "$PKG/usr/share/doc/soul-android-emulator/README.md"
install -m 644 "$REPO_ROOT/README-es.md" "$PKG/usr/share/doc/soul-android-emulator/README-es.md"
install -m 644 "$REPO_ROOT/LICENSE"   "$PKG/usr/share/doc/soul-android-emulator/LICENSE"
install -m 644 "$REPO_ROOT/docs/INSTALLATION.md" "$PKG/usr/share/doc/soul-android-emulator/INSTALLATION.md"
install -m 644 "$REPO_ROOT/docs/README.md"       "$PKG/usr/share/doc/soul-android-emulator/README-docs.md"
install -m 644 "$REPO_ROOT/packaging/USAGE.md"   "$PKG/usr/share/doc/soul-android-emulator/USAGE.md"

cat > "$PKG/usr/share/doc/soul-android-emulator/copyright" <<'EOF'
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: soul-android-emulator
Upstream-Contact: https://github.com/dreamagent-xyz/soul-android-emulator
Source: https://github.com/dreamagent-xyz/soul-android-emulator

Files: *
Copyright: 2024 Soul Android Team
License: MIT
 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:
 .
 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.
 .
 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.

Files: usr/lib/soul-android-emulator/app/*
Copyright: 2024 Soul Android Team
License: MIT
 Electron and its npm dependencies are distributed under their own
 open-source licenses (MIT/BSD/Apache); see node_modules/*/LICENSE.

Files: usr/lib/soul-android-emulator/app/node_modules/electron/dist/*
Copyright: 2013-2024 GitHub Inc.
License: MIT
 Electron is released under the MIT License.
 https://github.com/electron/electron/blob/main/LICENSE
EOF

DATE=$(date -R)
cat > "$PKG/usr/share/doc/soul-android-emulator/changelog.Debian" <<EOF
soul-android-emulator (${VERSION}) jammy; urgency=medium

  * Engine (C) fixes and features on top of upstream v1.0.0:
    - Instances persist to ~/.soul-android/instances.json and are
      restored on start (upstream kept them in memory only).
    - Instances boot from a real ISO (--iso flag, -cdrom + -boot order=d);
      starting without an ISO fails with a clear message.
    - QEMU: KVM is used when /dev/kvm is available (-cpu host), otherwise
      software emulation (-cpu max) so it also runs inside VMs.
    - QEMU display: GTK window on desktop sessions, otherwise headless+VNC
      (SOUL_QEMU_DISPLAY override).
    - Instance names and ISO paths are shell-quoted (fixes command
      injection through 'soul --create' names).
    - adb_port now matches the QEMU hostfwd port (5555 + 2*id).
    - CLI completed: --create with --cpus/--ram/--storage/--width/--height/
      --dpi/--android/--iso, --delete, --pause, --resume, --iso,
      --install, --adb, --list --json, interactive --console, --help.
    - Exit code is non-zero when a command fails (machine-readable use).
  * Electron GUI wired to the real engine: create/start/stop/delete call
    the soul CLI and show native error dialogs; tray quick-launch and
    "stop all" now act on real instances.
  * Depends now install everything needed automatically:
    qemu-system-x86 and adb (plus the GUI libraries).

 -- Soul Android Packaging <z@localhost>  $DATE
EOF
gzip -9n "$PKG/usr/share/doc/soul-android-emulator/changelog.Debian"

# --- Manpages ---
cat > /tmp/soul.1 <<'EOF'
.TH SOUL 1 "December 2026" "soul 1.0.0" "User Commands"
.SH NAME
soul \- Soul Android Emulator console engine
.SH SYNOPSIS
.B soul
[\fIoptions\fR]
.SH DESCRIPTION
.B soul
is the Linux console engine of the Soul Android Emulator project. It manages
Android emulator instances, launches them under QEMU and forwards ADB
commands. Instances persist in ~/.soul-android/instances.json.
.SH COMMANDS
.TP
.B \-\-create \fIname\fR [\-\-cpus N] [\-\-ram MB] [\-\-storage GB] [\-\-width W] [\-\-height H] [\-\-dpi N] [\-\-android VER] [\-\-iso FILE]
Create a new instance. \-\-iso sets the bootable Android-x86 ISO.
.TP
.B \-\-start \fIid\fR
Start the instance (launches QEMU; needs an ISO).
.TP
.B \-\-stop \fIid\fR
Stop the instance.
.TP
.B \-\-pause \fIid\fR / \fB\-\-resume \fIid\fR
Pause / resume a running instance.
.TP
.B \-\-delete \fIid\fR
Delete the instance.
.TP
.B \-\-list [\-\-json]
List instances; \-\-json prints machine-readable JSON.
.TP
.B \-\-iso \fIid\fR \fIfile.iso\fR
Change the bootable ISO of an instance.
.TP
.B \-\-install \fIid\fR \fIapp.apk\fR
Install an APK via ADB (instance must be running).
.TP
.B \-\-adb \fIid\fR \fI"command"\fR
Run an ADB command in the instance (instance must be running).
.TP
.B \-\-console
Interactive console mode.
.SH ENVIRONMENT
.TP
.B SOUL_DATA_DIR
Folder for instances.json (default ~/.soul-android).
.TP
.B SOUL_QEMU_DISPLAY
QEMU display: gtk, none, sdl... (default: gtk on desktop, none otherwise).
.SH AUTHOR
Soul Android Team (https://github.com/dreamagent-xyz/soul-android-emulator)
EOF
cat > /tmp/soul-android-gui.1 <<'EOF'
.TH SOUL-ANDROID-GUI 1 "December 2026" "soul-android 1.0.0" "User Commands"
.SH NAME
soul-android-gui \- Soul Android Emulator graphical interface (Electron)
.SH SYNOPSIS
.B soul-android-gui
[\fIelectron options\fR]
.SH DESCRIPTION
.B soul-android-gui
starts the Electron graphical interface of the Soul Android Emulator
project. It drives the same engine as
.BR soul (1):
creating, starting, stopping and deleting instances, per-instance
configuration and ADB tooling. Errors from the engine (for example a
missing bootable ISO) are shown as native dialogs.
.SH FILES
.TP
/usr/lib/soul-android-emulator/app
Application files, including the bundled Electron runtime.
.TP
~/.soul-android/instances.json
Shared instance store (CLI and GUI).
.SH AUTHOR
Soul Android Team (https://github.com/dreamagent-xyz/soul-android-emulator)
EOF
gzip -9n -c /tmp/soul.1 > "$PKG/usr/share/man/man1/soul.1.gz"
gzip -9n -c /tmp/soul.1 > "$PKG/usr/share/man/man1/soul_android.1.gz"
gzip -9n -c /tmp/soul-android-gui.1 > "$PKG/usr/share/man/man1/soul-android-gui.1.gz"

# --- DEBIAN control ---
INSTALLED_SIZE=$(du -sk "$PKG" | cut -f1)
cat > "$PKG/DEBIAN/control" <<EOF
Package: soul-android-emulator
Version: ${VERSION}
Section: devel
Priority: optional
Architecture: amd64
Installed-Size: $INSTALLED_SIZE
Depends: libc6 (>= 2.35), libgtk-3-0, libnss3, libasound2, libgbm1, qemu-system-x86, adb
Built-Using: soul-android-emulator upstream v1.0.0 (https://github.com/dreamagent-xyz/soul-android-emulator)
Homepage: https://github.com/dreamagent-xyz/soul-android-emulator
Maintainer: Soul Android Packaging <z@localhost>
Description: High-performance Android emulator - engine + GUI, ready to use
 Soul Android Emulator is an open-source Android emulator project.
 This package ships, ready to run on Ubuntu 22.04:
  - the Linux console engine (/usr/bin/soul, /usr/bin/soul_android) built
    from upstream v1.0.0 with persistence, bootable-ISO support, KVM/TCG
    auto-selection and a completed CLI,
  - the Electron graphical interface (/usr/bin/soul-android-gui) wired to
    the engine, with bundled Electron runtime and desktop menu entry.
 apt installs QEMU and ADB automatically through Depends.
 You only need an Android-x86 ISO (~900 MB, not bundled) to boot Android:
 see /usr/share/doc/soul-android-emulator/USAGE.md.
EOF

# --- Build the deb (root:root ownership, xz compression) ---
dpkg-deb --root-owner-group -Zxz --build "$PKG" "$OUT_DEB"

echo "=== Result ==="
ls -la "$OUT_DEB"
echo "=== sha256 ==="
sha256sum "$OUT_DEB"
