# Ninja School 3 HD · 0.5

[Tải APK ARM64](NinjaSchool3-arm64.apk?raw=true) · [Mã kiểm tra SHA-256](SHA256SUMS)

Bản thử nghiệm ngoại tuyến dành cho Android 7.0 trở lên, CPU arm64-v8a. Nhấn HD ở góc trái để chuyển về Classic. Nút 123 đổi cụm điều khiển thành các phím số. APK dùng chữ ký debug.

## Mã nguồn

- `Native/cpp/` chứa logic C++ và mã được chuyển từ game Java.
- `Native/Game.java` kết nối game với Android qua JNI.
- `Native/Controls.java` và `Native/Overlay.java` xử lý thao tác và phím ảo.
- `Native/assets.zip` chứa bản đồ, hình ảnh và âm thanh. Script giải nén vào `Native/assets/` trong lần build đầu tiên. Khi sửa tài nguyên, cập nhật lại tệp ZIP trước khi commit.

## Build trên máy cá nhân

Cần JDK 17, Android SDK Platform 34, Build Tools 35.0.0, NDK, zip và unzip. Trên macOS, script dùng SDK trong `~/Library/Android/sdk` và NDK 30.0.14904198 theo mặc định. Có thể đặt `ANDROID_HOME` và `ANDROID_NDK_HOME` để chọn thư mục khác.

```bash
bash Native/build.sh
```

APK mới nằm ở `Native/build/NinjaSchool3-arm64.apk`. Script kiểm tra chữ ký sau khi build. Thư mục gốc giữ bản APK đã thử trên máy ảo. Không đưa khóa ký vào Git.

## GitHub Actions

Chọn **Actions → Build native ARM64 APK → Run workflow** để tạo APK thử nghiệm. Mỗi máy build có thể dùng khóa debug khác nhau. Android chỉ cho cài đè khi chữ ký tương thích.

Bản 0.5 đã được kiểm tra trên máy ảo ARM64 ở màn Tìm Ashiko. Các màn sau và boss chưa được kiểm thử xuyên suốt.
