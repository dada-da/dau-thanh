# Dấu Thanh

Bộ gõ tiếng Việt mã nguồn mở, kiểu Telex và VNI. Hiện có bản Windows;
macOS và Linux sẽ làm sau.

- Chơi game bình thường khi vẫn bật tiếng Việt, chat vẫn gõ được dấu.
- Gõ lẫn tiếng Anh ít bị sai: `data`, `window`, `background` giữ nguyên.
- Gõ tắt, nhập được bảng gõ tắt của UniKey.
- Không cần quyền quản trị. Không gửi dữ liệu ra mạng.

Tải về: [bản mới nhất](https://github.com/dada-da/dau-thanh/releases/latest).
Xem [ứng dụng đã thử](docs/tested-apps.md).

## Dùng trên Windows

Cần Windows 7 SP1 trở lên. Bộ gõ là một file, không cần cài đặt và không cần
quyền quản trị: `DauThanh.exe` cho máy 64-bit, `DauThanh-32bit.exe` cho máy
32-bit.

- Bấm trái vào biểu tượng V/E ở khay để đổi Anh/Việt, bấm đúp để mở bảng
  điều khiển, bấm phải để mở menu.
- Cài đặt nằm trong `DauThanh.ini` cạnh file exe. Nếu thư mục đó không ghi
  được thì nằm trong `%APPDATA%\DauThanh`.
- Trong game, bộ gõ chỉ bỏ dấu khi ô chat đang mở. Game chưa có sẵn thì thêm
  ở "Loại trừ ứng dụng" rồi chọn phím mở chat.
- "Nhớ Anh/Việt theo ứng dụng" trong "Nâng cao": đổi V/E ở ứng dụng nào thì
  chỉ ứng dụng đó nhớ. Mặc định tắt.
- Gõ tắt: "Nâng cao", rồi "Bảng gõ tắt". Nhập được file gõ tắt của UniKey.
  Bảng lưu ở `DauThanh-macro.txt`, cùng định dạng với UniKey.
- Để gỡ: tắt "Khởi động cùng Windows" trong "Nâng cao", bấm "Kết thúc" rồi
  xoá file exe, `DauThanh.ini` và `DauThanh-macro.txt`.

Build bằng MSYS2 UCRT64 hoặc MinGW-w64. Muốn chạy được trên Windows 7 thì
dùng MinGW-w64 với MSVCRT, như trong `.github/workflows/release.yml`:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target dauthanh
```

## Giấy phép

Copyright (C) 2026 Cao Duc Anh

Chương trình này là phần mềm tự do: bạn có thể phân phối lại và/hoặc
sửa đổi nó theo các điều khoản của Giấy phép Công cộng GNU (GNU General
Public License) do Free Software Foundation công bố, phiên bản 3 hoặc
(tùy bạn chọn) bất kỳ phiên bản nào mới hơn.

Chương trình được phát hành với hy vọng nó hữu ích, nhưng KHÔNG KÈM
BẤT KỲ BẢO ĐẢM NÀO; kể cả bảo đảm ngầm định về KHẢ NĂNG THƯƠNG MẠI hay
SỰ PHÙ HỢP CHO MỘT MỤC ĐÍCH CỤ THỂ. Xem Giấy phép Công cộng GNU để biết
chi tiết.

Bạn nhận được một bản sao của giấy phép cùng chương trình này, tại file
[LICENSE](LICENSE). Nếu không, xem <https://www.gnu.org/licenses/>.

Dự án có thêm ngoại lệ cho phép phát hành qua App Store và các kho ứng dụng
khác. Xem [LICENSE-EXCEPTION.md](LICENSE-EXCEPTION.md).

### Lịch sử giấy phép

Các commit trước `cb8c5c0cdb307d9845cfbe1c4b792ad583847d4e` đã được phát hành công khai dưới giấy phép MIT
và vẫn giữ nguyên giấy phép đó. Từ `cb8c5c0cdb307d9845cfbe1c4b792ad583847d4e` trở đi, dự án dùng
GPL-3.0-or-later.

### Dữ liệu bên thứ ba

`tests/case_table.h` được sinh từ Unicode Character Database
(https://www.unicode.org/Public/UCD/latest/), phát hành theo Unicode
License v3.

## Tên gọi

Mã nguồn được cấp phép theo GPL-3.0. **Tên dự án và logo không nằm
trong giấy phép đó.**

Bạn được tự do fork, sửa đổi và phân phối lại mã nguồn theo GPL-3.0.
Nhưng bản đã sửa đổi phải mang tên khác, để người dùng không nhầm lẫn
với bản chính thức.

Bản chính thức duy nhất được phát hành tại
<https://github.com/dada-da/dau-thanh/releases>. Mọi bản tải từ nguồn khác đều không được kiểm chứng.

## Quyền riêng tư

Phần mềm này xử lý mọi phím bạn gõ. Vì vậy:

- Không gửi bất kỳ dữ liệu nào lên mạng
- Không thu thập số liệu thống kê, không telemetry
- Không tự động cập nhật
- Không ghi log nội dung gõ

Toàn bộ mã nguồn công khai để bạn tự kiểm chứng những điều trên.
Mỗi bản phát hành đều kèm checksum SHA-256.

## Code signing policy

Các bản hiện tại chưa có chữ ký số. Ai được duyệt, file nào được ký và cam kết
quyền riêng tư: xem [Code signing policy](CODE_SIGNING_POLICY.md).
