# SF Desktop

[English](README.md) · **Tiếng Việt** · [SF Kernel](https://github.com/assnssters/sf-kernel/blob/main/README.vi.md)

SF Desktop cung cấp các phiên desktop cho SFOS: **KDE Plasma 6.6.7** biên dịch từ [mã nguồn KDE đã ghim](docs/upstream.md), **XFCE4** lấy từ bản phân phối và phiên native X11/Wayland gọn nhẹ. Plasma hiển thị panel, Kickoff, thanh tác vụ và đồng hồ. KWin quản lý cửa sổ X11 của Linux và Win32 của SF.

## XFCE

Ảnh SFOS x86-64 mặc định dùng XFCE. Cài các gói trên máy chủ rồi dựng và khởi động desktop từ thư mục SF Kernel.

```sh
xargs sudo apt-get install -y --no-install-recommends < user/sf-desktop/xfce/ubuntu-26.04.txt
make -j4 xfce-image SFOS_FS=/path/to/sfos.ext4.gz
make xfce-gui
```

Gõ `xstart` tại `sfos#`. Cửa sổ đăng nhập chạy phiên trên tty1; các console khác mở XFCE trực tiếp. Mở **Terminal** từ panel hoặc dùng menu ứng dụng. Nhấn **Alt+Esc** để về Bash và gõ `exit` trên tty1 để tắt máy. Lần dựng đầu stage XFCE vào `/opt/xfce` trong `state/xfce/rootfs.ext4`, các lần khởi động sau dùng lại ổ này. `xstart --resolution WxH` chọn kích thước từ 800×600 đến 1920×1080.

## KDE Plasma

Cài [các gói cần cho Plasma](docs/plasma.vi.md), rồi chạy hai lệnh sau trong thư mục SF Kernel để tạo ảnh raw có thể ghi và khởi động qua USB trong QEMU.

```sh
make -j4 raw DESKTOP=plasma SFOS_FS=/path/to/sfos.ext4.gz
make raw-usb DESKTOP=plasma SF_GUI=1
```

Gõ `xstart` tại `sfos#` rồi mở **Terminal** từ panel. Nhấn **Alt+Esc** để về Bash và gõ `exit` trên tty1 để tắt máy. Để dùng phân vùng gốc trên ổ riêng, chạy `make plasma-gui SFOS_FS=/path/to/sfos.ext4.gz`.

[Cầu nối Win32](plasma/windows.cpp) tạo trực tiếp các điều khiển Qt và KDE cho ứng dụng x64 được hỗ trợ, gồm `KLineEdit`, `QLabel`, nút bấm, hộp kiểm, nút chọn và `QMessageBox`. SF trao đổi văn bản UTF-16, trạng thái và sự kiện qua [giao diện hiển thị](screen.h). KWin quản lý vị trí, khung và cửa sổ nhận phím. Người dùng tự cung cấp ứng dụng Windows.

## Desktop native

Phiên gọn nhẹ này chạy ứng dụng X11, Wayland và cửa sổ Win32 cơ bản cùng lúc. Cài [công cụ biên dịch SF Kernel](https://github.com/assnssters/sf-kernel/blob/main/README.vi.md#biên-dịch-và-khởi-động) trên Linux x86-64. Đặt hai kho cạnh nhau rồi chạy các lệnh sau từ `sf-desktop`.

```sh
make -j6
make -j6 run
```

Nếu mã nguồn kernel ở nơi khác, đặt `KERNEL=/đường/dẫn/sf-kernel`. Tại `sf#`, gõ `xstart` để mở Clock, Memory và Files. Dùng `xstart --empty` để chỉ hiện desktop hoặc `xstart terminal` để mở Bash. Trên ảnh Plasma hoặc XFCE, gõ `/.sfgui/xstart` tại console văn bản để mở phiên native.

| Thao tác | Phím tắt |
| --- | --- |
| Tìm ứng dụng hoặc cài đặt | Alt+Space, gõ tên rồi nhấn Enter |
| Mở thêm cửa sổ Bash | Ctrl+Alt+T |
| Chuyển desktop | Alt+1 hoặc Alt+2 |
| Chuyển cửa sổ đang dùng sang desktop khác | Alt+Shift+1 hoặc Alt+Shift+2 |
| Ẩn hoặc khôi phục các cửa sổ | Alt+D |
| Chuyển cửa sổ | Alt+Tab hoặc Alt+Shift+Tab |
| Phóng to, thu nhỏ hoặc đóng | Alt+Enter, Alt+M hoặc Alt+F4 |
| Chuyển giữa các terminal ảo | Ctrl+Alt+F1 đến F4 |
| Đóng menu hoặc trở về console | Esc, hoặc Alt+Esc trong Terminal |

Bấm biểu tượng ghim để mở, chọn hoặc thu nhỏ ứng dụng. Bấm biểu tượng mạng để xem địa chỉ IPv4 của `sf0` hoặc đồng hồ để xem lịch UTC. Files hiển thị dung lượng và quyền truy cập. Dùng Backspace để lên thư mục cha, F5 để tải lại và Page Up hoặc Page Down để chuyển trang. Clock dùng XCB. Memory đọc `/proc/meminfo` và vẽ biểu đồ qua Wayland.

## Màn hình và Terminal

Mở **Settings** để chọn độ phân giải, tỷ lệ, hình nền và hiệu ứng. **Apply** lưu cấu hình vào `/root/.sf-display` trên SFOS hoặc `/tmp/.sf-display` trên ảnh Bash ngoại tuyến. Tùy chọn dòng lệnh có hiệu lực trong một phiên.

```sh
xstart --resolution 1280x800 --scale 125
xstart --resolution 1920x1080 --scale 150 --no-effects --empty
```

Mặc định là 1024×768 ở tỷ lệ 100%. Tỷ lệ từ 100% đến 200% theo bước 25 điểm phần trăm, với vùng làm việc tối thiểu 800×540 điểm ảnh logic. Ở 1280×800 và 125%, ứng dụng dùng vùng 1024×640.

Mỗi [Terminal](native/terminal.c) có `/dev/pts/N`, lịch sử Bash và nhóm tiến trình riêng. Ctrl+C chỉ ngắt lệnh ở cửa sổ đang dùng. Gõ `exit` để đóng một shell. Terminal dùng X11 và libvterm để hiển thị màu ANSI và màn hình phụ. Bàn phím dùng bố cục Mỹ. Phông chữ hỗ trợ ASCII in được và các ký tự tiếng Việt dựng sẵn.

Mã native dùng [GPL-2.0-or-later](native/COPYING). Xem [ghi công](native/assets/CREDITS.md) và `/.sfgui/NOTICES` trong máy ảo.
