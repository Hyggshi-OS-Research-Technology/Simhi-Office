# Simhi Office

Simhi Office là nền tảng bộ ứng dụng văn phòng desktop **offline-first**, viết bằng C++23 và Qt 6, ưu tiên Debian/Linux. Không yêu cầu tài khoản hoặc Internet khi sử dụng. Repository sử dụng giấy phép MIT.

## Trạng thái: MVP nền tảng 0.1

Đây **chưa phải** bộ Office hoàn chỉnh và chưa tương thích Microsoft Office. Các ứng dụng hiện có:

- **Office Hub:** tạo tài liệu, mở tệp, tối đa 10 tài liệu gần đây (đường dẫn lưu bằng `QSettings` trên máy).
- **Simhi Word:** giao diện theo bố cục quen thuộc của Microsoft Word: thanh tiêu đề xanh có Quick Access (Lưu, Hoàn tác, Làm lại) và ô "Cho tôi biết bạn muốn làm gì…" (Alt+Q, tìm và chạy lệnh theo tên); ruy-băng gồm tab Tệp (mở menu tệp) và 7 tab Trang đầu, Chèn, Bố cục, Tham chiếu, Thư tín, Xem lại, Xem, mỗi tab chia nhóm có nhãn, nút lớn/nhỏ, menu thả xuống (chọn màu, lưới chọn cỡ bảng, thư viện kiểu); tab "Bố cục bảng" chỉ hiện khi con trỏ nằm trong bảng; thước kẻ cố định phía trên; màn hình soạn thảo chia trang thật như chế độ Print Layout của Word (từng trang có khoảng cách xám giữa các trang, lề trên/dưới áp dụng cho mỗi trang, ngắt trang được tôn trọng, đầu/chân trang và số trang vẽ ngay trên từng trang); cửa sổ không viền với thanh tiêu đề tự vẽ (kéo để di chuyển, nhấp đôi để phóng to, đổi cỡ ở mép); chế độ tối phủ toàn bộ ruy-băng, biểu tượng, menu và hộp thoại; chọn ảnh (nhấp vào ảnh) để hiện tab "Định dạng ảnh": xoay trái/phải/tùy góc, lật ngang/dọc, đổi kích thước, về kích thước gốc, vừa chiều rộng, cắt, thang xám, đảo màu, xóa, và kéo bốn góc ảnh để co giãn; thanh trạng thái có "Trang N / M" theo vị trí con trỏ, số từ, ngôn ngữ và thanh thu phóng 50–200% (thu phóng thật, không đổi cách ngắt trang). Cách chia trang trên màn hình và khi xuất PDF/in dùng cùng engine văn bản nhưng đo ở độ phân giải khác nhau, nên với tài liệu dài số trang có thể lệch 1 trang.
  - *Định dạng:* phông, cỡ, màu, đậm/nghiêng/gạch chân/gạch ngang, chỉ số trên/dưới, tô sáng, đổi hoa/thường (giữ định dạng), xóa định dạng, cọ định dạng, căn lề, danh sách, thụt lề, giãn dòng, khoảng cách đoạn; thư viện kiểu: thường, Tiêu đề 1–3, Tựa đề, Phụ đề, Trích dẫn.
  - *Chèn:* bảng (thêm/xóa hàng–cột, gộp/tách ô, hàng tiêu đề), ảnh, liên kết, ngắt trang, đường kẻ, ngày, ký hiệu.
  - *Bố cục:* khổ giấy (A3/A4/A5/Letter/Legal), hướng giấy, lề (có sẵn mẫu), đầu trang/chân trang, đánh số trang — lưu cùng tệp `.simhiword` và dùng khi xuất PDF/in.
  - *Tham chiếu:* mục lục (số trang tính bằng đúng bộ phân trang của PDF, cập nhật được), chú thích hình/bảng đánh số tự động, ngăn điều hướng theo tiêu đề.
  - *Thư tín:* trộn thư từ CSV với trường `{{Tên trường}}`, mỗi bản ghi một trang.
  - *Xem lại:* tìm/thay thế (phân biệt hoa thường, cả từ, biểu thức chính quy), thống kê (trang, từ, ký tự, đoạn, câu, thời gian đọc), mục tiêu số từ, đếm từ phần đang chọn.
  - *Xem:* zoom, chế độ tối, dấu định dạng, chế độ đọc, chế độ tập trung (F11/Esc).
  - *Tệp:* mở/lưu `.simhiword`, TXT, Markdown, HTML (UTF-8); xuất PDF, HTML (ảnh nhúng), Markdown, ODT; in; tạo từ mẫu (Báo cáo, Thư/Đơn, Sơ yếu lý lịch, Biên bản họp). Lưu TXT/Markdown mất định dạng và có cảnh báo.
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

Simhi Word tham khảo phạm vi tính năng của [WordCraft](https://github.com/storytold/wordcraft), không sử dụng mã nguồn WordCraft; hai dự án dùng engine và định dạng khác nhau. Đây không phải bản sao đầy đủ: chưa có DOCX, track changes, chú thích (comments), chú thích cuối trang, nhiều cột, bao quanh ảnh bằng văn bản, kiểm tra chính tả/ngữ pháp, macro, hay bố cục trang chính xác từng dòng như Word (chia trang hiển thị bằng engine văn bản của Qt: chưa có kiểm soát dòng mồ côi/góa, giữ đoạn cùng trang, hay bảng ngắt ngang trang). Mục lục là bản chụp tại thời điểm chèn (dùng "Cập nhật mục lục" sau khi sửa). Đầu/chân trang là một dòng chữ chung cho mọi trang (không soạn trực tiếp trên trang, đặt qua tab Chèn). Chế độ tối chỉ đổi nền khung soạn thảo; văn bản đã đặt màu tường minh giữ nguyên màu. HTML nội bộ dùng tập con do Qt hỗ trợ, không bảo đảm giữ nguyên mọi nội dung rich text dán từ ứng dụng khác. Ảnh được nhúng khi lưu `.simhiword`, tối đa 40 triệu pixel/ảnh và 100 MB/tài liệu. Các tệp `.simhiword` phiên bản 1 vẫn mở được; phiên bản 2 không mở được trong các bản Simhi Office cũ. Thiết lập trang nằm ở khóa tùy chọn `page` của tệp và bị các bản cũ bỏ qua. Định dạng nội bộ còn thử nghiệm, chưa đảm bảo ổn định lâu dài. Hãy giữ bản sao lưu tài liệu quan trọng.
