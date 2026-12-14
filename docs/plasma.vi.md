# KDE Plasma trên SFOS

[English](plasma.md) · **Tiếng Việt** · [Các phiên bản mã nguồn](upstream.md)

![Bash, xclock của Ubuntu và Notes Win32 chạy trong KWin trên SFOS](plasma-apps.png)

## Biên dịch và khởi động

Dùng máy chủ Ubuntu 26.04 x86-64 đã cài [công cụ biên dịch SF Kernel](https://github.com/assnssters/sf-kernel/blob/main/README.vi.md#biên-dịch-và-chạy-thử) và tải [ảnh SFOS 1.1](https://github.com/assnssters/sfos/releases/tag/v1.1.0). Chạy các lệnh sau trong thư mục **sf-kernel** trên máy chủ. SFOS bên trong máy ảo dùng Ubuntu 24.04.

```sh
git submodule update --init --depth 1 -- user/sf-desktop
sudo apt-get update
xargs sudo apt-get install -y --no-install-recommends < user/sf-desktop/plasma/ubuntu-26.04.txt
make -j4 plasma-image SFOS_FS=/path/to/sfos-v1.1.0-amd64.ext4.gz
make plasma-gui
```

Gõ `xstart` ở dấu nhắc `sfos#`. Chờ panel nổi và đồng hồ xuất hiện. Lần đầu mở bằng QEMU TCG có thể mất vài phút. Máy ảo dùng 2304 MiB RAM. Plasma mặc định ở 1280×800, 96 DPI. Thử `xstart --resolution 1600x900` để đổi độ phân giải cho một phiên. Chọn kích thước trong khoảng 800×600 đến 1920×1080 với chiều rộng chia hết cho tám.

Lần đầu tạo ổ, công cụ sao chép SFOS vào `state/plasma/rootfs.ext4`, tăng dung lượng thêm 768 MiB và chạy `e2fsck` trên bản sao trước và sau khi cài. Bạn có thể dùng ổ `.ext4` của một máy SFOS đã tắt để mang theo các gói và tệp đã có. Những lần sau QEMU dùng lại bản sao này. Để thử bản biên dịch mới trên ổ mới, đặt cùng một `PLASMA_DIR` mới cho cả hai lệnh `make`. Ảnh khởi động của kernel nằm ở `build/sfos/boot.img`.

## Sử dụng

- Bấm **Kickoff**, gõ `calc` rồi nhấn Enter. Gõ `6*7` và Enter để tính. **Alt+F4** đóng cửa sổ. **Alt+Tab** chuyển giữa các cửa sổ.
- Mở **Terminal** từ panel. Chạy `uname -a` và `stty size`, phóng to cửa sổ rồi chạy lại `stty size`. Với bố cục mặc định, vùng chữ tăng từ 18×80 lên 35×138. Để thử `xclock` của Ubuntu, cài `x11-apps` bằng APT rồi gõ `xclock &` trong Terminal.
- Mở **Notes**, nhập một dòng và nhấn **Ctrl+S**. Dùng `cat /root/Documents/Notes.txt` trong Bash để đọc lại. Bấm biểu tượng của cửa sổ đang dùng trên panel để thu nhỏ và bấm lần nữa để khôi phục.
- **Alt+Esc** kết thúc phiên. Gõ `exit` ở tty1 để đồng bộ ổ và tắt máy. Muốn chạy ứng dụng Memory qua Wayland, thoát Plasma rồi gõ `/.sfgui/xstart` ở console để mở desktop native.

![Kết quả tìm kiếm trong Kickoff và Calculator Win32 hiển thị 42](plasma-calculator.png)

## Thành phần trong máy ảo

`make plasma` tải hai submodule `plasma-desktop` và `plasma-workspace` đã ghim. [CMake](../plasma/CMakeLists.txt) sửa bản sao mã nguồn shell, Kickoff và thanh tác vụ trong thư mục biên dịch. Các thành phần biên dịch từ KDE gồm `plasmashell`, panel, Kickoff, thanh tác vụ, Show Desktop và đồng hồ số. SFOS thay danh sách yêu thích và ứng dụng ghim. Panel giữ công thức chiều cao `2 * Math.ceil(gridUnit * 2.5 / 2)` của KDE, dùng Breeze và phông Noto. Từ kho sf-desktop độc lập, dùng `make plasma JOBS=4` để biên dịch riêng các thành phần này.

[Công cụ đóng gói](../plasma/stage.py) cài các thành phần vừa biên dịch cùng thư viện và plugin của Ubuntu vào `/opt/plasma`, với trình nạp ELF và đường dẫn thư viện riêng. Máy chủ dùng để thử có Qt 6.10.2, KDE Frameworks 6.24, KWin X11 6.6.4 và Breeze 6.6.5. Công cụ ưu tiên các tệp X11 và D-Bus đã có trên ổ SFOS.

[xstart](../plasma/xstart) chạy D-Bus, Xvfb, dịch vụ phím tắt, Activity Manager và KWin. Khi có mã hoạt động hiện tại, nó mở `plasmashell`. [sf-display](../plasma/display.c) đưa khung hình XWD dùng chung của Xvfb lên màn hình SF và chuyển thao tác chuột, bàn phím qua XTest. [Cầu nối Win32](../plasma/windows.c) đưa từng cửa sổ sang X11 để KWin quản lý khung, vị trí và cửa sổ nhận phím. `WM_CLASS` khớp với tệp `.desktop` giúp panel nhóm ứng dụng vào đúng biểu tượng ghim.

Phiên X11 này phục vụ một người dùng và dùng CPU để vẽ Qt Quick. Hiện chưa có hiệu ứng tổng hợp bằng GPU, phiên Plasma Wayland, desktop portal hay trình quản lý phiên hệ thống. Dùng Alt+Esc và tty1 để thoát và tắt máy. Desktop native hỗ trợ [một phần giao thức Wayland](https://github.com/assnssters/sf-kernel/blob/main/docs/desktop.md#implementation-and-limits).

## Kiểm tra trên ổ mới

```sh
make test-plasma PLASMA_DIR=build/plasma-test SFOS_FS=/path/to/sfos-v1.1.0-amd64.ext4.gz
```

Bài thử QMP khởi động từ snapshot, điều khiển chuột và bàn phím PS/2, đối chiếu hình VGA, đọc lại nội dung Notes và kích thước PTY, mở lại Plasma rồi kiểm tra tắt máy. Xem `build/plasma.log` và `build/plasma-*.png`. Bài thử dùng panel mặc định và thư mục người dùng mới.
