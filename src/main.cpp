#include <Arduino.h>
#include <WiFi.h>
#include "esp_camera.h"

// --- 1. Wi-Fi Settings (இங்கே உங்கள் Hotspot விவரங்களை மாற்றவும்) ---
const char* ssid = "Gobi";       
const char* password = "gobi@2005"; 

// லேப்டாப்பின் IP Address மற்றும் Port
const char* serverName = "10.252.97.82";
const int serverPort = 5000;

// --- 2. Camera Pins (AI-Thinker ESP32-CAM) ---
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// --- 3. Sensor Pins ---
const int trigPin1 = 12;
const int echoPin1 = 13;
const int trigPin2 = 14;
const int echoPin2 = 15;

const float distanceBetweenSensors = 0.10; 

unsigned long startTime_S1_to_S2 = 0;
bool active_S1_to_S2 = false;

unsigned long startTime_S2_to_S1 = 0;
bool active_S2_to_S1 = false;

int getDistance(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long duration = pulseIn(echoPin, HIGH, 30000); 
  if(duration == 0) return 999; 
  return duration * 0.034 / 2; 
}

// போட்டோவை எடுத்து Python சர்வருக்கு அனுப்பும் Function
void capturePhotoAndSend(float speed) {
  Serial.println("Taking Photo... Click!");
  
  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed!");
    return;
  }
  Serial.println("📸 Photo Captured! Sending to Laptop...");

  // Python சர்வருக்கு டேட்டாவை அனுப்புதல் (HTTP POST Multipart)
  WiFiClient client;
  if (client.connect(serverName, serverPort)) {
    String boundary = "----ESP32Boundary";
    String bodyStart = "--" + boundary + "\r\n";
    bodyStart += "Content-Disposition: form-data; name=\"speed\"\r\n\r\n";
    bodyStart += String(speed) + "\r\n";
    bodyStart += "--" + boundary + "\r\n";
    bodyStart += "Content-Disposition: form-data; name=\"image\"; filename=\"photo.jpg\"\r\n";
    bodyStart += "Content-Type: image/jpeg\r\n\r\n";
    String bodyEnd = "\r\n--" + boundary + "--\r\n";

    int totalLen = bodyStart.length() + fb->len + bodyEnd.length();

    client.println("POST /upload HTTP/1.1");
    client.print("Host: "); client.println(serverName);
    client.println("Content-Type: multipart/form-data; boundary=" + boundary);
    client.print("Content-Length: ");
    client.println(totalLen);
    client.println();
    client.print(bodyStart);
    
    // இமேஜ் பைட்டுகளை அனுப்புதல்
    uint8_t *fbBuf = fb->buf;
    size_t fbLen = fb->len;
    for (size_t n = 0; n < fbLen; n = n + 1024) {
      if (n + 1024 < fbLen) {
        client.write(fbBuf, 1024);
        fbBuf += 1024;
      } else if (fbLen % 1024 > 0) {
        size_t remainder = fbLen % 1024;
        client.write(fbBuf, remainder);
      }
    }   
    client.print(bodyEnd);
    client.stop();
    Serial.println("✅ Data successfully sent to Python AI Server!");
  } else {
    Serial.println("❌ Connection to Laptop failed! Check if Python server is running.");
  }
  
  esp_camera_fb_return(fb); 
  Serial.println("-----------------------------------");
}

void setup() {
  Serial.begin(115200);
  pinMode(trigPin1, OUTPUT); pinMode(echoPin1, INPUT);
  pinMode(trigPin2, OUTPUT); pinMode(echoPin2, INPUT);

  Serial.print("Connecting to Wi-Fi");
  
  // 🟢 பழைய கன்ஃபியூஷனை அழித்து, ஃப்ரெஷ் ஆக கனெக்ட் செய்யும் கோடு
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(); 
  delay(100);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) { 
    delay(500); 
    Serial.print("."); 
  }
  Serial.println("\n✅ Wi-Fi Connected!");

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0; config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM; config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM; config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM; config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM; config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM; config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM; config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM; config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM; config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000; config.pixel_format = PIXFORMAT_JPEG;
  
  // 🟢 இங்கே QVGA என்று மாற்றப்பட்டுள்ளது (For Fast Video Streaming)
  config.frame_size = FRAMESIZE_QVGA; 
  config.jpeg_quality = 12; config.fb_count = 1;

  if (esp_camera_init(&config) != ESP_OK) { Serial.println("❌ Camera init failed"); return; }
  Serial.println("✅ Camera Init OK!");
  Serial.println("🚀 System Ready! Waiting for vehicles...");
}

void loop() {
  int distance1 = getDistance(trigPin1, echoPin1);
  int distance2 = getDistance(trigPin2, echoPin2);
  int detectionThreshold = 10; // நாம் முன்பு மாற்றிய 10cm தூரம்

  // 🟢 TIMEOUT லாஜிக்
  if (active_S1_to_S2 && (millis() - startTime_S1_to_S2 > 3000)) {
    active_S1_to_S2 = false;
    Serial.println("⏳ Timeout! Resetting S1...");
  }
  if (active_S2_to_S1 && (millis() - startTime_S2_to_S1 > 3000)) {
    active_S2_to_S1 = false;
    Serial.println("⏳ Timeout! Resetting S2...");
  }

  // --- 🟢 சென்சார் லாஜிக் (ஸ்பீடு லிமிட் நீக்கப்பட்டுள்ளது!) ---
  if (distance1 < detectionThreshold && !active_S1_to_S2 && !active_S2_to_S1) {
    startTime_S1_to_S2 = millis(); 
    active_S1_to_S2 = true; 
    // delay(100) இங்கே முழுமையாக நீக்கப்பட்டுவிட்டது!
  }
  
  if (distance2 < detectionThreshold && active_S1_to_S2) {
    float timeTaken = (millis() - startTime_S1_to_S2) / 1000.0; 
    if(timeTaken > 0) {
        float speed_kmph = (distanceBetweenSensors / timeTaken) * 3.6; 
        Serial.print("[S1 -> S2] Speed: "); Serial.print(speed_kmph); Serial.println(" km/h");
        capturePhotoAndSend(speed_kmph); 
    }
    active_S1_to_S2 = false; 
    delay(500); // போட்டோ எடுத்த பிறகு அடுத்த வண்டிக்கு ஒரு சின்ன பிரேக்
  }

  // --- S2 லிருந்து S1-க்கு வண்டி வந்தால் (Reverse) ---
  if (distance2 < detectionThreshold && !active_S2_to_S1 && !active_S1_to_S2) {
    startTime_S2_to_S1 = millis(); 
    active_S2_to_S1 = true; 
    // delay(100) இங்கேயும் நீக்கப்பட்டுவிட்டது!
  }

  if (distance1 < detectionThreshold && active_S2_to_S1) {
    float timeTaken = (millis() - startTime_S2_to_S1) / 1000.0; 
    if(timeTaken > 0) {
        float speed_kmph = (distanceBetweenSensors / timeTaken) * 3.6; 
        Serial.print("[S2 -> S1] Speed: "); Serial.print(speed_kmph); Serial.println(" km/h");
        capturePhotoAndSend(speed_kmph); 
    }
    active_S2_to_S1 = false; 
    delay(500); // போட்டோ எடுத்த பிறகு அடுத்த வண்டிக்கு ஒரு சின்ன பிரேக்
  }
}