# SF Desktop

**English** · [Tiếng Việt](README.vi.md) · [SF Kernel](https://github.com/assnssters/sf-kernel)

SF Desktop builds **KDE Plasma 6.6.7** for SFOS from the [pinned KDE sources](docs/upstream.md). Plasma draws the desktop, panel, Kickoff, task manager and clock. KWin manages both Linux X11 and SF Win32 windows. The screenshot below comes from an SFOS guest at 1280×800.

![KDE Plasma Kickoff with five SFOS favorites in QEMU](docs/plasma-kickoff.png)

Follow the [Plasma build guide](docs/plasma.md) to install the Ubuntu build dependencies. From the SF Kernel checkout, run `make plasma-gui SFOS_FS=/path/to/sfos.ext4.gz`, then type `xstart` at `sfos#`. Click the launcher and type `calc` to open Calculator. **Alt+Esc** returns to Bash.

## Native desktop in QEMU

The offline Bash image and standard SFOS boot use `sfscreen`. This session runs X11, Wayland and Windows applications together. The controls below apply to the native desktop. On a Plasma image, use `/.sfgui/xstart` from the text console to start it.

![SFOS in QEMU with Clock, Memory and a saved Win32 note](docs/desktop.png)

Install the [SF Kernel build dependencies](https://github.com/assnssters/sf-kernel#build-and-boot) on x86-64 Linux, including `libvterm-dev`, `fonts-dejavu-mono` and `x11proto-dev`. With both repositories in the same parent directory, run these commands from `sf-desktop`.

```sh
make -j6
make -j6 run
```

At `sf#`, enter `xstart`. Use `xstart --empty` for the panel and shortcuts, or `xstart files` to open a single program. `KERNEL=/path/to/sf-kernel` overrides the sibling checkout. `make sources` fetches the optional KDE sources.

| Action | Shortcut |
| --- | --- |
| Search applications and settings | Alt+Space, type a name, then Enter |
| Open another Bash window | Ctrl+Alt+T |
| Switch desktops | Alt+1 or Alt+2 |
| Move the focused window to a desktop | Alt+Shift+1 or Alt+Shift+2 |
| Show desktop and restore previously visible windows | Alt+D |
| Cycle through windows | Alt+Tab or Alt+Shift+Tab |
| Maximize, minimize or close | Alt+Enter, Alt+M or Alt+F4 |
| Switch between the four virtual terminals | Ctrl+Alt+F1 through F4 |
| Dismiss a menu or return to the text console | Esc, or Alt+Esc in Terminal or Command Prompt |

Click a task button to launch, focus or minimize an application. Running Windows tools appear next to Settings on the current workspace. The network indicator reports the IPv4 address of `sf0`. Click the time to open the UTC calendar.

![Native application menu and search in QEMU](docs/launcher.png)

## Display and appearance

Open **Settings** from the desktop or search for `display`. Use the + and − buttons to change resolution and scale. Select a wallpaper, toggle effects and click **Apply** or press Enter to save. The default is 1024×768 at 100%. The settings file is `/root/.sf-display` on SFOS and `/tmp/.sf-display` on the offline Bash image.

```sh
xstart --resolution 1280x800 --scale 125
xstart --resolution 1920x1080 --scale 150 --no-effects --empty
```

The arguments override saved values for one session. The maximum output is 1920×1080. Scaling runs from 100% to 200% in 25-point steps and requires at least 800×540 logical pixels. At 1280×800 and 125%, applications use a 1024×640 workspace. Disabling effects turns off shadows, menu motion, translucent panel backgrounds and icon lift.

![Display and appearance controls](docs/wallpaper.png)

## Independent Bash windows

Run `xstart terminal` from the console, then press **Ctrl+Alt+T** or choose **Applications → Terminal** for another window. Run `tty` in each one to see its `/dev/pts/N`. Each Bash session has its own working directory, history and foreground job. Ctrl+C interrupts the job in the focused window. Esc goes to the running program. Type `exit` to close one shell or press Alt+Esc to end the desktop session.

![Two Bash sessions in QEMU, with hello.exe running in the first window](docs/terminals.png)

The [X11 client](native/terminal.c) uses libvterm for ANSI sequences, colors and an alternate screen. The status bar shows the PTY and grid size. At the default resolution and scale, `stty size` reports 18 rows and 80 columns before Alt+Enter and 30 rows and 107 columns after maximizing. The keyboard layout is US English. The font covers printable ASCII and precomposed Vietnamese characters.

## Other applications

- **Command Prompt** opens `cmd.exe` on its own PTY. Click the `cmd.exe` shortcut or run `xstart terminal --cmd`. Use `help`, `dir`, `tasklist` and `exit` inside the window.
- **Task Manager** shows a process snapshot and physical memory usage. Click **Reload** to refresh. **Explorer** browses `C:` and `Z:`. **Registry Editor** browses HKCU and HKLM. Type `name=value` and press Enter to store a string until reboot. **Calculator** accepts two integers and one arithmetic operator. The four tools share a [Win32 client](native/winpanel.c).
- **Clock** uses XCB. Click a time format or press Space to toggle it.
- **Memory** plots up to 60 samples from `/proc/meminfo` in a Wayland `wl_shm` buffer.
- **Files** uses XCB. Click a folder to open it or a file to see its size and permissions. Backspace goes up, F5 reloads, and Page Up or Page Down changes the page.
- **Notes** is a MinGW PE32+ program that paints with `SetDIBitsToDevice`. Use the arrow keys to edit and Ctrl+S to save. The 4 KiB editor accepts printable ASCII and line breaks. Closing discards unsaved edits. SFOS stores the note in `C:\Users\root\Documents\Notes.txt`, accessible from Bash at `/root/Documents/Notes.txt`. The offline Bash image uses `/tmp/Notes.txt` until shutdown.

To edit a different file on SFOS, run `xstart notepad.exe Z:/root/Documents/example.txt`. Notepad uses the Notes editor and saves to the path you supplied.

![Win32 Task Manager and its task button on SFOS](docs/taskmgr.png)

## Test the current checkout

```sh
make -j6 test
make -C ../sf-kernel -j6 test-screen-sfos DESKTOP_SRC="$PWD/native" SFOS_FS=/path/to/sfos.ext4.gz
```

The first command compares [screen.h](screen.h) with the kernel header and boots the offline Bash image. The second uses a disposable SFOS volume. Both drive QEMU's keyboard and PS/2 mouse through QMP and capture the VGA framebuffer in the kernel's `build/screen*.png`. [Files](docs/files.png) and [wallpaper settings](docs/wallpaper.png) are additional captures from the SFOS test. The display servers implement [a subset of each protocol](https://github.com/assnssters/sf-kernel/blob/main/docs/desktop.md#implementation-and-limits) for a single local user.

The native code uses [GPL-2.0-or-later](native/COPYING). The [resource credits](native/assets/CREDITS.md) cover KDE wallpapers, Inter, DejaVu Sans Mono, libvterm, WinUI and the Plasma code adapted for the shell. The guest includes notices in `/.sfgui/NOTICES`.
