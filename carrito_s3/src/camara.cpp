#include "camara.h"
#include "esp_camera.h"
#include "esp_http_server.h"

#define PART_BOUNDARY "spinballframe"
static const char *TIPO_STREAM = "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char *LIMITE = "\r\n--" PART_BOUNDARY "\r\n";
static const char *PARTE = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

static bool ok = false;
static uint16_t pid = 0;
static volatile float fps = 0;
static volatile bool transmitiendo = false;
static httpd_handle_t servidor = nullptr;

static esp_err_t manejadorStream(httpd_req_t *req) {
  httpd_resp_set_type(req, TIPO_STREAM);
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  char cab[64];
  uint32_t t0 = millis(), n = 0;
  esp_err_t r = ESP_OK;
  transmitiendo = true;
  while (r == ESP_OK) {
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) {
      r = ESP_FAIL;
      break;
    }
    size_t l = snprintf(cab, sizeof cab, PARTE, fb->len);
    r = httpd_resp_send_chunk(req, LIMITE, strlen(LIMITE));
    if (r == ESP_OK) r = httpd_resp_send_chunk(req, cab, l);
    if (r == ESP_OK) r = httpd_resp_send_chunk(req, (const char *)fb->buf, fb->len);
    esp_camera_fb_return(fb);
    n++;
    uint32_t dt = millis() - t0;
    if (dt >= 1000) {
      fps = n * 1000.0f / dt;
      n = 0;
      t0 = millis();
    }
  }
  transmitiendo = false;
  fps = 0;
  return r;
}

static esp_err_t manejadorFoto(httpd_req_t *req) {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    httpd_resp_send_500(req);
    return ESP_FAIL;
  }
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=spinball.jpg");
  esp_err_t r = httpd_resp_send(req, (const char *)fb->buf, fb->len);
  esp_camera_fb_return(fb);
  return r;
}

bool camaraIniciar() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_7;
  c.ledc_timer = LEDC_TIMER_3;
  c.pin_d0 = 11;
  c.pin_d1 = 9;
  c.pin_d2 = 8;
  c.pin_d3 = 10;
  c.pin_d4 = 12;
  c.pin_d5 = 18;
  c.pin_d6 = 17;
  c.pin_d7 = 16;
  c.pin_xclk = 15;
  c.pin_pclk = 13;
  c.pin_vsync = 6;
  c.pin_href = 7;
  c.pin_sccb_sda = 4;
  c.pin_sccb_scl = 5;
  c.pin_pwdn = -1;
  c.pin_reset = -1;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_VGA;
  c.jpeg_quality = 12;
  c.fb_count = 2;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;

  ok = esp_camera_init(&c) == ESP_OK;
  if (ok) {
    sensor_t *s = esp_camera_sensor_get();
    pid = s->id.PID;
    if (pid == OV3660_PID) {
      s->set_vflip(s, 1);
      s->set_brightness(s, 1);
      s->set_saturation(s, -2);
    }
  }

  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 81;
  cfg.ctrl_port = 32769;
  cfg.stack_size = 6144;
  if (httpd_start(&servidor, &cfg) == ESP_OK) {
    httpd_uri_t stream = {};
    stream.uri = "/stream";
    stream.method = HTTP_GET;
    stream.handler = manejadorStream;
    httpd_register_uri_handler(servidor, &stream);
    httpd_uri_t foto = {};
    foto.uri = "/capture";
    foto.method = HTTP_GET;
    foto.handler = manejadorFoto;
    httpd_register_uri_handler(servidor, &foto);
  }
  return ok;
}

bool camaraOk() { return ok; }
float camaraFps() { return fps; }
bool camaraTransmitiendo() { return transmitiendo; }

const char *camaraModelo() {
  if (!ok) return "ninguna";
  switch (pid) {
    case OV3660_PID: return "OV3660";
    case OV2640_PID: return "OV2640";
    case OV5640_PID: return "OV5640";
    default: return "desconocida";
  }
}

void camaraAjuste(const char *clave, int v) {
  if (!ok) return;
  sensor_t *s = esp_camera_sensor_get();
  if (!strcmp(clave, "fs")) s->set_framesize(s, (framesize_t)v);
  else if (!strcmp(clave, "q")) s->set_quality(s, v);
  else if (!strcmp(clave, "vflip")) s->set_vflip(s, v);
  else if (!strcmp(clave, "hmirror")) s->set_hmirror(s, v);
  else if (!strcmp(clave, "brillo")) s->set_brightness(s, v);
  else if (!strcmp(clave, "contraste")) s->set_contrast(s, v);
}
