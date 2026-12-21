#!/usr/bin/env python3
"""Stage XFCE4 runtime files onto an SFOS overlay."""
import argparse
import math
import re
import shutil
import struct
import subprocess
import shlex
import zlib
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('dist', type=Path, nargs='?', help='unused compatibility argument')
parser.add_argument('root', type=Path, help='empty directory for the SFOS overlay')
args = parser.parse_args()
root = args.root.resolve()
if root.exists() and any(root.iterdir()):
    parser.error('expected a new or empty staging directory')
root.mkdir(parents=True, exist_ok=True)
lib = root / 'opt/xfce/lib'
lib.mkdir(parents=True, exist_ok=True)
prefix = root / 'opt/xfce'


def copy(src, dest):
    src = Path(src)
    dest = Path(dest)
    if src.is_dir():
        shutil.copytree(src, dest, dirs_exist_ok=True)
    else:
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dest)


def wallpaper(path, width=1280, height=800):
    """Draw the default desktop: a dark gradient with a blocky SFOS wordmark.

    Only the standard library is used, so staging does not depend on an image
    library being installed on the build host.
    """
    stops = ((0.0, (8, 16, 32)), (0.55, (18, 62, 84)), (1.0, (3, 6, 10)))

    def gradient(y):
        t = y / (height - 1)
        for i in range(len(stops) - 1):
            a, ca = stops[i]
            b, cb = stops[i + 1]
            if a <= t <= b:
                u = (t - a) / (b - a)
                return tuple(ca[k] + (cb[k] - ca[k]) * u for k in range(3))
        return stops[-1][1]

    rows = [bytearray(b'\x00' + bytes(tuple(int(c) for c in gradient(y))) * width)
            for y in range(height)]
    cx, cy = width / 2, height / 2
    # Soft glow behind the wordmark.
    for y in range(max(0, int(cy) - 380), min(height, int(cy) + 380)):
        dy = y - cy
        row = rows[y]
        for x in range(width):
            dx = x - cx
            g = math.exp(-(dx * dx + dy * dy) / (330.0 * 330.0)) * 0.45
            if g < 0.01:
                continue
            o = 1 + x * 3
            for k, base in enumerate((34, 120, 150)):
                row[o + k] = min(255, int(row[o + k] + (base - row[o + k]) * g))

    letter_width, gap, cap, thickness = 110, 30, 150, 26
    letters = {
        'S': [((0, 0), (letter_width, 0)), ((0, 0), (0, cap / 2)),
              ((0, cap / 2), (letter_width, cap / 2)),
              ((letter_width, cap / 2), (letter_width, cap)), ((0, cap), (letter_width, cap))],
        'F': [((0, 0), (0, cap)), ((0, 0), (letter_width, 0)),
              ((0, cap / 2), (letter_width * 0.82, cap / 2))],
        'O': [((0, 0), (letter_width, 0)), ((letter_width, 0), (letter_width, cap)),
              ((letter_width, cap), (0, cap)), ((0, cap), (0, 0))],
    }
    word = 'SFOS'
    total = len(word) * letter_width + (len(word) - 1) * gap
    left, top = (width - total) / 2, cy - cap / 2
    segments = []
    for i, ch in enumerate(word):
        ox = left + i * (letter_width + gap)
        for (ax, ay), (bx, by) in letters[ch]:
            segments.append((ox + ax, top + ay, ox + bx, top + by))

    def distance(px, py, ax, ay, bx, by):
        vx, vy = bx - ax, by - ay
        wx, wy = px - ax, py - ay
        length2 = vx * vx + vy * vy
        t = 0 if length2 == 0 else max(0.0, min(1.0, (wx * vx + wy * vy) / length2))
        return math.hypot(wx - t * vx, wy - t * vy)

    def stamp(color, alpha, dx=0, dy=0):
        half = thickness / 2
        for y in range(int(top) - 30 + dy, int(top + cap) + 30 + dy):
            if not 0 <= y < height:
                continue
            row = rows[y]
            for x in range(int(left) - 30 + dx, int(left + total) + 30 + dx):
                if not 0 <= x < width:
                    continue
                d = min(distance(x, y, ax + dx, ay + dy, bx + dx, by + dy)
                        for ax, ay, bx, by in segments)
                coverage = max(0.0, min(1.0, half + 0.5 - d)) * alpha
                if coverage <= 0:
                    continue
                o = 1 + x * 3
                for k in range(3):
                    row[o + k] = int(row[o + k] + (color[k] - row[o + k]) * coverage)

    stamp((0, 0, 0), 0.45, dx=4, dy=5)
    stamp((234, 245, 250), 1.0)
    for y in range(int(top + cap) + 34, int(top + cap) + 37):
        for x in range(int(width / 2) - 180, int(width / 2) + 180):
            o = 1 + x * 3
            rows[y][o:o + 3] = bytes((70, 170, 210))

    def chunk(tag, data):
        return (struct.pack('>I', len(data)) + tag + data +
                struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff))

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' +
                     chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) +
                     chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) +
                     chunk(b'IEND', b''))


