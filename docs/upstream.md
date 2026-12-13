# Plasma source trees

Run `make sources` or `git submodule update --init --depth 1 --jobs 4` to check out all five KDE trees at **Plasma 6.6.7**. Each gitlink points to the commit behind the upstream release tag. The checkouts include sources, translations, build files and the upstream license declarations. A regular SF build uses `native/` and does not download these trees.

| Checkout | Used for reference |
| --- | --- |
| [plasma-desktop](../upstream/plasma-desktop) | Default panel, Kickoff, icon tasks, pager and Show Desktop |
| [plasma-workspace](../upstream/plasma-workspace) | Workspace shell, wallpapers, tray and clock |
| [kwin](../upstream/kwin) | Window management, activation and stacking |
| [libplasma](../upstream/libplasma) | Applets and shell interfaces |
| [breeze](../upstream/breeze) | Light and dark color schemes and decorations |

Use `git submodule status` to see the selected revisions. These are independent KDE projects with their own dependencies. The SF executable runs on the SF display ABI. The [native credits](../native/assets/CREDITS.md) identify the code and artwork used in the port.
