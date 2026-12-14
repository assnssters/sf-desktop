# Plasma source trees

Run `make plasma-sources` to fetch the two trees used by [the Plasma build](plasma.md). `make sources` checks out all five KDE projects at **Plasma 6.6.7**. Each gitlink points to the commit behind the upstream release tag. The checkouts include sources, translations, build files and upstream license declarations. The standalone native build uses `native/` and skips these downloads.

| Checkout | Role in the SFOS Plasma image |
| --- | --- |
| [plasma-desktop](../upstream/plasma-desktop) | Builds the panel, Kickoff, task manager and Show Desktop. Supplies the shell package and panel layout. |
| [plasma-workspace](../upstream/plasma-workspace) | Builds `plasmashell`, its package plugins, OSD and digital clock. |
| [kwin](../upstream/kwin) | Window management reference. The guest runs Ubuntu's `kwin_x11`. |
| [libplasma](../upstream/libplasma) | Applet and shell interfaces. The build links Ubuntu's Plasma libraries. |
| [breeze](../upstream/breeze) | Style reference. Ubuntu packages provide the theme and decorations. |

Use `git submodule status` to see the selected revisions. The [CMake project](../plasma/CMakeLists.txt) applies the SFOS changes in the build directory. The [native credits](../native/assets/CREDITS.md) identify code and artwork used in `sfscreen`.
