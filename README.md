# SF Desktop

**English** · [Tiếng Việt](README.vi.md) · [SF Kernel](https://github.com/assnssters/sf-kernel)

SF Desktop provides the desktop sessions for SFOS: **KDE Plasma 6.6.7** built from [pinned KDE sources](docs/upstream.md), **XFCE4** staged from the distribution, and the small native X11/Wayland session. Plasma supplies the panel, Kickoff, task manager and clock. KWin manages Linux X11 and SF Win32 windows.

## XFCE

The x86-64 SFOS image uses XFCE by default. Install the host packages, then build and boot the desktop from the SF Kernel checkout.

```sh
xargs sudo apt-get install -y --no-install-recommends < user/sf-desktop/xfce/ubuntu-26.04.txt
make -j4 xfce-image SFOS_FS=/path/to/sfos.ext4.gz
make xfce-gui
```

Type `xstart` at `sfos#`. The login window runs the session on tty1; other consoles start XFCE directly. Open **Terminal** from the panel, or use the application menu. **Alt+Esc** returns to Bash and `exit` on tty1 shuts down SFOS. The first build stages XFCE under `/opt/xfce` in `state/xfce/rootfs.ext4` and later boots reuse it. `xstart --resolution WxH` selects a size from 800×600 to 1920×1080.

## KDE Plasma

Install the [Plasma dependencies](docs/plasma.md), then run these commands in the SF Kernel checkout to build a writable raw disk and boot it as USB in QEMU.

```sh
make -j4 raw DESKTOP=plasma SFOS_FS=/path/to/sfos.ext4.gz
make raw-usb DESKTOP=plasma SF_GUI=1
```

Type `xstart` at `sfos#`. Open **Terminal** from the panel. **Alt+Esc** returns to Bash and `exit` on tty1 shuts down SFOS. For a separate root volume, use `make plasma-gui SFOS_FS=/path/to/sfos.ext4.gz`.

The [Win32 bridge](plasma/windows.cpp) creates real Qt and KDE widgets for supported x64 windows. It uses `KLineEdit`, `QLabel`, push buttons, check boxes, radio buttons and `QMessageBox`. The SF runtime exchanges UTF-16 text, control state and notifications through [the display ABI](screen.h). KWin handles placement, focus and frames. Applications supply their own executables.

## Native desktop

The smaller session runs X11, Wayland and basic Win32 surfaces together. Install the [SF Kernel build dependencies](https://github.com/assnssters/sf-kernel#build-and-boot) on x86-64 Linux. With both repositories in the same parent directory, run these commands from `sf-desktop`.

```sh
make -j6
make -j6 run
```

`KERNEL=/path/to/sf-kernel` overrides the sibling checkout. At `sf#`, enter `xstart` to open Clock, Memory and Files. Use `xstart --empty` for just the desktop or `xstart terminal` for a Bash window. On a Plasma or XFCE image, start the native session with `/.sfgui/xstart` at the text console.

| Action | Shortcut |
| --- | --- |
| Find an application or setting | Alt+Space, type a name, then Enter |
| Open another Bash window | Ctrl+Alt+T |
| Switch workspaces | Alt+1 or Alt+2 |
| Move the focused window | Alt+Shift+1 or Alt+Shift+2 |
| Show the desktop or restore windows | Alt+D |
| Cycle through windows | Alt+Tab or Alt+Shift+Tab |
| Maximize, minimize or close | Alt+Enter, Alt+M or Alt+F4 |
| Switch virtual terminals | Ctrl+Alt+F1 through F4 |
| Dismiss a menu or return to the console | Esc, or Alt+Esc in Terminal |

Click a pinned task to launch, focus or minimize it. Click the network icon for the IPv4 address of `sf0` or the time for the UTC calendar. Files shows sizes and permissions. Use Backspace to go up, F5 to reload and Page Up or Page Down to change pages. Clock uses XCB and Memory plots `/proc/meminfo` through Wayland.

## Display and terminals

Open **Settings** to change resolution, scale, wallpaper and effects. **Apply** saves the settings to `/root/.sf-display` on SFOS or `/tmp/.sf-display` on the offline image. Command-line options override the saved values for one session.

```sh
xstart --resolution 1280x800 --scale 125
xstart --resolution 1920x1080 --scale 150 --no-effects --empty
```

The default is 1024×768 at 100%. Output scales from 100% to 200% in 25-point steps and requires at least 800×540 logical pixels. At 1280×800 and 125%, applications use a 1024×640 workspace.

Each [Terminal](native/terminal.c) has its own `/dev/pts/N`, Bash history and foreground job. Ctrl+C interrupts the focused job. `exit` closes one shell. The X11 client uses libvterm for ANSI colors and the alternate screen. The US keyboard layout and font support printable ASCII, and the font also covers precomposed Vietnamese characters.

The native code uses [GPL-2.0-or-later](native/COPYING). See the [resource credits](native/assets/CREDITS.md) and `/.sfgui/NOTICES` in the guest.
