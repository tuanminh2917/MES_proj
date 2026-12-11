#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "tensorflow/tensorflow/lite/interpreter.h"
#include "tensorflow/tensorflow/lite/kernels/register.h"
#include "tensorflow/tensorflow/lite/model.h"

#define STB_IMAGE_IMPLEMENTATION
#include "third_party/stb_image.h"

// ============================================================================
// CẤU HÌNH CẦN ĐIỀN / ĐIỀU CHỈNH THEO MÔ HÌNH & HỆ THỐNG CỦA BẠN
// ============================================================================
namespace Config {
  constexpr const char* DEFAULT_MODEL_PATH = "artifacts_lcnn/lcnn_ssd_person_trained.tflite"; /* [ĐIỀN TÊN FILE .tflite MẶC ĐỊNH] */
  constexpr const char* TEMP_IMAGE_PATH  = "/tmp/pi_capture.jpg";
  constexpr int         NUM_THREADS      = 4 /* [ĐIỀN SỐ LUỒNG CPU, VD: 4] */;
  constexpr float       THRESHOLD        = 0.5f /* [ĐIỀN NGƯỠNG QUYẾT ĐỊNH, VD: 0.5f] */;
}  // namespace Config

// ============================================================================
// 1. NẠP MÔ HÌNH TFLITE & KHỞI TẠO INTERPRETER
// ============================================================================
bool init_interpreter(
    const std::string& model_path,
    std::unique_ptr<tflite::FlatBufferModel>& model,
    tflite::ops::builtin::BuiltinOpResolver& resolver,
    std::unique_ptr<tflite::Interpreter>& interpreter) {
  model = tflite::FlatBufferModel::BuildFromFile(model_path.c_str());
  if (!model) {
    std::cerr << "[ERR] Khong nap duoc model: " << model_path << "\n";
    return false;
  }

  tflite::InterpreterBuilder(*model, resolver)(&interpreter);
  if (!interpreter) {
    std::cerr << "[ERR] Khong tao duoc Interpreter\n";
    return false;
  }

  if (interpreter->AllocateTensors() != kTfLiteOk) {
    std::cerr << "[ERR] Cap phat tensor that bai\n";
    return false;
  }

  interpreter->SetNumThreads(Config::NUM_THREADS);
  return true;
}

// ============================================================================
// 2. LẤY KHUNG HÌNH TỪ CAMERA RASPBERRY PI
// ============================================================================
bool capture_camera_frame(const std::string& output_path) {
  // [ĐIỀN LỆNH CHỤP ẢNH / CƠ CHẾ ĐỌC CAMERA CỦA BẠN]
  // Ví dụ dùng rpicam-still:
  // std::string cmd = "rpicam-still -n -t 200 --width 640 --height 480 -o " + output_path;
  std::string cmd = "rpicam-still -n -t 200 --width 640 --height 480 -o " + output_path;

  int ret = std::system(cmd.c_str());
  if (ret != 0) {
    std::cerr << "[ERR] Chup anh tu camera that bai (ma loi: " << ret << ")\n";
    return false;
  }
  return true;
}

// ============================================================================
// 3. TIỀN XỬ LÝ ẢNH & NẠP VÀO TENSOR ĐẦU VÀO
// ============================================================================
bool preprocess_and_fill_input(const std::string& image_path,
                               tflite::Interpreter* interpreter) {
  int input_idx = interpreter->inputs()[0];
  TfLiteTensor* input_tensor = interpreter->tensor(input_idx);

  int target_h = input_tensor->dims->data[1];
  int target_w = input_tensor->dims->data[2];
  int target_c = input_tensor->dims->data[3];

  int orig_w = 0, orig_h = 0, channels = 0;
  unsigned char* img_data =
      stbi_load(image_path.c_str(), &orig_w, &orig_h, &channels, target_c);
  if (!img_data) {
    std::cerr << "[ERR] Khong doc duoc anh: " << image_path << "\n";
    return false;
  }

  // Resize nearest-neighbor cơ bản về (target_w x target_h)
  std::vector<unsigned char> resized(target_w * target_h * target_c);
  for (int y = 0; y < target_h; ++y) {
    int sy = std::min(orig_h - 1, (y * orig_h) / target_h);
    for (int x = 0; x < target_w; ++x) {
      int sx = std::min(orig_w - 1, (x * orig_w) / target_w);
      for (int c = 0; c < target_c; ++c) {
        resized[(y * target_w + x) * target_c + c] =
            img_data[(sy * orig_w + sx) * target_c + c];
      }
    }
  }
  stbi_image_free(img_data);

  // [ĐIỀN CÁCH CHUẨN HÓA / LƯỢNG TỬ HÓA THEO MÔ HÌNH CỦA BẠN]
  // Ví dụ cho model float32 chuẩn hóa [-1, 1]:
  // float* dst = interpreter->typed_tensor<float>(input_idx);
  // for (size_t i = 0; i < resized.size(); ++i) {
  //   dst[i] = (static_cast<float>(resized[i]) / 127.5f) - 1.0f;
  // }
  (void)resized;
  (void)input_tensor;

  return true;
}

// ============================================================================
// 4. HẬU XỬ LÝ ĐẦU RA & XỬ LÝ KẾT QUẢ NHẬN DẠNG
// ============================================================================
void postprocess_and_act(tflite::Interpreter* interpreter) {
  // [ĐIỀN CÁCH ĐỌC & GIẢI MÃ TENSOR ĐẦU RA THEO MÔ HÌNH CỦA BẠN]
  // Ví dụ nhị phân float32:
  float prob_person = interpreter->typed_output_tensor<float>(0)[0];
  bool is_person = (prob_person >= Config::THRESHOLD);
  //
  // [ĐIỀN HÀNH ĐỘNG KHI CÓ NGƯỜI / KHÔNG CÓ NGƯỜI]
  // Ví dụ: in log, bật đèn/còi, gửi tín hiệu điều khiển...
  (void)interpreter;
}

// ============================================================================
// 5. HÀM MAIN ĐIỀU PHỐI LUỒNG
// ============================================================================
int main(int argc, char* argv[]) {
  std::string model_path =
      (argc > 1) ? argv[1] : Config::DEFAULT_MODEL_PATH;

  std::unique_ptr<tflite::FlatBufferModel> model;
  tflite::ops::builtin::BuiltinOpResolver resolver;
  std::unique_ptr<tflite::Interpreter> interpreter;

  if (!init_interpreter(model_path, model, resolver, interpreter)) {
    return 1;
  }

  // Nếu muốn chạy nhiều lần, có thể bọc các bước dưới đây vào vòng lặp while
  if (!capture_camera_frame(Config::TEMP_IMAGE_PATH)) {
    return 1;
  }

  if (!preprocess_and_fill_input(Config::TEMP_IMAGE_PATH, interpreter.get())) {
    return 1;
  }

  if (interpreter->Invoke() != kTfLiteOk) {
    std::cerr << "[ERR] Loi khi thuc thi Invoke()\n";
    return 1;
  }

  postprocess_and_act(interpreter.get());

  return 0;
}