# SF Desktop

**English** · [Tiếng Việt](README.vi.md) · [SF Kernel](https://github.com/assnssters/sf-kernel)

SF Desktop provides the desktop session for SFOS: **XFCE4**, staged from the distribution onto the SFOS volume. The session runs Xvfb, the XFCE window manager, panel and desktop, and an `sf-display` bridge that presents the X11 framebuffer on SF video and forwards input.

## XFCE

The x86-64 SFOS image uses XFCE by default. Install the host packages, then build and boot the desktop from the SF Kernel checkout.

```sh
xargs sudo apt-get install -y --no-install-recommends < user/sf-desktop/xfce/ubuntu-26.04.txt
make -j4 xfce-image SFOS_FS=/path/to/sfos.ext4.gz
make xfce-gui
```

Type `xstart` at `sfos#`. The login window runs the session on tty1; other consoles start XFCE directly. Open **Terminal** from the panel, or use the application menu. **Alt+Esc** returns to Bash and `exit` on tty1 shuts down SFOS. The first build stages XFCE under `/opt/xfce` in `state/xfce/rootfs.ext4` and later boots reuse it. `xstart --resolution WxH` selects a size from 800×600 to 1920×1080.

The session starts D-Bus, Xvfb at the requested resolution, `xfsettingsd`, `xfwm4`, `xfce4-panel` and `xfdesktop`, then `sf-display`. XFCE binaries and their libraries live under `/opt/xfce` with a private loader and RPATH; X11 and D-Bus resources are shared from the SFOS volume. See [stage.py](xfce/stage.py) for the staged programs and [xstart](xfce/xstart) for the session environment.

## Display and terminals

`xstart` accepts `--resolution WxH` and `--login`. The default is 1280×800 at 96 DPI. Widths must be multiples of eight within 800×600 to 1920×1080. The `sf-display` bridge mmaps Xvfb's shared XWD framebuffer, sets the SF video mode, replays SF keyboard and mouse input through XTest and flips damaged pixels to the framebuffer.

The XFCE terminal has its own `/dev/pts/N`, Bash history and foreground job. Ctrl+C interrupts the focused job and `exit` closes one shell. The font covers printable ASCII and precomposed Vietnamese characters.
