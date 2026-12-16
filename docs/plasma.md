# KDE Plasma on SFOS

**English** · [Tiếng Việt](plasma.vi.md) · [Source revisions](upstream.md)

## Build and boot

Use an Ubuntu 26.04 x86-64 host with the [SF Kernel build tools](https://github.com/assnssters/sf-kernel#build-and-boot) and an [SFOS 1.1 filesystem](https://github.com/assnssters/sfos/releases/tag/v1.1.0). Run the following commands from the **sf-kernel** checkout. Install the additional packages on the host. SFOS itself uses Ubuntu 24.04.

```sh
git submodule update --init --depth 1 -- user/sf-desktop
sudo apt-get update
xargs sudo apt-get install -y --no-install-recommends < user/sf-desktop/plasma/ubuntu-26.04.txt
make -j4 plasma-image DESKTOP=plasma SFOS_FS=/path/to/sfos-v1.1.0-amd64.ext4.gz
make plasma-gui DESKTOP=plasma
```

At `sfos#`, enter `xstart`. Wait for the floating panel and clock. The first start can take several minutes under QEMU TCG. The guest uses 2304 MiB of RAM. Plasma defaults to 1280×800 at 96 DPI. To change it for one session, try `xstart --resolution 1600x900`. Widths must be multiples of eight within 800×600 to 1920×1080.

The first build copies the SFOS filesystem to `state/plasma/rootfs.ext4`, estimates the space needed by the staged Plasma files, leaves ext4 working room and checks the copy with `e2fsck` before and after installation. You can also seed it from a stopped, writable SFOS `.ext4` volume to keep installed packages and files. Subsequent boots reuse the copy. Choose a new `PLASMA_DIR` for both commands to stage a new build from the seed. The kernel boot disk lives at `build/sfos/boot.img`.

## Use the desktop

- With Windows support enabled, **Kickoff → All Applications** lists 31 programs built from the pinned Wine 11.0 source, including Command Prompt, Explorer, Registry Editor, Task Manager, Notepad and WordPad. Four CPLs are also included for Control Panel. Compatibility varies by application. Console tools open in the native Terminal and wait for Enter after printing their result.
- Click an active task to minimize it and click again to restore it. **Alt+F4** closes the window. **Alt+Tab** switches windows.
- Open **Terminal** from the panel. Run `uname -a` and `stty size`, maximize the window and repeat `stty size`. With the default layout the grid grows from 18×80 to 35×138. To try Ubuntu's `xclock`, install `x11-apps` with APT and run `xclock &` in Terminal.
- To include your own x64 application, pass `WIN_APPS=/path/to/program.exe` to `make plasma-gui` or `make raw DESKTOP=plasma`. Run it from `/Windows/Apps/` in Terminal. `WINDOWS=off` omits the Windows runtime.
- **Alt+Esc** ends the session. Use `exit` on tty1 to flush the disk and shut down. To run the native Wayland Memory client, start `/.sfgui/xstart` from the text console after leaving Plasma.

## What runs in the guest

`make plasma` fetches the pinned `plasma-desktop` and `plasma-workspace` submodules. [CMake](../plasma/CMakeLists.txt) edits build-directory copies of the shell, Kickoff and task manager sources. It builds KDE's targets including `plasmashell`, the panel, Show Desktop and the digital clock. The SFOS defaults change favorites and pinned applications. The panel keeps KDE's `2 * Math.ceil(gridUnit * 2.5 / 2)` height and uses Breeze and Noto. Building only these components from the standalone desktop repository works with `make plasma JOBS=4`.

[Staging](../plasma/stage.py) installs the built components and required distribution libraries/plugins under `/opt/plasma`, omitting example/test trees and developer metadata. It converts the source wallpaper to a 1920×1080 JPEG. The `sf-corners` X11 helper rounds KDE window frames, and `xstart` rebuilds the app index after staging desktop entries. Host sessions select launchers for the separate `sfrun --wine` bundle. The tested host provided Qt 6.10.2, KDE Frameworks 6.24, KWin X11 6.6.4 and Breeze 6.6.5. Existing X11 and D-Bus files on the SFOS volume take precedence over staged copies.

[xstart](../plasma/xstart) starts a session bus, Xvfb, the shortcut and activity daemons, and KWin. It waits for an activity ID before starting `plasmashell`. [sf-display](../plasma/display.c) presents Xvfb's shared XWD framebuffer on SF video and forwards input via XTest. The [Win32 bridge](../plasma/windows.cpp) creates Qt Widgets under KWin, including KDE's `KLineEdit` and standard dialog actions. `BUTTON`, single-line `EDIT`, `STATIC` and common `MessageBox` button sets use the session's font, icons and style. Applications receive UTF-16 text and `WM_COMMAND` notifications. The bridge supports up to 64 controls per process and 511 UTF-16 code units per control.

This is a single-user X11 session with Qt Quick software rendering. GPU compositing, a Plasma Wayland session, desktop portals and the system session manager are unavailable. Use Alt+Esc and tty1 for logout and power off. The native desktop provides the separate [Wayland protocol subset](https://github.com/assnssters/sf-kernel/blob/main/docs/desktop.md#implementation-and-limits).

## Single-drive image

```sh
make -j4 raw DESKTOP=plasma WINDOWS=win64 SFOS_FS=/path/to/sfos-v1.1.0-amd64.ext4.gz
make raw-usb DESKTOP=plasma SF_GUI=1
make raw-run DESKTOP=plasma SF_GUI=1
```

The build stages a fresh SFOS copy in `state/raw/sfos-plasma.img`. The two launch commands use the same writable image as USB and IDE respectively. Shut down before switching. Set `RAW_IMAGE` on all commands to choose another path. Boot requires x86-64 legacy BIOS with EDD.
