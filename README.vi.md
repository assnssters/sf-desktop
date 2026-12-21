# SF Desktop

[English](README.md) · **Tiếng Việt** · [SF Kernel](https://github.com/assnssters/sf-kernel/blob/main/README.vi.md)

SF Desktop cung cấp phiên desktop cho SFOS: **XFCE4**, lấy từ bản phân phối và stage vào ổ SFOS. Phiên chạy Xvfb, trình quản lý cửa sổ, panel và desktop XFCE, cùng cầu nối `sf-display` để đưa framebuffer X11 lên màn hình SF và chuyển tiếp sự kiện bàn phím, chuột.

## XFCE

Ảnh SFOS x86-64 mặc định dùng XFCE. Cài các gói trên máy chủ rồi dựng và khởi động desktop từ thư mục SF Kernel.

```sh
xargs sudo apt-get install -y --no-install-recommends < user/sf-desktop/xfce/ubuntu-26.04.txt
make -j4 xfce-image SFOS_FS=/path/to/sfos.ext4.gz
make xfce-gui
```

Gõ `xstart` tại `sfos#`. Cửa sổ đăng nhập chạy phiên trên tty1; các console khác mở XFCE trực tiếp. Mở **Terminal** từ panel hoặc dùng menu ứng dụng. Nhấn **Alt+Esc** để về Bash và gõ `exit` trên tty1 để tắt máy. Lần dựng đầu stage XFCE vào `/opt/xfce` trong `state/xfce/rootfs.ext4`, các lần khởi động sau dùng lại ổ này. `xstart --resolution WxH` chọn kích thước từ 800×600 đến 1920×1080.

Phiên khởi động D-Bus, Xvfb ở độ phân giải yêu cầu, `xfsettingsd`, `xfwm4`, `xfce4-panel`, `xfdesktop` rồi `sf-display`. Chương trình XFCE và thư viện nằm trong `/opt/xfce` với loader riêng và RPATH; tài nguyên X11 và D-Bus dùng chung từ ổ SFOS. Xem [stage.py](xfce/stage.py) để biết các chương trình được stage và [xstart](xfce/xstart) cho môi trường phiên.

## Màn hình và Terminal

`xstart` nhận `--resolution WxH` và `--login`. Mặc định là 1280×800 ở 96 DPI. Chiều rộng phải chia hết cho tám trong khoảng 800×600 đến 1920×1080. Cầu nối `sf-display` mmap framebuffer XWD dùng chung của Xvfb, đặt chế độ video SF, chuyển sự kiện bàn phím và chuột của SF qua XTest rồi đưa các điểm ảnh thay đổi lên framebuffer.

Terminal XFCE có `/dev/pts/N`, lịch sử Bash và nhóm tiến trình riêng. Ctrl+C chỉ ngắt lệnh ở cửa sổ đang dùng và `exit` đóng một shell. Phông chữ hỗ trợ ASCII in được và các ký tự tiếng Việt dựng sẵn.
