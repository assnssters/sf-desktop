# SF Desktop

[English](README.md) · **Tiếng Việt** · [SF Kernel](https://github.com/assnssters/sf-kernel)

SF Desktop biên dịch **KDE Plasma 6.6.7** cho SFOS từ [mã nguồn KDE đã ghim](docs/upstream.md). Plasma hiển thị desktop, panel, Kickoff, thanh tác vụ và đồng hồ. KWin quản lý cả cửa sổ X11 của Linux và Win32 của SF. Ảnh bên dưới chụp trong máy ảo SFOS ở 1280×800.

![Kickoff của KDE Plasma với năm ứng dụng SFOS yêu thích trong QEMU](docs/plasma-kickoff.png)

Cài các gói trên Ubuntu theo [hướng dẫn biên dịch Plasma](docs/plasma.vi.md). Từ thư mục SF Kernel, chạy `make plasma-gui SFOS_FS=/path/to/sfos.ext4.gz`, rồi gõ `xstart` tại `sfos#`. Bấm biểu tượng menu và gõ `calc` để mở Calculator. Nhấn **Alt+Esc** để trở về Bash.

## Desktop native trong QEMU

Ảnh Bash ngoại tuyến và SFOS tiêu chuẩn dùng `sfscreen`. Phiên này chạy chung ứng dụng X11, Wayland và Windows. Các phím tắt bên dưới dành cho desktop native. Trên ổ Plasma, gõ `/.sfgui/xstart` ở console để mở phiên này.

![SFOS trong QEMU sau khi lưu tệp bằng Notes](docs/desktop.png)

Cài [các gói dùng để biên dịch SF Kernel](https://github.com/assnssters/sf-kernel/blob/main/README.vi.md#biên-dịch-và-chạy-thử) trên Linux x86-64, bao gồm `libvterm-dev`, `fonts-dejavu-mono` và `x11proto-dev`. Đặt `sf-kernel` và `sf-desktop` cạnh nhau rồi chạy hai lệnh sau từ thư mục `sf-desktop`.

```sh
make -j6
make -j6 run
```

Gõ `xstart` ở dấu nhắc `sf#`. Dùng `xstart --empty` để hiện thanh tác vụ và biểu tượng trên màn hình hoặc `xstart files` để mở riêng Files. Nếu mã nguồn kernel ở nơi khác, đặt `KERNEL=/đường/dẫn/sf-kernel`. Chạy `make sources` khi cần tải năm cây mã nguồn KDE.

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
| Đóng menu hoặc trở về console | Esc, hoặc Alt+Esc khi đang dùng Terminal hay Command Prompt |

Bấm biểu tượng trên thanh tác vụ để mở, chọn hoặc thu nhỏ ứng dụng. Các tiện ích Windows đang chạy trên desktop hiện tại xuất hiện bên cạnh Settings. Bấm biểu tượng mạng để xem IPv4 của `sf0`. Bấm giờ để xem lịch theo UTC.

![Menu ứng dụng và ô tìm kiếm của desktop native trong QEMU](docs/launcher.png)

## Màn hình và giao diện

Mở **Settings** trên desktop hoặc tìm `display`. Dùng nút + và − để chỉnh độ phân giải và tỷ lệ. Chọn hình nền, bật hoặc tắt hiệu ứng, rồi bấm **Apply** hoặc nhấn Enter để lưu. Mặc định là 1024×768 ở tỷ lệ 100%. SFOS lưu cấu hình vào `/root/.sf-display`. Ảnh Bash ngoại tuyến lưu vào `/tmp/.sf-display` đến khi tắt máy.

```sh
xstart --resolution 1280x800 --scale 125
xstart --resolution 1920x1080 --scale 150 --no-effects --empty
```

Tham số dòng lệnh áp dụng cho một phiên. Độ phân giải tối đa là 1920×1080. Tỷ lệ từ 100% đến 200% theo bước 25 điểm phần trăm, với vùng làm việc tối thiểu 800×540. Ở 1280×800 và 125%, ứng dụng dùng vùng 1024×640. Khi tắt hiệu ứng, cửa sổ bỏ bóng, menu mở ngay, thanh tác vụ có nền đặc và biểu tượng đứng yên khi rê chuột.

![Tùy chỉnh màn hình và giao diện](docs/wallpaper.png)

## Các cửa sổ Bash độc lập

Gõ `xstart terminal` từ console, rồi nhấn **Ctrl+Alt+T** hoặc chọn **Applications → Terminal** để mở thêm cửa sổ. Gõ `tty` ở từng cửa sổ để xem `/dev/pts/N` tương ứng. Mỗi phiên Bash có thư mục làm việc, lịch sử lệnh và nhóm tiến trình riêng. Ctrl+C chỉ ngắt lệnh ở cửa sổ đang dùng. Esc gửi vào chương trình đang chạy. Gõ `exit` để đóng một cửa sổ hoặc nhấn Alt+Esc để thoát desktop.

![Hai phiên Bash trong QEMU, cửa sổ đầu chạy hello.exe](docs/terminals.png)

[Terminal](native/terminal.c) dùng X11 và libvterm để hiển thị màu ANSI và hỗ trợ màn hình phụ của ứng dụng. Thanh trạng thái ghi tên PTY và kích thước vùng chữ. Ở độ phân giải và tỷ lệ mặc định, `stty size` trả về 18 dòng, 80 cột trước khi nhấn Alt+Enter và 30 dòng, 107 cột sau khi phóng to. Bàn phím dùng bố cục Mỹ. Phông chữ hỗ trợ ASCII in được và các ký tự tiếng Việt dựng sẵn.

## Ứng dụng khác

- **Command Prompt** chạy `cmd.exe` trên PTY riêng. Bấm biểu tượng `cmd.exe` hoặc gõ `xstart terminal --cmd`. Trong cửa sổ này, thử `help`, `dir`, `tasklist` và `exit`.
- **Task Manager** liệt kê tiến trình và mức dùng RAM. Bấm **Reload** để cập nhật. **Explorer** duyệt ổ `C:` và `Z:`. **Registry Editor** duyệt HKCU và HKLM. Gõ `tên=giá trị` bằng ký tự ASCII rồi nhấn Enter để lưu chuỗi đến khi khởi động lại. **Calculator** tính một phép toán với hai số nguyên. Bốn công cụ dùng chung [chương trình Win32](native/winpanel.c).
- **Clock** dùng XCB. Bấm vào định dạng giờ hoặc nhấn phím cách để chuyển giữa 12 giờ và 24 giờ.
- **Memory** đọc `/proc/meminfo` và vẽ tối đa 60 mẫu trên vùng nhớ dùng chung `wl_shm` của Wayland.
- **Files** dùng XCB. Bấm thư mục để mở hoặc bấm tệp để xem dung lượng và quyền truy cập. Backspace đi lên một cấp, F5 tải lại, Page Up và Page Down chuyển trang.
- **Notes** là chương trình PE32+ biên dịch bằng MinGW, vẽ qua `SetDIBitsToDevice`. Dùng phím mũi tên để chỉnh sửa và Ctrl+S để lưu. Notes hỗ trợ chữ ASCII và xuống dòng, tối đa 4 KiB. Đóng cửa sổ sẽ bỏ các thay đổi chưa lưu. Trên SFOS, `C:\Users\root\Documents\Notes.txt` cũng là `/root/Documents/Notes.txt` trong Bash. Ảnh Bash ngoại tuyến lưu ở `/tmp/Notes.txt` đến khi tắt máy.

Để sửa một tệp khác trên SFOS, chạy `xstart notepad.exe Z:/root/Documents/example.txt`. Notepad dùng trình soạn thảo Notes và lưu vào đường dẫn đã chỉ định.

![Task Manager chạy qua Win32 và biểu tượng trên thanh tác vụ SFOS](docs/taskmgr.png)

## Kiểm tra bản đang phát triển

```sh
make -j6 test
make -C ../sf-kernel -j6 test-screen-sfos DESKTOP_SRC="$PWD/native" SFOS_FS=/đường/dẫn/sfos.ext4.gz
```

Lệnh đầu so sánh [screen.h](screen.h) với header trong kernel rồi khởi động ảnh Bash. Lệnh thứ hai dùng bản sao tạm của SFOS. Cả hai đều gửi phím và sự kiện chuột PS/2 qua QMP, sau đó ghi ảnh VGA vào `build/screen*.png` trong thư mục kernel. Xem thêm ảnh [Files](docs/files.png) và [chọn hình nền](docs/wallpaper.png) từ bài kiểm tra SFOS. Các máy chủ hiển thị hỗ trợ [một phần mỗi giao thức](https://github.com/assnssters/sf-kernel/blob/main/docs/desktop.md#implementation-and-limits) cho một người dùng cục bộ.

Mã C dùng [GPL-2.0-or-later](native/COPYING). [Ghi công](native/assets/CREDITS.md) liệt kê tác giả hình nền KDE, phông Inter và DejaVu Sans Mono, libvterm, WinUI và mã Plasma được chuyển sang C. Bản trong máy ảo có thông tin giấy phép tại `/.sfgui/NOTICES`.
