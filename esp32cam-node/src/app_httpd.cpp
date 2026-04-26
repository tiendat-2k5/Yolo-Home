#include "esp_http_server.h"
#include "esp_camera.h"
#include "img_converters.h"
#include "Arduino.h" 

#include <LittleFS.h>
#define SPIFFS LittleFS

#include <vector>
#include "human_face_detect_msr01.hpp"
#include "human_face_detect_mnp01.hpp"
#include "face_recognition_tool.hpp"
#include "face_recognition_112_v1_s8.hpp"

#define FACE_ID_SAVE_NUMBER 7

// --- BIẾN TOÀN CỤC ---
volatile bool web_trigger = false;
volatile int ai_status_code = 0;
volatile int ai_result_code = 0;
uint8_t *latest_stranger_jpg = NULL;
size_t latest_stranger_jpg_len = 0;
uint8_t *global_ai_buf = NULL; //chua anh phan tich AI

bool known_faces[FACE_ID_SAVE_NUMBER] = {false}; 
int last_enrolled_id = -1;

FaceRecognition112V1S8 recognizer;
httpd_handle_t camera_httpd = NULL;

// --- HÀM XỬ LÝ AI CHUYÊN DỤNG ---
int process_face_ai(camera_fb_t *fb) {
    if (!fb) return -1;
    size_t out_len = fb->width * fb->height * 3;
    
    if(global_ai_buf == NULL) {
        global_ai_buf = (uint8_t*)heap_caps_malloc(out_len, MALLOC_CAP_SPIRAM);
        if(!global_ai_buf) {
            Serial.println("Loi khong the cap phat PSRAM cho AI");
            return -1;
        }
    }
    
    bool s = fmt2rgb888(fb->buf, fb->len, fb->format, global_ai_buf);
    if (!s) { return -1; }

    HumanFaceDetectMSR01 s1(0.1F, 0.5F, 10, 0.2F);
    HumanFaceDetectMNP01 s2(0.5F, 0.3F, 5);
    std::list<dl::detect::result_t> &candidates = s1.infer((uint8_t *)global_ai_buf, {(int)fb->height, (int)fb->width, 3});
    std::list<dl::detect::result_t> &results = s2.infer((uint8_t *)global_ai_buf, {(int)fb->height, (int)fb->width, 3}, candidates);

    if (results.size() == 0) {last_enrolled_id = -1; return 0; } // Không tìm thấy khuôn mặt

    Tensor<uint8_t> tensor;
    tensor.set_element((uint8_t *)global_ai_buf).set_shape({(int)fb->height, (int)fb->width, 3}).set_auto_free(false);
    std::vector<int> landmarks = results.front().keypoint;
    
    face_info_t recognize = recognizer.recognize(tensor, landmarks);

    if (recognize.id >= 0) {
        last_enrolled_id = recognize.id;
        if (known_faces[recognize.id] == true) return 1; // Người quen
        else return 2; // Ghi nhớ tạm vào RAM, chờ duyệt
    } else {
        int new_id = recognizer.enroll_id(tensor, landmarks, "", true);
        if (new_id >= 0) {
            known_faces[new_id] = false;
            last_enrolled_id = new_id;
            return 2; // Khuôn mặt mới lạ
        }
        return -1; // Bộ nhớ đầy
    }
}



// // --- API WEB CONTROLLER ---
// static esp_err_t index_handler(httpd_req_t *req) {
//     httpd_resp_set_type(req, "text/html");
//     return httpd_resp_send(req, dashboard_html, strlen(dashboard_html));
// }

static esp_err_t latest_jpg_handler(httpd_req_t *req) {
    if (latest_stranger_jpg == NULL || latest_stranger_jpg_len == 0){
        return httpd_resp_send_404(req);   
    }
    httpd_resp_set_type(req, "image/jpeg");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    return httpd_resp_send(req, (const char *)latest_stranger_jpg, latest_stranger_jpg_len);
}

static esp_err_t approve_handler(httpd_req_t *req) {
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    if (last_enrolled_id >= 0 && last_enrolled_id < FACE_ID_SAVE_NUMBER) {
        known_faces[last_enrolled_id] = true;
        
        // Đổi tên file để lưu trữ vĩnh viễn (đối chứng)
        if (latest_stranger_jpg != NULL && latest_stranger_jpg_len > 0) {
            String path = "/known_" + String(last_enrolled_id) + ".jpg";
            File file = SPIFFS.open(path, FILE_WRITE);
            if (file) {
                file.write(latest_stranger_jpg, latest_stranger_jpg_len);
                file.close();
                Serial.printf(">> Da luu anh doi chung: %s\n", path.c_str());
            }
        }
        Serial.printf(">> WEB: Da duyet ID %d thanh Nguoi quen!\n", last_enrolled_id);
        return httpd_resp_sendstr(req, "Approved");
    }
    return httpd_resp_send_500(req);
    }

static esp_err_t reject_handler(httpd_req_t *req) {
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

    // Xóa buffer trong RAM
    if (latest_stranger_jpg != NULL) {
        free(latest_stranger_jpg);
        latest_stranger_jpg = NULL;
        latest_stranger_jpg_len = 0;
    }

    Serial.println(">> WEB: Da xoa du lieu nguoi la!");
    return httpd_resp_sendstr(req, "Rejected");
}

static esp_err_t trigger_handler(httpd_req_t *req) {
    web_trigger = true;
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    return httpd_resp_send(req, "Triggered", 9);
}

static esp_err_t status_handler(httpd_req_t *req) {
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_type(req, "application/json");

    char json_response[64];
    snprintf(json_response, sizeof(json_response), "{\"status\": %d, \"result\": %d}", ai_status_code, ai_result_code);
    
    return httpd_resp_send(req, json_response, strlen(json_response));
}


// --- KHỞI TẠO WEB SERVER ---
void startCameraServer() {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 10;

    // httpd_uri_t index_uri = { .uri = "/", .method = HTTP_GET, .handler = index_handler, .user_ctx = NULL };
    httpd_uri_t trigger_uri = { .uri = "/trigger", .method = HTTP_GET, .handler = trigger_handler, .user_ctx = NULL };
    httpd_uri_t latest_jpg_uri = { .uri = "/latest.jpg", .method = HTTP_GET, .handler = latest_jpg_handler, .user_ctx = NULL };
    httpd_uri_t approve_uri = { .uri = "/approve", .method = HTTP_GET, .handler = approve_handler, .user_ctx = NULL };
    httpd_uri_t reject_uri = { .uri = "/reject", .method = HTTP_GET, .handler = reject_handler, .user_ctx = NULL };
    httpd_uri_t status_uri = { .uri = "/status", .method = HTTP_GET, .handler = status_handler, .user_ctx = NULL };

    recognizer.set_partition(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs");

    Serial.printf("Khoi dong Web Server tren port: '%d'\n", config.server_port);
    if (httpd_start(&camera_httpd, &config) == ESP_OK) {
        // httpd_register_uri_handler(camera_httpd, &index_uri);
        httpd_register_uri_handler(camera_httpd, &trigger_uri);
        httpd_register_uri_handler(camera_httpd, &latest_jpg_uri);
        httpd_register_uri_handler(camera_httpd, &approve_uri);
        httpd_register_uri_handler(camera_httpd, &reject_uri);
        httpd_register_uri_handler(camera_httpd, &status_uri);
    }
}

// Hàm rỗng để đảm bảo .ino cũ không bị lỗi thiếu hàm
void setupLedFlash(int pin) { }