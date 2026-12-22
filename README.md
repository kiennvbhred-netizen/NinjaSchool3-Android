# Ninja School 3 · Huyết Nguyệt HD 4.0HI Fix1

[Tải APK ARM64](https://github.com/kiennvbhred-netizen/NinjaSchool3-Android/releases/download/v4.0HI-Fix1/HuyetNguyet-HD-4.0HI-Fix1-arm64.apk) · [Bản phát hành thử](https://github.com/kiennvbhred-netizen/NinjaSchool3-Android/releases/tag/v4.0HI-Fix1) · [SHA-256](SHA256SUMS)

Bản thử nghiệm cho Android 7.0 trở lên, arm64-v8a. Ứng dụng vẫn mang tên Ninja School 3 và mã gói `local.ns3`. APK dùng chữ ký debug. Sao lưu tiến trình trước khi cài thử. Nếu chữ ký khác bản đang dùng, tránh gỡ bản cũ khi chưa có bản sao dữ liệu.

## Nội dung

- Kết nối Phong ấn Ounio và thế giới Huyết Nguyệt qua cổng 14 ↔ 101.
- HUD HD dùng chung, nút Menu, joystick góc dưới trái và bình nhanh HP/MP.
- Nhiệm vụ, đấu trường thần kiếm, rèn kiếm, âm thanh và ba mức độ khó.

Bản này đang kiểm thử đồng bộ vật phẩm và các thao tác trong Menu giữa hai thế giới.

## Build APK

Cần JDK 17, Android SDK Platform 34, Build Tools 35.0.0, Android NDK, bash, curl, shasum, zip và unzip. Đặt ANDROID_HOME và ANDROID_NDK_HOME theo máy.

```bash
bash Native/build.sh
```

Lần đầu build, script tải gói tài nguyên HD từ Releases và kiểm tra SHA-256 trước khi giải nén. Khi build ngoại tuyến, đặt HuyetNguyet-4.0HI-assets.zip trong Native trước khi chạy. APK nằm trong Native/build/NinjaSchool3-arm64.apk. Khóa ký riêng của máy không nằm trong kho.

Mặc định bật các tính năng HD qua Native/on.sh. Dùng HN_HD=0 nếu muốn tự đặt từng cờ. Để kiểm thử logic đồng bộ trên máy phát triển, chạy `bash tests/run_40hi_fix1.sh` với trình biên dịch C++17 và Python 3.
