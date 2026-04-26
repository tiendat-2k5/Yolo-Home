#include "esp_camera.h"
#include <WiFi.h>
#include "secrets.h"

#include <LittleFS.h>
#define SPIFFS LittleFS

#include "camera_pins.h"

// --- LIÊN KẾT VỚI FILE .CPP ---
extern volatile bool web_trigger;
extern volatile int ai_status_code;
extern volatile int ai_result_code;
extern uint8_t *latest_stranger_jpg;
extern size_t latest_stranger_jpg_len;

void startCameraServer();
int process_face_ai(camera_fb_t *fb);

// --- THÔNG TIN WIFI ---
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;

void saveToInternalStorage(camera_fb_t * fb, const char* path) {
    File file = SPIFFS.open(path, FILE_WRITE);
    if(!file) {
        Serial.println("Loi: Khong mo duoc file de ghi!");
        return;
    }
    file.write(fb->buf, fb->len);
    file.close();
    Serial.printf("Da luu anh vao: %s\n", path);
}

void setup() {
  Serial.begin(115200);
  Serial.println("Dang xoa va dinh dang lai SPIFFS...");

  // pinMode(4, OUTPUT);
  // digitalWrite(4, LOW);

  delay(1000);

  if(!SPIFFS.begin(true)) {
    Serial.println("Loi: Khong the mount SPIFFS!");
    return;
  }
  Serial.println("Mount SPIFFS thanh cong!");


  // Khởi tạo thông số phần cứng Camera
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  
  // Dùng độ phân giải thấp (QVGA) để AI chạy nhanh và có đủ RAM lưu ảnh
  config.frame_size = FRAMESIZE_VGA; 
  config.jpeg_quality = 12;
  config.fb_count = 2;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Loi khoi tao Camera 0x%x", err);
    return;
  }

  

  // Khởi tạo WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
  Serial.print("Vao trinh duyet go IP nay: ");
  Serial.println(WiFi.localIP());

  // Bật Web Server
  startCameraServer();
}


void loop() {
  // Lắng nghe tín hiệu Trigger từ Web
  if (web_trigger == true) {
    ai_status_code = 1;
    ai_result_code = 0;
    Serial.println("\n>>> DA NHAN TRIGGER! Tien hanh chup anh...");
    
    camera_fb_t * fb = NULL;

    for(int i = 0; i < 2; i++) {
      fb = esp_camera_fb_get();
      if (fb) esp_camera_fb_return(fb);
    }

    fb = esp_camera_fb_get();

    if (fb) {
      Serial.println("Dang chay AI phan tich khuon mat...");
      
      int ai_status = process_face_ai(fb);

      if (latest_stranger_jpg != NULL) { 
        free(latest_stranger_jpg); 
        latest_stranger_jpg = NULL;
        latest_stranger_jpg_len = 0;
      }
      
      // Nạp ảnh vừa chụp được vào RAM để Web có thể tải về (/latest.jpg)
      latest_stranger_jpg = (uint8_t *)heap_caps_malloc(fb->len, MALLOC_CAP_SPIRAM);
      if (latest_stranger_jpg) {
        memcpy(latest_stranger_jpg, fb->buf, fb->len);
        latest_stranger_jpg_len = fb->len;
      }

      if (ai_status == 1) {
        Serial.println(">>> KET QUA: [NGUOI QUEN] - Cho phep truy cap.");
        // Bạn có thể kích hoạt relay mở cửa ở đây
        ai_result_code = 1;
        }

      else if (ai_status == 2) {
          Serial.println(">>> KET QUA: [NGUOI LA] - Dang cho phe duyet tu Web.");
          ai_result_code = 2;
        } 
      else {
          Serial.println(">>> KET QUA: Khong phat hien khuon mat.");
          ai_result_code = 0;
        }

      esp_camera_fb_return(fb); 
    }
    ai_status_code = 2;
    web_trigger = false; 
  }
  delay(50); 
}
