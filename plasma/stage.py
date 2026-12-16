"""Build a clean, private Plasma runtime overlay for SFOS."""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
from PIL import Image


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('dist', type=Path, help='DESTDIR from cmake --install, prefix /usr')
parser.add_argument('root', type=Path, help='empty directory for the SFOS overlay')
args = parser.parse_args()
root = args.root.resolve()
dist = args.dist.resolve() / 'usr'
qt = Path('lib/x86_64-linux-gnu/qt6')
prefix = root / 'opt/plasma'
lib = prefix / 'lib'
if root.exists() and any(root.iterdir()):
    parser.error('expected a new or empty staging directory')


def copy(src, dest):
    src = Path(src)
    if src.is_dir():
        # Keep runtime payloads; omit developer metadata and sample/test trees.
        skip = ['*.qmltypes', '*.metainfo.xml', 'designer', 'examples', 'tests', 'autotests']
        if src.name == 'pipewire':
            skip.append('record')
        shutil.copytree(src, dest, dirs_exist_ok=True, ignore=shutil.ignore_patterns(*skip))
    else:
        dest.parent.mkdir(exist_ok=True, parents=True)
        shutil.copy2(src, dest)


def dependencies(binary):
    output = subprocess.check_output(['ldd', binary], text=True)
    if 'not found' in output:
        raise RuntimeError(output)
    for path in re.findall(r'=> (/\S+)', output):
        dst = lib / Path(path).name
        if not dst.exists():
            copy(path, dst)


def install(src, dest=None):
    src = Path(src)
    dest = dest or prefix / 'bin' / src.name
    copy(src, dest)
    dependencies(src)
    subprocess.run(['patchelf', '--set-interpreter', '/opt/plasma/lib/ld-linux-x86-64.so.2',
                    '--force-rpath', '--set-rpath', '/opt/plasma/lib', dest], check=True)


copy('/lib64/ld-linux-x86-64.so.2', lib / 'ld-linux-x86-64.so.2')
for name in ('Xvfb', 'dbus-daemon', 'dbus-send', 'kbuildsycoca6', 'xwininfo', 'kwin_x11'):
    install(Path('/usr/bin') / name)
install('/usr/bin/xkbcomp', root / 'usr/bin/xkbcomp')
install(dist / 'bin/plasmashell')
install(dist / 'bin/sf-display')
install(dist / 'bin/sf-corners')
install('/usr/lib/x86_64-linux-gnu/libexec/kglobalacceld')
install('/usr/lib/x86_64-linux-gnu/libexec/kactivitymanagerd')
install('/usr/lib/x86_64-linux-gnu/libexec/kf6/kioworker')
for item in ('usr/share/X11/xkb', 'usr/share/X11/locale', 'usr/share/X11/rgb.txt',
             'usr/share/dbus-1/session.conf', 'etc/xdg/menus/plasma-applications.menu'):
    copy('/' + item, root / item)
(root / 'var/lib/xkb').mkdir(parents=True, exist_ok=True)

plugins = '''platforms/libqxcb.so platformthemes/KDEPlasmaPlatformTheme6.so
org.kde.kdecoration3/org.kde.breeze.so org.kde.kglobalacceld.platforms
kactivitymanagerd1/org.kde.ActivityManager.ResourceScoring.so
styles/breeze6.so iconengines/libqsvgicon.so imageformats/libqjpeg.so imageformats/libqsvg.so
imageformats/libqico.so imageformats/libqgif.so sqldrivers/libqsqlite.so
kf6/packagestructure kf6/kwindowsystem kf6/kirigami kf6/krunner/krunner_services.so
kf6/kio/desktop.so kf6/kio/kio_file.so
plasma/containmentactions plasma5support/dataengine/plasma_engine_powermanagement.so'''.split()
plugins += ['plasma/applets/org.kde.plasma.' + name + '.so' for name in
            ('marginsseparator', 'pager', 'systemtray', 'panelspacer', 'notifications', 'clipboard', 'keyboardlayout')]
for name in plugins:
    copy('/usr' / qt / 'plugins' / name, prefix / 'plugins' / name)
modules = '''Qt/labs/platform Qt/labs/folderlistmodel Qt/labs/qmlmodels QtCore Qt5Compat QtQml QtQuick'''.split()
modules += ['org/kde/' + name for name in '''activities breeze config coreaddons desktop draganddrop
graphicaleffects guiaddons iconthemes kcmutils kholidays kirigami kirigamiaddons kitemmodels
kquickcontrols kquickcontrolsaddons ksvg kwindowsystem newstuff notification notificationmanager
pipewire private qqc2desktopstyle quickcharts sonnet taskmanager'''.split()]
# Avoid unrelated QML plugins installed by other desktop applications on the host.
modules += ['org/kde/plasma/' + name for name in '''activityswitcher clock components configuration core extras
lookandfeel plasma5support plasmoid wallpapers/image workspace'''.split()]
modules += ['org/kde/plasma/private/' + name for name in '''battery clipboard containmentlayoutmanager
digitalclock holidayevents kcm_keyboard keyboardindicator kicker mpris sessions shell systemtray volume'''.split()]
for name in modules:
    copy('/usr' / qt / 'qml' / name, prefix / 'qml' / name)
for name in ('plugins', 'qml'):
    copy(dist / qt / name, prefix / name)
    for so in (prefix / name).rglob('*.so'):
        dependencies(so)

