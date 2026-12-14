# SF Desktop

[English](README.md) · **Tiếng Việt** · [SF Kernel](https://github.com/assnssters/sf-kernel)

SF Desktop chạy ứng dụng X11, Wayland và Windows trong cùng một phiên đồ họa 1024×768. Gõ `xstart` ở Bash trong cửa sổ QEMU để mở Clock, Memory và Notes. Từ menu **Applications**, bạn có thể mở Files, Terminal và chọn hình nền.

![SFOS trong QEMU sau khi lưu tệp bằng Notes](docs/desktop.png)

Chương trình `sfscreen` được viết bằng C cho SF Kernel. Thanh tác vụ, menu ứng dụng và cách quản lý cửa sổ dựa trên [KDE Plasma 6.6.7](docs/upstream.md). Kho này ghim mã nguồn của năm dự án KDE để tham khảo và phát triển. Bản chạy trên SF dùng [mã C trong native](native/) và không cần cài Qt hay KWin trong máy ảo.

## Chạy trong QEMU

Cài [các gói dùng để biên dịch SF Kernel](https://github.com/assnssters/sf-kernel/blob/main/README.vi.md#biên-dịch-và-chạy-thử) trên Linux x86-64, bao gồm `libvterm-dev`, `fonts-dejavu-mono` và `x11proto-dev`. Đặt `sf-kernel` và `sf-desktop` cạnh nhau rồi chạy hai lệnh sau từ thư mục `sf-desktop`.

```sh
make -j6
make -j6 run
```

Gõ `xstart` ở dấu nhắc `sf#`. Dùng `xstart --empty` để chỉ mở thanh tác vụ hoặc `xstart files` để mở riêng Files. Nếu mã nguồn kernel ở nơi khác, đặt `KERNEL=/đường/dẫn/sf-kernel`. Chạy `make sources` khi cần tải năm cây mã nguồn KDE.

| Thao tác | Phím tắt |
| --- | --- |
| Tìm ứng dụng và cài đặt | Alt+Space, gõ tên rồi nhấn Enter |
| Mở thêm cửa sổ Bash | Ctrl+Alt+T |
| Chuyển desktop | Alt+1 hoặc Alt+2 |
| Chuyển cả cửa sổ đang dùng | Alt+Shift+1 hoặc Alt+Shift+2 |
| Ẩn hoặc khôi phục các cửa sổ vừa ẩn | Alt+D |
| Chuyển cửa sổ | Alt+Tab hoặc Alt+Shift+Tab |
| Phóng to, thu nhỏ hoặc đóng | Alt+Enter, Alt+M hoặc Alt+F4 |
| Chuyển giữa bốn terminal | Ctrl+Alt+F1 đến F4 |
| Đóng menu hoặc trở về console | Esc, hoặc Alt+Esc khi đang dùng Terminal |

Bấm biểu tượng trên thanh tác vụ để mở, chọn hoặc thu nhỏ ứng dụng. Bấm biểu tượng mạng để xem IPv4 của `sf0`. Bấm giờ để xem lịch theo UTC. Tìm `wallpaper` để chọn Nuvole, Mountain hoặc Coast cho phiên đang chạy.

## Các cửa sổ Bash độc lập

Gõ `xstart terminal` từ console, rồi nhấn **Ctrl+Alt+T** hoặc chọn **Applications → Terminal** để mở thêm cửa sổ. Gõ `tty` ở từng cửa sổ để xem `/dev/pts/N` tương ứng. Mỗi phiên Bash có thư mục làm việc, lịch sử lệnh và nhóm tiến trình riêng. Ctrl+C chỉ ngắt lệnh ở cửa sổ đang dùng. Esc gửi vào chương trình đang chạy. Gõ `exit` để đóng một cửa sổ hoặc nhấn Alt+Esc để thoát desktop.

![Hai phiên Bash trong QEMU, cửa sổ đầu chạy hello.exe](docs/terminals.png)

[Terminal](native/terminal.c) dùng X11 và libvterm để hiển thị màu ANSI và hỗ trợ màn hình phụ của ứng dụng. Thanh trạng thái ghi tên PTY và kích thước vùng chữ. Gõ `stty size` trước và sau khi nhấn Alt+Enter để xem kích thước chuyển từ 18 dòng, 80 cột sang 30 dòng, 107 cột. Bàn phím dùng bố cục Mỹ. Phông chữ hỗ trợ ASCII in được và các ký tự tiếng Việt dựng sẵn.

## Ứng dụng khác

- **Clock** dùng XCB. Bấm vào định dạng giờ hoặc nhấn phím cách để chuyển giữa 12 giờ và 24 giờ.
- **Memory** đọc `/proc/meminfo` và vẽ tối đa 60 mẫu trên vùng nhớ dùng chung `wl_shm` của Wayland.
- **Files** dùng XCB. Bấm thư mục để mở hoặc bấm tệp để xem dung lượng và quyền truy cập. Backspace đi lên một cấp, F5 tải lại, Page Up và Page Down chuyển trang.
- **Notes** là chương trình PE32+ biên dịch bằng MinGW, vẽ qua `SetDIBitsToDevice`. Dùng phím mũi tên để chỉnh sửa và Ctrl+S để lưu. Notes hỗ trợ chữ ASCII và xuống dòng, tối đa 4 KiB. Đóng cửa sổ sẽ bỏ các thay đổi chưa lưu. Trên SFOS, `C:\Users\root\Documents\Notes.txt` cũng là `/root/Documents/Notes.txt` trong Bash. Ảnh Bash ngoại tuyến lưu ở `/tmp/Notes.txt` đến khi tắt máy.

![Menu tìm ứng dụng trên SFOS](docs/launcher.png)

## Kiểm tra bản đang phát triển

```sh
make -j6 test
make -C ../sf-kernel -j6 test-screen-sfos DESKTOP_SRC="$PWD/native" SFOS_FS=/đường/dẫn/sfos.ext4.gz
```

Lệnh đầu so sánh [screen.h](screen.h) với header trong kernel rồi khởi động ảnh Bash. Lệnh thứ hai dùng bản sao tạm của SFOS. Cả hai đều gửi phím và sự kiện chuột PS/2 qua QMP, sau đó ghi ảnh VGA vào `build/screen*.png` trong thư mục kernel. Xem thêm ảnh [Files](docs/files.png) và [chọn hình nền](docs/wallpaper.png) từ bài kiểm tra SFOS. Các máy chủ hiển thị hỗ trợ [một phần mỗi giao thức](https://github.com/assnssters/sf-kernel/blob/main/docs/desktop.md#implementation-and-limits) cho một người dùng cục bộ.

Mã C dùng [GPL-2.0-or-later](native/COPYING). [Ghi công](native/assets/CREDITS.md) liệt kê tác giả hình nền KDE, phông Inter và DejaVu Sans Mono, libvterm, WinUI và mã Plasma được chuyển sang C. Bản trong máy ảo có thông tin giấy phép tại `/.sfgui/NOTICES`.
