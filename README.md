# Simhi Office

Simhi Office là nền tảng bộ ứng dụng văn phòng desktop **offline-first**, viết bằng C++23 và Qt 6, ưu tiên Debian/Linux. Không yêu cầu tài khoản hoặc Internet khi sử dụng. Repository sử dụng giấy phép MIT.

## Trạng thái: MVP nền tảng 0.1

Đây **chưa phải** bộ Office hoàn chỉnh và chưa tương thích Microsoft Office. Các ứng dụng hiện có:

- **Office Hub:** tạo tài liệu, mở tệp, tối đa 10 tài liệu gần đây (đường dẫn lưu bằng `QSettings` trên máy).
- **Simhi Word:** thanh công cụ theo nhóm Trang đầu/Chèn/Xem lại; chọn phông, cỡ, màu, đậm/nghiêng/gạch chân/gạch ngang, kiểu tiêu đề, căn lề, danh sách; chèn bảng, ảnh, liên kết; hoàn tác/làm lại, tìm và thay thế, đếm từ, zoom và xuất PDF. Mở/lưu TXT UTF-8 và `.simhiword` (JSON chứa HTML của Qt; phiên bản 2 nhúng ảnh). Lưu TXT sẽ mất định dạng, bảng và ảnh và có cảnh báo.
- **Simhi Excel:** chỉnh sửa ô và mở/lưu CSV UTF-8, hỗ trợ dấu phẩy, dấu ngoặc kép và xuống dòng trong trường. Dữ liệu ô là văn bản thuần, **không tính công thức**. Lưới mới có 100 hàng × 26 cột; tệp nhập được giới hạn 1.000 hàng × 256 cột. CSV không lưu định dạng.
- **Simhi PowerPoint:** phác thảo nhiều trang chiếu dạng văn bản, thêm/xóa trang và lưu `.simhislides` (JSON). Chưa có bố cục, trình chiếu hoặc đối tượng đồ họa.
- Hỏi trước khi đóng/mở đè lên tài liệu có thay đổi; ghi tệp bằng `QSaveFile` để tránh thay thế tệp khi ghi thất bại.

**Chưa hỗ trợ DOCX, XLSX, PPTX, ODF, SQLite, biểu đồ, animation, autosave hoặc recovery.** Không đổi đuôi các tệp nội bộ thành định dạng Office. Tương thích OOXML và bảo toàn nội dung khi mở/lưu là mục tiêu quan trọng, nhưng cần engine, bộ kiểm thử và các quyết định thư viện riêng trước khi có thể tuyên bố hỗ trợ.

## Build trên Debian 12+

Cần compiler hỗ trợ C++23, CMake ≥ 3.21, Ninja, Qt ≥ 6.4 (Core, Gui, Widgets, PrintSupport và Test). Ví dụ:

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev dpkg-dev file
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/simhi-office
```

Tắt test nếu không cần Qt Test: `-DBUILD_TESTING=OFF`. Xây gói DEB trên Debian với `cmake --build build --target package`; CPack dùng `dpkg-shlibdeps` để xác định phụ thuộc runtime. Cài gói tạo ra bằng `sudo apt install ./build/simhi-office-*.deb`. Workflow GitHub Actions cũng build và kiểm thử trong container Debian 12, rồi tải gói DEB lên mục artifacts của lượt chạy. Cần kiểm thử gói trên hệ đích trước khi phát hành.

## AppImage (Linux x86_64)

GitHub Actions build AppImage trong container Debian 12 và tải lên artifact `simhi-office-appimage-x86_64`. Tải và giải nén artifact, sau đó chạy:

```sh
chmod +x Simhi-Office-x86_64.AppImage
./Simhi-Office-x86_64.AppImage
```

Bản này nhắm đến hệ Linux x86_64 có glibc từ Debian 12 trở lên, không đảm bảo chạy trên các bản phân phối cũ hơn. Một số hệ thống cần cài FUSE 2 để chạy AppImage; nếu không có FUSE, có thể chạy với `./Simhi-Office-x86_64.AppImage --appimage-extract-and-run`. Gói được tạo bằng linuxdeploy và plugin Qt tải từ GitHub, không cần mạng khi dùng ứng dụng.

## Cấu trúc

- `Core/`: CSV và file I/O dùng chung.
- `Shared/`: chức năng cửa sổ editor, vòng đời tài liệu và lưu an toàn.
- `OfficeHub/`: launcher và tài liệu gần đây.
- `SimhiWord/`, `SimhiExcel/`, `SimhiPowerPoint/`: các editor.
- `Resources/`: desktop entry và biểu tượng.
- `Tests/`: kiểm thử core; `CMakeLists.txt` cấu hình build, test và gói DEB.

## Hướng phát triển

1. Hoàn thiện mô hình tài liệu chung, SQLite cho metadata và kiểm thử xử lý tệp lỗi.
2. Tích hợp thư viện ZIP/XML và xây các bộ đọc/ghi OOXML với test tương thích và round-trip; không tuyên bố bảo toàn bố cục, font, công thức, biểu đồ hay hiệu ứng khi chưa kiểm chứng.
3. Mở rộng Word (bảng/ảnh), spreadsheet (công thức/charts), presentation (layout/objects), rồi đến ODF.
4. Thêm autosave/recovery, templates, settings/theme và kiểm thử đóng gói Debian. Cloud/AI là tùy chọn, không phụ thuộc vào mạng.

Simhi Word tham khảo phạm vi tính năng của [WordCraft](https://github.com/storytold/wordcraft), không sử dụng mã nguồn WordCraft; hai dự án dùng engine và định dạng khác nhau. Đây không phải bản sao đầy đủ: chưa có DOCX, track changes, chú thích, mail merge, trình bày trang chính xác hay kiểm tra chính tả. HTML nội bộ dùng tập con do Qt hỗ trợ, không bảo đảm giữ nguyên mọi nội dung rich text dán từ ứng dụng khác. Ảnh được nhúng khi lưu `.simhiword`, tối đa 40 triệu pixel/ảnh và 100 MB/tài liệu. Các tệp `.simhiword` phiên bản 1 vẫn mở được; phiên bản 2 không mở được trong các bản Simhi Office cũ. Định dạng nội bộ còn thử nghiệm, chưa đảm bảo ổn định lâu dài. Hãy giữ bản sao lưu tài liệu quan trọng.