def dependencies(binary):
    out = subprocess.check_output(['ldd', str(binary)], text=True)
    if 'not found' in out:
        raise RuntimeError(out)
    for path in re.findall(r'=> (/\S+)', out):
        dst = lib / Path(path).name
        if not dst.exists():
            copy(path, dst)


def install(binary, dest=None):
    src = Path(binary)
    dest = Path(dest or prefix / 'bin' / src.name)
    copy(src, dest)
    dependencies(dest)
    subprocess.run(['patchelf', '--set-interpreter', '/opt/xfce/lib/ld-linux-x86-64.so.2',
                    '--force-rpath', '--set-rpath', '/opt/xfce/lib', str(dest)], check=True)

copy('/lib64/ld-linux-x86-64.so.2', lib / 'ld-linux-x86-64.so.2')
for name in ('Xvfb', 'dbus-daemon', 'dbus-send', 'xwininfo', 'xrandr', 'xdotool', 'xfwm4',
             'xfce4-panel', 'xfce4-terminal', 'xfdesktop', 'xfsettingsd',
             'thunar', 'xfce4-appfinder', 'xfconf-query', 'xfce4-settings-manager',
             'xfce4-appearance-settings', 'xfce4-display-settings', 'xfce4-keyboard-settings',
             'xfce4-mouse-settings', 'xfce4-accessibility-settings', 'xfwm4-settings',
             'xfwm4-tweaks-settings', 'xfce4-session', 'xfce4-session-logout',
             'exo-open', 'gtk-update-icon-cache'):
    found = shutil.which(name)
    if not found:
        raise RuntimeError(f'Missing required XFCE command: {name}')
    install(found)

# SFOS already supplies lscpu, df and lsblk. Stage hardware inventory tools
# alongside XFCE, including their shared-library dependencies and ID databases.
for name in ('lsusb', 'lspci'):
    found = shutil.which(name)
    if not found:
        raise RuntimeError(f'Missing hardware inventory command: {name}')
    install(found, root / 'usr/local/bin' / name)
    if name == 'lsusb':
        library = Path('/lib/x86_64-linux-gnu/libusb-1.0.so.0')
        if library.exists():
            copy(library, root / 'usr/lib/x86_64-linux-gnu/libusb-1.0.so.0')
    if name == 'lspci':
        for library in ('libpci.so.3', 'libkmod.so.2', 'libudev.so.1'):
            library_path = Path('/lib/x86_64-linux-gnu') / library
            if not library_path.exists():
                library_path = Path('/usr/lib/x86_64-linux-gnu') / library
            if library_path.exists():
                copy(library_path, root / 'usr/lib/x86_64-linux-gnu' / library)
        for library in ('libz.so.1', 'libcrypto.so.3', 'libzstd.so.1'):
            source = Path('/usr/lib/x86_64-linux-gnu') / library
            if source.exists():
                copy(source, root / 'usr/lib/x86_64-linux-gnu' / library)

for item in ('usr/share/misc/pci.ids', 'usr/share/misc/usb.ids'):
    source = Path('/') / item
    if source.exists():
        copy(source, root / item)
for item in ('usr/share/hwdata/pci.ids', 'usr/share/hwdata/usb.ids'):
    source = Path('/') / item
    if source.exists():
        copy(source, root / item)
(root / 'usr/share/hwdata').mkdir(parents=True, exist_ok=True)
for name in ('pci.ids', 'usb.ids'):
    source = root / 'usr/share/misc' / name
    if source.exists():
        copy(source, root / 'usr/share/hwdata' / name)
for item in ('etc/pci.ids', 'etc/usb.ids'):
    source = root / 'usr/share/misc' / Path(item).name
    if source.exists():
        copy(source, root / item)

