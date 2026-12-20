#!/usr/bin/env python3
"""Stage XFCE4 runtime files onto an SFOS overlay."""
import argparse
import re
import shutil
import subprocess
import shlex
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

(root / 'var/lib/xkb').mkdir(parents=True, exist_ok=True)
(root / 'var/cache/fontconfig').mkdir(parents=True, exist_ok=True)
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

# Prefer existing distro files, so shared GTK/X11 resources stay on the SFOS volume.
print(f'Staged XFCE4 runtime at {root}')
