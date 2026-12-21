# Cấu trúc repo:

- `/pi_webrtc_call`: Qt project
- `/human_detection_lite`: Model A.I và mã nguồn liên quan
- `/webrtc-signaling`: server và test_peer for video call

# pi_webrtc_call — Hướng dẫn cài đặt

Ứng dụng chuông cửa thông minh trên **Raspberry Pi (Boot2Qt)** sử dụng **Qt6/C++**, **GStreamer WebRTC**, **TensorFlow Lite (v2.16.1)** để nhận diện người và gửi **Email cảnh báo qua Gmail SMTP (port 465)**.

---

## 1. Môi trường & Công cụ cần có

- **Máy Host (Ubuntu Linux):** Qt Creator đã cấu hình kit **Boot2Qt** cho Raspberry Pi (ARM64).
- **Board Raspberry Pi (Boot2Qt):** Đã kết nối mạng LAN với máy Host, có SSH truy cập được.
- **Mã nguồn TensorFlow Lite (`v2.16.1`)** và thư mục build `aarch64` tương thích với `glibc` của Boot2Qt.

> **Lưu ý quan trọng về `GLIBC`:** Phải build `libtensorflow-lite.so` bằng **chính toolchain/SDK của Boot2Qt** (đã `source environment-setup-*` của Boot2Qt). Không dùng `aarch64-linux-gnu-g++` mặc định của Ubuntu để tránh lỗi lệch phiên bản `GLIBC` khi chạy trên Pi.

---

## 2. Chuẩn bị thư viện TensorFlow Lite trên máy Host

1. Đảm bảo đã build TensorFlow Lite với `-DBUILD_SHARED_LIBS=ON` (tên file xuất ra chính xác là **`libtensorflow-lite.so`**, có dấu gạch ngang `-`).
2. Gom toàn bộ file `.so` phụ thuộc (`libfarmhash.so`, `libfft2d_*.so`, `libXNNPACK.so`, `libabsl_*.so`, `libpthreadpool.so`, `libcpuinfo.so`, ...) vào thư mục `libs/` bên trong thư mục build để trình liên kết `ld` của Qt Creator tìm thấy qua `-Wl,-rpath-link`:

   ```bash
   mkdir -p ~/tflite_workspace/build_arm64/libs
   find ~/tflite_workspace/build_arm64 -maxdepth 6 \
     -not -path "*/libs/*" \
     \( -name "*.so" -o -name "*.so.*" \) \
     -exec cp -P {} ~/tflite_workspace/build_arm64/libs/ \;
   ```

3. Trong **`CMakeLists.txt`**, mặc định dự án trỏ tới:
  - `TFLITE_SRC_DIR` = `$ENV{HOME}/tflite_workspace/tensorflow_src`
  - `TFLITE_BUILD_DIR` = `$ENV{HOME}/tflite_workspace/build_arm64`


Nếu máy bạn đặt TFLite ở đường dẫn khác, **không sửa trực tiếp `CMakeLists.txt`**. Thay vào đó, chỉnh 2 biến trên trong **Qt Creator → Projects → Build Settings → Initial CMake parameters** rồi bấm **Build → Run CMake**.

---

## 3. Triển khai thư viện & mô hình lên Raspberry Pi

Thay `<IP_PI>` bằng địa chỉ IP của board:

1. **Chép toàn bộ file `.so` sang `/opt/gst-webrtc/lib/` và cập nhật `ldconfig`:**

   ```bash
   cd ~/tflite_workspace/build_arm64
   find . \( -name "*.so" -o -name "*.so.*" \) -print0 | \
     tar --null -T - --transform='s|.*/||' -czf - | \
     ssh root@<IP_PI> "tar -xzf - -C /opt/gst-webrtc/lib/"

   ssh root@<IP_PI> "ldconfig /opt/gst-webrtc/lib && ldd /opt/gst-webrtc/lib/libtensorflow-lite.so | grep -E 'not found|GLIBC' || echo 'ALL_OK'"
   ```

   Đảm bảo kết quả in ra **`ALL_OK`**.
2. **Chép file mô hình `.tflite` sang Pi:**

  ```bash
  ssh root@<IP_PI> "mkdir -p /opt/models"
  scp /duong_dan_toi_model/person_detect.tflite root@<IP_PI>:/opt/models/person_detect.tflite
  ```

  *(Nếu dùng tên file khác, có thể sửa lại đường dẫn ngay trong ô nhập trên giao diện `AiDetectionPage.qml`.)*

---

## 4. Cấu hình biến môi trường trong Qt Creator

Vào **Projects → Run Settings → Environment** và thêm các biến sau (**không để dấu cách thừa quanh dấu `=`**):

```text
LD_LIBRARY_PATH=/opt/gst-webrtc/lib
DOORBELL_EMAIL_USER=your_sender_email@gmail.com
DOORBELL_EMAIL_PASS=16_ky_tu_app_password
DOORBELL_EMAIL_TO=receiver_email@gmail.com
IP_SERVER=ipserver
```

### Lưu ý về cấu hình Email (Gmail SMTP)

- `DOORBELL_EMAIL_PASS` là **Mật khẩu ứng dụng (App Password) 16 ký tự**, không phải mật khẩu đăng nhập Gmail thường.
- Cần bật **Xác minh 2 bước (2-Step Verification)** trên tài khoản Gmail gửi, sau đó vào **Bảo mật → Mật khẩu ứng dụng** để tạo chuỗi 16 ký tự.
- Đảm bảo trên Raspberry Pi có **OpenSSL**, file chứng chỉ CA (`/etc/ssl/certs/ca-certificates.crt`) và **ngày giờ hệ thống chính xác** để kết nối TLS/SSL tới `smtp.gmail.com:465`.
- `IP_SERVER` là địa chỉ IP hiện tại của máy làm server.

---

## 5. Build, chạy & kiểm tra nhanh

1. Trong Qt Creator, bấm **Build → Run CMake** rồi nhấn **Ctrl + R** để build, deploy và chạy trên Pi.
2. Ở tab **Nhận diện AI**, có 2 chế độ hiển thị camera:
  - **Tiết kiệm (tắt sau 3s):** Chỉ bật camera khi phát hiện người và tự ẩn sau 3 giây không thấy người.
  - **Liên tục (luôn bật):** Giữ camera luôn hiển thị bất kể kết quả AI, tiện để kiểm tra độ chính xác mô hình và theo dõi `%`/FPS.

3. Chuyển sang tab **Cuộc gọi WebRTC** và bấm **Bắt đầu gọi** để kiểm tra AI tự động nhường `/dev/video0` cho WebRTC.
4. Bấm **Gửi Email cảnh báo** để kiểm tra kết nối Gmail SMTP.

---

## 6. Lưu ý khi Commit / Push lên GitHub

- **Không commit** file cấu hình cá nhân của Qt Creator (`CMakeLists.txt.user*`, `*.pro.user*`), thư mục `build/`, file `.so` nặng hoặc file chứa mật khẩu/App Password.
- Luôn giữ thông tin email dưới dạng biến môi trường (`qEnvironmentVariable`), không ghi cứng trong `aicontroller.h`.