# These are loaded by absolute path or dlopen(), so ldd on the panel alone
# cannot discover them. Keep the compiled-in plugin and D-Bus service paths.
for item in ('usr/lib/x86_64-linux-gnu/xfce4', 'usr/lib/x86_64-linux-gnu/Thunar',
             'usr/lib/x86_64-linux-gnu/xfce4-settings', 'usr/lib/x86_64-linux-gnu/gtk-3.0',
             'usr/lib/x86_64-linux-gnu/gdk-pixbuf-2.0', 'usr/lib/x86_64-linux-gnu/gio/modules'):
    src = Path('/') / item
    if not src.exists():
        continue
    copy(src, root / item)
    for binary in (root / item).rglob('*'):
        if binary.is_file() and binary.read_bytes()[:4] == b'\x7fELF':
            dependencies(binary)
            if subprocess.run(['patchelf', '--print-interpreter', binary],
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0:
                # Helpers such as xfconfd are started directly, so they need the
                # bundled loader and a search path of their own; they must not
                # rely on an exported LD_LIBRARY_PATH (that mixes glibc versions
                # into system binaries and breaks fork()).
                subprocess.run(['patchelf', '--set-interpreter', '/opt/xfce/lib/ld-linux-x86-64.so.2',
                                '--force-rpath', '--set-rpath', '/opt/xfce/lib', binary], check=True)
            else:
                # dlopen()ed modules keep their own RUNPATH, which wins over the
                # application's RPATH and points at host directories that do not
                # exist on the target volume (e.g. gio modules need libgvfscommon).
                subprocess.run(['patchelf', '--force-rpath', '--set-rpath', '/opt/xfce/lib', binary],
                               check=True)

xkbcomp = shutil.which('xkbcomp')
if xkbcomp:
    install(xkbcomp, root / 'usr/bin/xkbcomp')

source = Path(__file__).with_name('display.c')
binary = root / 'tmp/sf-display'
binary.parent.mkdir(parents=True, exist_ok=True)
subprocess.run(['gcc', '-O2', '-Wall', '-Wextra', '-Werror', '-I' + str(Path(__file__).parent.parent),
                str(source), '-lX11', '-lXext', '-lXdamage', '-lXtst', '-o', str(binary)], check=True)
install(binary, prefix / 'bin/sf-display')
binary.unlink()

binary = root / 'tmp/sf-login'
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'gtk+-3.0', 'libxcrypt'], text=True))
subprocess.run(['gcc', '-O2', '-Wall', '-Wextra', '-Werror', str(source.with_name('login.c')),
                '-o', str(binary), *flags], check=True)
install(binary, prefix / 'bin/sf-login')
binary.unlink()

# X11 and D-Bus resources needed by the private session.
for item in ('usr/share/X11/xkb', 'usr/share/X11/locale', 'usr/share/X11/rgb.txt',
             'usr/share/dbus-1/session.conf', 'usr/share/xfce4', 'usr/share/xfwm4',
              'usr/share/xfce4-panel', 'usr/share/icons/hicolor', 'usr/share/icons/Adwaita',
              'usr/share/fonts/truetype/dejavu', 'usr/share/fonts/truetype/noto',
              'usr/share/glib-2.0/schemas', 'usr/share/mime', 'usr/share/themes',
              'usr/share/Thunar', 'usr/share/desktop-directories', 'etc/xdg/xfce4',
              'etc/xdg/menus', 'etc/fonts', 'usr/share/fontconfig',
              'usr/share/dbus-1/services/org.xfce.Xfconf.service'):
    src = Path('/') / item
    if src.exists():
        copy(src, root / item)

# gdk-pixbuf in this distro loads images through glycin, which runs the
# loaders below as separate processes. Without them every PNG icon fails.
for item in ('usr/libexec/glycin-loaders', 'usr/share/glycin-loaders'):
    src = Path('/') / item
    if not src.exists():
        continue
    copy(src, root / item)
    for binary in (root / item).rglob('*'):
        if binary.is_file() and binary.read_bytes()[:4] == b'\x7fELF':
            dependencies(binary)
            subprocess.run(['patchelf', '--set-interpreter', '/opt/xfce/lib/ld-linux-x86-64.so.2',
                            '--force-rpath', '--set-rpath', '/opt/xfce/lib', binary], check=True)

# glycin sandboxes its loaders with bubblewrap, and the guest kernel cannot
# create the namespaces it needs. glycin falls back to loading without a
# sandbox when bwrap reports this, so shadow it ahead of the real binary.
bwrap = root / 'usr/local/bin/bwrap'
bwrap.parent.mkdir(parents=True, exist_ok=True)
bwrap.write_text('#!/bin/sh\n'
                 'echo "bwrap: No permissions to create a new namespace, likely because the kernel does not allow non-privileged user namespaces." >&2\n'
                 'exit 1\n')