# A distro RUNPATH overrides the executable's inherited RPATH for indirect
# dependencies such as libproxy's backend. Keep this search local to KDE.
for so in [*lib.iterdir(), *(prefix / 'plugins').rglob('*.so'), *(prefix / 'qml').rglob('*.so')]:
    if subprocess.check_output(['patchelf', '--print-rpath', so]).strip():
        subprocess.run(['patchelf', '--remove-rpath', so], check=True)

for name in '''plasma/desktoptheme/default plasma/look-and-feel/org.kde.breeze.desktop
plasma/plasmoids/org.kde.plasma.folder plasma/plasmoids/org.kde.desktopcontainment
plasma/wallpapers/org.kde.image plasma/wallpapers/org.kde.color plasma/packages
mime desktop-directories color-schemes/BreezeLight.colors icons/hicolor/index.theme
wallpapers/Next/metadata.json'''.split():
    copy('/usr/share/' + name, prefix / 'share' / name)
copy(dist / 'share/plasma', prefix / 'share/plasma')
wall = prefix / 'share/wallpapers/Next/contents/images'
wall.mkdir(parents=True, exist_ok=True)
with Image.open('/usr/share/wallpapers/Next/contents/images/5120x2880.png') as image:
    image.convert('RGB').resize((1920, 1080), Image.Resampling.LANCZOS).save(wall / '1920x1080.jpg', quality=94)
for name in ('NotoSans-Regular', 'NotoSans-Bold', 'NotoMono-Regular'):
    copy('/usr/share/fonts/truetype/noto/' + name + '.ttf', prefix / 'fonts' / (name + '.ttf'))
(prefix / 'fonts.conf').write_text('''<?xml version="1.0"?>
<!DOCTYPE fontconfig SYSTEM "urn:fontconfig:fonts.dtd">
<fontconfig><dir>/opt/plasma/fonts</dir><cachedir>/tmp/fontconfig</cachedir></fontconfig>
''')
apps = prefix / 'share/applications'
apps.mkdir(parents=True, exist_ok=True)
for app, title, icon, command in [
        ('files', 'Files', 'system-file-manager', '/.sfgui/files'),
        ('terminal', 'Terminal', 'utilities-terminal', '/.sfgui/terminal'),
        ('clock', 'Clock', 'preferences-system-time', '/.sfgui/clock')]:
    (apps / f'sf-{app}.desktop').write_text(f'''[Desktop Entry]
Type=Application
Name={title}
Exec={command}
TryExec={command}
Icon={icon}
StartupWMClass=sf-{app}
Categories=Utility;
''')

# These are the source-built programs selected from Wine 11.0. Console tools
# use SF's PTY terminal so their output and exit status stay visible in Plasma.
wine_programs = [
    ('attrib', 'File Attributes', 'folder', True),
    ('cmd', 'Command Prompt', 'utilities-terminal', True),
    ('control', 'Control Panel', 'preferences-system', False),
    ('dxdiag', 'DirectX Diagnostic', 'computer', False),
    ('explorer', 'File Explorer', 'system-file-manager', False),
    ('fc', 'Compare Files', 'text-x-generic', True),
    ('find', 'Find Text', 'edit-find', True),
    ('findstr', 'Search Text', 'edit-find', True),
    ('hostname', 'Computer Name', 'computer', True),
    ('ipconfig', 'Network Configuration', 'network-wired', True),
    ('msiexec', 'Windows Installer', 'system-software-install', True),
    ('netstat', 'Network Connections', 'network-wired', True),
    ('notepad', 'Notepad', 'accessories-text-editor', False),
    ('ping', 'Ping', 'network-transmit-receive', True),
    ('reg', 'Registry Command', 'preferences-other', True),
    ('regedit', 'Registry Editor', 'preferences-other', False),
    ('sc', 'Service Controller', 'preferences-system', True),
    ('sort', 'Sort Text', 'view-sort-ascending', True),
    ('systeminfo', 'System Information', 'computer', True),
    ('taskkill', 'End Task', 'process-stop', True),
    ('tasklist', 'Process List', 'utilities-system-monitor', True),
    ('taskmgr', 'Task Manager', 'utilities-system-monitor', False),
    ('timeout', 'Command Delay', 'preferences-system-time', True),
    ('uninstaller', 'Add/Remove Programs', 'applications-other', False),
    ('where', 'Find Program', 'edit-find', True),
    ('whoami', 'Current User', 'user-info', True),
    ('winver', 'Windows Version', 'help-about', False),
    ('winecfg', 'Wine Configuration', 'preferences-system', False),
    ('winefile', 'Wine File Manager', 'system-file-manager', False),
    ('wordpad', 'WordPad', 'accessories-text-editor', False),
    ('xcopy', 'Copy Files', 'edit-copy', True),
]
for name, title, icon, console in wine_programs:
    binary = f'/Windows/Apps/{name}.exe'
    command = f'/.sfgui/terminal -e {binary}' if console else binary
    entry = f'''[Desktop Entry]
Type=Application
Name={title}
Exec={command}
TryExec={binary}
Icon={icon}
StartupWMClass={name}.exe
Categories=System;Utility;
'''
    (apps / f'sf-wine-{name}.desktop').write_text(entry)
    # Host sessions use the separate Linux Wine bundle supplied to sfrun.
    host_apps = prefix / 'host/share/applications'
    host_apps.mkdir(parents=True, exist_ok=True)
    (host_apps / f'sf-wine-{name}.desktop').write_text(
        entry.replace('/Windows/Apps/', '/run/sf-wine/bin/'))
session = root / 'usr/local/bin/xstart'
copy(Path(__file__).with_name('xstart'), session)
session.chmod(0o755)
