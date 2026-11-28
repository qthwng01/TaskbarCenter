# Taskbar Center

![Platform](https://img.shields.io/badge/Platform-Windows%2010-0078D6?style=flat-square&logo=windows)
![Language](https://img.shields.io/badge/Language-C%2B%2B%20(Pure%20Win32)-00599C?style=flat-square&logo=cplusplus)
![Size](https://img.shields.io/badge/Size-~9%20KB-brightgreen?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-blue?style=flat-square)

Tiện ích siêu nhẹ (**≈ 9 KB**, viết bằng **C++** thuần Win32 API, không phụ thuộc CRT) tự động căn giữa các biểu tượng ứng dụng trên thanh Taskbar của Windows 10.

![alt text](https://markdownviewer.pages.dev/api/image/yX50GH_TbOPoNYsdkYQ6xBu9)
---

## ✨ Tính năng nổi bật

- **Siêu nhẹ.**
- **System Tray.** 
- **Auto Restore.**
- **Tự sắp xếp khi mở thêm ứng dụng.**

---

## 🚀 Cách sử dụng

1. Chạy tệp `TaskbarCenter.exe` — biểu tượng tiện ích sẽ xuất hiện dưới khay hệ thống (System Tray).
2. Chuột phải vào biểu tượng để sử dụng các tùy chọn:
   - **Khởi động cùng Windows:** Tự động chạy ngầm mỗi khi mở máy.
   - **Tạm dừng:** Tạm ngưng việc căn giữa và đưa icon về vị trí mặc định.
   - **Thoát:** Đóng tiến trình và khôi phục hoàn toàn bố cục gốc của Taskbar.

### Vị trí lưu cấu hình (Registry)
- **Cài đặt ứng dụng:** `HKCU\Software\TaskbarCenter`
- **Khởi động cùng hệ thống:** `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`

---

## 🛠️ Hướng dẫn Build (C++)

Dự án được viết bằng **C++** thuần Win32 API và biên dịch trực tiếp không qua thư viện trung gian.

### Yêu cầu môi trường
- **MSVC Build Tools** (Visual Studio C++ Compiler)
- **Windows SDK**

### Các bước thực hiện
Chạy tệp kịch bản biên dịch từ thư mục gốc của dự án:

```bat
build.bat

```
## 🤖 Credits

- **Dev:** Claude Opus 5.5.
- **Tech Stack:** C++ (Pure Win32 API), MSAA, Windows SDK.

---

## 📄 License

Dự án này được phân phối dưới giấy phép **MIT License**. Xem chi tiết tại tệp [LICENSE](LICENSE).
