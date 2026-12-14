# SF Desktop

**English** · [Tiếng Việt](README.vi.md) · [SF Kernel](https://github.com/assnssters/sf-kernel)

SF Desktop runs X11, Wayland and Windows applications in the same 1024×768 session on SF Kernel. Type `xstart` in a graphical QEMU console to open Clock, Memory and Notes. The **Applications** menu also opens Files, Terminal and wallpaper settings.

![SFOS in QEMU with Clock, Memory and a saved Win32 note](docs/desktop.png)

The shell runs as a native C program named `sfscreen`. Its panel, launcher and workspace controls draw on [KDE Plasma 6.6.7](docs/upstream.md). The repository pins five KDE source trees for development. The SF build uses the port in [native](native/) and runs without Qt or a separate KWin process.

## Run in QEMU

Install the [SF Kernel build dependencies](https://github.com/assnssters/sf-kernel#build-and-boot) on x86-64 Linux, including `libvterm-dev`, `fonts-dejavu-mono` and `x11proto-dev`. With both repositories in the same parent directory, run these commands from `sf-desktop`.

```sh
make -j6
make -j6 run
```

At `sf#`, enter `xstart`. Use `xstart --empty` to start with just the panel, or `xstart files` to open a single program. `KERNEL=/path/to/sf-kernel` overrides the sibling checkout. `make sources` fetches the optional KDE sources.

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
| Dismiss a menu or return to the text console | Esc, or Alt+Esc when Terminal has focus |

Click a task button to launch, focus or minimize an application. The network indicator reports the IPv4 address of `sf0`. Click the time to open the UTC calendar. Search for `wallpaper` to select Nuvole, Mountain or Coast for this session.

## Independent Bash windows

Run `xstart terminal` from the console, then press **Ctrl+Alt+T** or choose **Applications → Terminal** for another window. Run `tty` in each one to see its `/dev/pts/N`. Each Bash session has its own working directory, history and foreground job. Ctrl+C interrupts the job in the focused window. Esc goes to the running program. Type `exit` to close one shell or press Alt+Esc to end the desktop session.

![Two Bash sessions in QEMU, with hello.exe running in the first window](docs/terminals.png)

The [X11 client](native/terminal.c) uses libvterm for ANSI sequences, colors and an alternate screen. The status bar shows the PTY and grid size. Try `stty size` before and after Alt+Enter to see Bash switch between 18×80 and 30×107 rows and columns. The keyboard layout is US English. The font covers printable ASCII and precomposed Vietnamese characters.

## Other applications

- **Clock** uses XCB. Click a time format or press Space to toggle it.
- **Memory** plots up to 60 samples from `/proc/meminfo` in a Wayland `wl_shm` buffer.
- **Files** uses XCB. Click a folder to open it or a file to see its size and permissions. Backspace goes up, F5 reloads, and Page Up or Page Down changes the page.
- **Notes** is a MinGW PE32+ program that paints with `SetDIBitsToDevice`. Use the arrow keys to edit and Ctrl+S to save. The 4 KiB editor accepts printable ASCII and line breaks. Closing discards unsaved edits. SFOS stores the note in `C:\Users\root\Documents\Notes.txt`, accessible from Bash at `/root/Documents/Notes.txt`. The offline Bash image uses `/tmp/Notes.txt` until shutdown.

![Application search on SFOS](docs/launcher.png)

## Test the current checkout

```sh
make -j6 test
make -C ../sf-kernel -j6 test-screen-sfos DESKTOP_SRC="$PWD/native" SFOS_FS=/path/to/sfos.ext4.gz
```

The first command compares [screen.h](screen.h) with the kernel header and boots the offline Bash image. The second uses a disposable SFOS volume. Both drive QEMU's keyboard and PS/2 mouse through QMP and capture the VGA framebuffer in the kernel's `build/screen*.png`. [Files](docs/files.png) and [wallpaper settings](docs/wallpaper.png) are additional captures from the SFOS test. The display servers implement [a subset of each protocol](https://github.com/assnssters/sf-kernel/blob/main/docs/desktop.md#implementation-and-limits) for a single local user.

The native code uses [GPL-2.0-or-later](native/COPYING). The [resource credits](native/assets/CREDITS.md) cover KDE wallpapers, Inter, DejaVu Sans Mono, libvterm, WinUI and the Plasma code adapted for the shell. The guest includes notices in `/.sfgui/NOTICES`.
