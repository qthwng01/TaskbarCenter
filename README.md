# TaskbarCenter

Tiện ích siêu nhẹ (≈ 9 KB, Win32 thuần, không CRT) tự căn giữa các nút ứng dụng trên taskbar Windows 10.

## Build
```bat
build.bat
```
Kết quả: `bin\TaskbarCenter.exe` (cần MSVC Build Tools + Windows SDK).

Icon: `icons\*.png` được đóng gói vào `src\app.ico` (nhúng qua `src\app.rc`).

## Dùng
- Chạy `bin\TaskbarCenter.exe` → icon xuất hiện ở khay hệ thống.
- Chuột phải icon: **Khởi động cùng Windows** · **Tạm dừng** · **Thoát** (trả taskbar về bố cục gốc).
- Cài đặt lưu ở `HKCU\Software\TaskbarCenter`; autostart ở `HKCU\...\CurrentVersion\Run`.

## Cách hoạt động
- `SetWinEventHook` (out-of-context, chỉ thread taskbar của explorer) → debounce 80 ms → đo nút bằng MSAA → `SetWindowPos` trên `MSTaskListWClass`.
- Không polling: CPU 0% khi idle. Tự trim working set 3 s sau mỗi lần hoạt động.
- Tự phục hồi khi explorer khởi động lại (`TaskbarCreated`).
