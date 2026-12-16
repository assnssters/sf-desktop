# KDE Plasma trên SFOS

[English](plasma.md) · **Tiếng Việt** · [Các phiên bản mã nguồn](upstream.md)

## Biên dịch và khởi động

Dùng máy chủ Ubuntu 26.04 x86-64 đã cài [công cụ biên dịch SF Kernel](https://github.com/assnssters/sf-kernel/blob/main/README.vi.md#biên-dịch-và-khởi-động) và tải [ảnh SFOS 1.1](https://github.com/assnssters/sfos/releases/tag/v1.1.0). Chạy các lệnh sau trong thư mục **sf-kernel** trên máy chủ. SFOS bên trong máy ảo dùng Ubuntu 24.04.

```sh
git submodule update --init --depth 1 -- user/sf-desktop
sudo apt-get update
xargs sudo apt-get install -y --no-install-recommends < user/sf-desktop/plasma/ubuntu-26.04.txt
make -j4 plasma-image DESKTOP=plasma SFOS_FS=/path/to/sfos-v1.1.0-amd64.ext4.gz
make plasma-gui DESKTOP=plasma
```

Gõ `xstart` ở dấu nhắc `sfos#`. Chờ panel nổi và đồng hồ xuất hiện. Lần đầu mở bằng QEMU TCG có thể mất vài phút. Máy ảo dùng 2304 MiB RAM. Plasma mặc định ở 1280×800, 96 DPI. Thử `xstart --resolution 1600x900` để đổi độ phân giải cho một phiên. Chọn kích thước trong khoảng 800×600 đến 1920×1080 với chiều rộng chia hết cho tám.

Lần đầu tạo ổ, công cụ sao chép SFOS vào `state/plasma/rootfs.ext4`, ước lượng dung lượng cần thêm từ các tệp Plasma đã stage rồi chừa thêm khoảng trống cho ext4. Công cụ chạy `e2fsck` trước và sau khi cài. Bạn có thể dùng ổ `.ext4` của một máy SFOS đã tắt để mang theo các gói và tệp đã có. Những lần sau QEMU dùng lại bản sao này. Để thử bản biên dịch mới trên ổ mới, đặt cùng một `PLASMA_DIR` mới cho cả hai lệnh `make`. Ảnh khởi động của kernel nằm ở `build/sfos/boot.img`.

## Sử dụng

- Khi bật hỗ trợ Windows, **Kickoff → All Applications** liệt kê 31 chương trình biên dịch từ mã nguồn Wine 11.0 đã ghim, gồm Command Prompt, Explorer, Registry Editor, Task Manager, Notepad và WordPad. Ảnh cũng có bốn CPL cho Control Panel. Mức tương thích tùy ứng dụng. Công cụ dòng lệnh mở trong Terminal; nhấn Enter để đóng sau khi xem kết quả.
- Bấm biểu tượng cửa sổ đang dùng trên panel để thu nhỏ và bấm lần nữa để khôi phục. **Alt+F4** đóng cửa sổ. **Alt+Tab** chuyển giữa các cửa sổ.
- Mở **Terminal** từ panel. Chạy `uname -a` và `stty size`, phóng to cửa sổ rồi chạy lại `stty size`. Với bố cục mặc định, vùng chữ tăng từ 18×80 lên 35×138. Để thử `xclock` của Ubuntu, cài `x11-apps` bằng APT rồi gõ `xclock &` trong Terminal.
- Để thêm ứng dụng x64 của bạn, truyền `WIN_APPS=/path/to/program.exe` cho `make plasma-gui` hoặc `make raw DESKTOP=plasma`. Chạy tệp trong `/Windows/Apps/` từ Terminal. `WINDOWS=off` bỏ thư viện Windows.
- **Alt+Esc** kết thúc phiên. Gõ `exit` ở tty1 để đồng bộ ổ và tắt máy. Muốn chạy ứng dụng Memory qua Wayland, thoát Plasma rồi gõ `/.sfgui/xstart` ở console để mở desktop native.

## Thành phần trong máy ảo

`make plasma` tải hai submodule `plasma-desktop` và `plasma-workspace` đã ghim. [CMake](../plasma/CMakeLists.txt) sửa bản sao mã nguồn shell, Kickoff và thanh tác vụ trong thư mục biên dịch. Các thành phần biên dịch từ KDE gồm `plasmashell`, panel, Kickoff, thanh tác vụ, Show Desktop và đồng hồ số. SFOS thay danh sách yêu thích và ứng dụng ghim. Panel giữ công thức chiều cao `2 * Math.ceil(gridUnit * 2.5 / 2)` của KDE, dùng Breeze và phông Noto. Từ kho sf-desktop độc lập, dùng `make plasma JOBS=4` để biên dịch riêng các thành phần này.

[Công cụ đóng gói](../plasma/stage.py) cài các thành phần vừa biên dịch cùng thư viện và plugin cần thiết của Ubuntu vào `/opt/plasma`, bỏ cây ví dụ/kiểm thử và metadata chỉ dành cho nhà phát triển, đồng thời thu hình nền gốc thành JPEG 1920×1080. `sf-corners` bo góc khung cửa sổ KDE qua X11. `xstart` dựng lại chỉ mục ứng dụng sau khi stage các desktop entry. Phiên chạy trên host chọn trình khởi chạy cho bundle riêng của `sfrun --wine`. Máy chủ dùng để thử có Qt 6.10.2, KDE Frameworks 6.24, KWin X11 6.6.4 và Breeze 6.6.5. Các tệp X11 và D-Bus đã có trên ổ SFOS được ưu tiên.

[xstart](../plasma/xstart) chạy D-Bus, Xvfb, dịch vụ phím tắt, Activity Manager và KWin. Khi có mã hoạt động hiện tại, nó mở `plasmashell`. [sf-display](../plasma/display.c) đưa khung hình XWD dùng chung của Xvfb lên màn hình SF và chuyển thao tác chuột, bàn phím qua XTest. [Cầu nối Win32](../plasma/windows.cpp) tạo trực tiếp Qt Widgets trong KWin, gồm `KLineEdit` và các nút chuẩn của KDE. `BUTTON`, `EDIT` một dòng, `STATIC` và các nhóm nút thông dụng của `MessageBox` dùng phông chữ, biểu tượng và kiểu hiển thị của phiên KDE. Ứng dụng nhận chuỗi UTF-16 và sự kiện `WM_COMMAND`. Giới hạn hiện tại là 64 điều khiển mỗi tiến trình và 511 đơn vị mã UTF-16 mỗi điều khiển.

Phiên X11 này phục vụ một người dùng và dùng CPU để vẽ Qt Quick. Hiện chưa có hiệu ứng tổng hợp bằng GPU, phiên Plasma Wayland, desktop portal hay trình quản lý phiên hệ thống. Dùng Alt+Esc và tty1 để thoát và tắt máy. Desktop native hỗ trợ [một phần giao thức Wayland](https://github.com/assnssters/sf-kernel/blob/main/docs/desktop.md#implementation-and-limits).

## Ảnh khởi động một ổ

```sh
make -j4 raw DESKTOP=plasma WINDOWS=win64 SFOS_FS=/path/to/sfos-v1.1.0-amd64.ext4.gz
make raw-usb DESKTOP=plasma SF_GUI=1
make raw-run DESKTOP=plasma SF_GUI=1
```

Lệnh đầu đóng gói bản sao SFOS mới vào `state/raw/sfos-plasma.img`. Hai lệnh tiếp theo dùng cùng ảnh ghi được, lần lượt qua USB và IDE. Tắt máy trước khi đổi cách khởi động. Để đổi đường dẫn, đặt `RAW_IMAGE` trên cả ba lệnh. Ảnh cần BIOS x86-64 hỗ trợ EDD.