bwrap.chmod(0o755)
# The XFCE session puts /opt/xfce/bin first on PATH, so the same stub must
# shadow a real bwrap there as well.
copy(bwrap, prefix / 'bin/bwrap')
(prefix / 'bin/bwrap').chmod(0o755)

(root / 'var/lib/xkb').mkdir(parents=True, exist_ok=True)
(root / 'var/cache/fontconfig').mkdir(parents=True, exist_ok=True)
# fontconfig writes a cache into every configured cachedir and only prints
# "write cache: No such file or directory" when one is missing, so create the
# per-user ones for the root account up front.
(root / 'root/.cache/fontconfig').mkdir(parents=True, exist_ok=True)
(root / 'root/.fontconfig').mkdir(parents=True, exist_ok=True)

# Default desktop backdrop. xfdesktop looks for the Xubuntu wallpaper that
# ships with xfdesktop4-data and falls back to a black root window when it is
# missing, so the SFOS image carries its own image and a matching xfconf file.
wallpaper_path = root / 'usr/share/backgrounds/sfos-bg.png'
wallpaper(wallpaper_path)
desktop_image = '/usr/share/backgrounds/sfos-bg.png'
monitors = ('monitor0', 'monitorscreen', 'monitorVirtual-1')
backdrop = ''.join(
    f'''      <property name="{monitor}" type="empty">
        <property name="workspace0" type="empty">
          <property name="last-image" type="string" value="{desktop_image}"/>
          <property name="image-style" type="int" value="5"/>
          <property name="color-style" type="int" value="0"/>
          <property name="rgba1" type="array">
            <value type="double" value="0.031"/>
            <value type="double" value="0.063"/>
            <value type="double" value="0.125"/>
            <value type="double" value="1.000"/>
          </property>
        </property>
      </property>
'''
    for monitor in monitors)
desktop_config = root / 'etc/xdg/xfce4/xfconf/xfce-perchannel-xml/xfce4-desktop.xml'
desktop_config.parent.mkdir(parents=True, exist_ok=True)
desktop_config.write_text(f'''<?xml version="1.0" encoding="UTF-8"?>
<channel name="xfce4-desktop" version="1.0">
  <property name="backdrop" type="empty">
    <property name="screen0" type="empty">
{backdrop}    </property>
  </property>
  <property name="desktop-icons" type="empty">
    <property name="style" type="int" value="2"/>
    <property name="file-icons" type="empty">
      <property name="show-home" type="bool" value="true"/>
      <property name="show-filesystem" type="bool" value="true"/>
      <property name="show-trash" type="bool" value="true"/>
    </property>
  </property>
</channel>
''')

(root / 'usr/local/bin').mkdir(parents=True, exist_ok=True)
session = root / 'usr/local/bin/xstart'
copy(Path(__file__).with_name('xstart'), session)
session.chmod(0o755)
copy(Path(__file__).with_name('session'), prefix / 'bin/sf-xfce-session')
(prefix / 'bin/sf-xfce-session').chmod(0o755)
(prefix / 'etc').mkdir(parents=True, exist_ok=True)
(prefix / 'etc/session.conf').write_text('''<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN" "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig><type>session</type><listen>unix:path=/tmp/sf-xfce/bus</listen><auth>EXTERNAL</auth>
<servicedir>/usr/share/dbus-1/services</servicedir><servicedir>/opt/xfce/share/dbus-1/services</servicedir>
<policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy>
<limit name="max_completed_connections">48</limit><limit name="max_incoming_unix_fds">8</limit>
<limit name="max_outgoing_unix_fds">8</limit></busconfig>
''')

apps = root / 'usr/share/applications'
apps.mkdir(parents=True, exist_ok=True)
for item in Path('/usr/share/applications').glob('*.desktop'):
    if item.name.startswith(('xfce', 'xfwm', 'thunar', 'Thunar', 'exo-')):
        copy(item, apps / item.name)

login = root / 'usr/local/bin/sf-login'
login.write_text('#!/bin/sh\nexec /usr/local/bin/xstart --login "$@"\n')
login.chmod(0o755)

# Xfconf refuses to start without a machine id ("Cannot spawn a message bus
# without a machine-id"), which leaves the panel settings dead.
machine_id = 'b2f8a4c6d0e14f7a9c3d5e6f708192a4'
for item in ('etc/machine-id', 'var/lib/dbus/machine-id'):
    path = root / item
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(machine_id + '\n')

# Prefer existing distro files, so shared GTK/X11 resources stay on the SFOS volume.
print(f'Staged XFCE4 runtime at {root}')
