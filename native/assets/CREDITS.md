# SF Desktop resources

The wallpapers are 1024×768 center crops converted to JPEG from
[KDE Plasma wallpapers 6.6.7](https://github.com/KDE/plasma-workspace-wallpapers/tree/v6.6.7).
The images and their adaptations are licensed under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

* [Nuvole, dark](https://github.com/KDE/plasma-workspace-wallpapers/tree/v6.6.7/Nuvole) by Krystian Zajdel
* [Mountain](https://github.com/KDE/plasma-workspace-wallpapers/tree/v6.6.7/Mountain) by Andy Betts
* [Coast](https://github.com/KDE/plasma-workspace-wallpapers/tree/v6.6.7/Coast) by Krystian Zajdel

[Inter](https://github.com/google/fonts/tree/dbfdcd6cf817c18d0ea706577a40d9c490f2d821/ofl/inter) by the Inter Project Authors is distributed under the SIL Open Font License in OFL.txt. The build rasterizes the font into grayscale glyphs. The application icons are drawn by art.py.

Terminal uses [libvterm](https://www.leonerd.org.uk/code/libvterm/) by Paul Evans and grayscale glyphs from [DejaVu Sans Mono](https://dejavu-fonts.github.io/) in regular and bold. The guest includes the libvterm and DejaVu notices in `/.sfgui/NOTICES`.

SF Desktop adapts the shared title bar states from [WinUI TitleBar.xaml](https://github.com/microsoft/microsoft-ui-xaml/blob/fd1299e0675794cb63ad33842895b39ff009570c/controls/dev/TitleBar/TitleBar.xaml). The MIT notice is in WinUI-MIT.txt.

The SF compositor and client code builds on [SF Kernel's display protocols and clients](https://github.com/assnssters/sf-kernel/tree/aabde1d/user/screen). The native shell uses the Plasma 6.6.7 [default panel layout](https://github.com/KDE/plasma-desktop/blob/v6.6.7/layout-templates/org.kde.plasma.desktop.defaultPanel/contents/layout.js), [Kickoff](https://github.com/KDE/plasma-desktop/tree/v6.6.7/applets/kickoff), [task manager](https://github.com/KDE/plasma-desktop/blob/v6.6.7/applets/taskmanager/qml/code/TaskTools.js) and [show desktop](https://github.com/KDE/plasma-desktop/blob/v6.6.7/applets/showdesktop/MinimizeAllController.qml) as references. The window cycling and minimize-all behavior is ported to C. See desktop.c for attribution and COPYING for the GNU GPL version 2. The native code is distributed under GPL-2.0-or-later.
