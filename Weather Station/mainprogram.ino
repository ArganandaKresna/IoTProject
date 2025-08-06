/*
 * Deskripsi:
 * Program ini membaca data dari sensor BMP280 (manual) dan DHT11 (library),
 * lalu mengirimkannya ke broker MQTT DAN menampilkannya di layar OLED.
 *
 * Koneksi Kabel:
 * BMP280 & OLED (I2C Default untuk ESP32):
 * - VCC  -> 3.3V pada ESP32
 * - GND  -> GND pada ESP32
 * - SCL  -> GPIO 22 (SCL) pada ESP32
 * - SDA  -> GPIO 21 (SDA) pada ESP32
 *
 * DHT11:
 * - VCC / + -> 3.3V pada ESP32
 * - GND / - -> GND pada ESP32
 * - DATA / S -> GPIO 27 pada ESP32
 */

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_GFX.h>      // [OLED] Library untuk grafis
#include <Adafruit_SSD1306.h>  // [OLED] Library untuk driver layar SSD1306

// -- Konfigurasi WiFi --
const char* ssid = "Marl. Coffee";
const char* password = "newworldorder";

// -- Konfigurasi MQTT Broker --
const char* mqtt_broker = "broker.emqx.io";
const int mqtt_port = 1883;
const char* mqtt_username = "topikserius";
const char* mqtt_password = "gacorbolo";
const char* topic = "gacorbolo";

// -- Inisialisasi Klien --
WiFiClient espClient;
PubSubClient client(espClient);

// --- Konfigurasi Layar OLED ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET); // [OLED] Inisialisasi objek layar

// --- Konfigurasi Sensor DHT11 ---
#define DHTPIN 27
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// --- Konfigurasi Sensor BMP280 ---
#define BMP280_ADDRESS 0x76
#define BMP280_REG_ID          0xD0
#define BMP280_REG_CTRL_MEAS   0xF4
#define BMP280_REG_CONFIG      0xF5
#define BMP280_REG_DATA_START  0xF7

// Variabel global untuk data kalibrasi BMP280
uint16_t dig_T1;
int16_t  dig_T2, dig_T3;
uint16_t dig_P1;
int16_t  dig_P2, dig_P3, dig_P4, dig_P5, dig_P6, dig_P7, dig_P8, dig_P9;
int32_t t_fine;

// --- Variabel Timer ---
unsigned long lastMsg = 0;
const long msgInterval = 2000;

// --- Variabel untuk LED Blinking ---
#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif
unsigned long lastBlink = 0;
const long blinkInterval = 500;
bool ledState = false;

// --- Deklarasi Fungsi (tidak ada perubahan) ---
void callback(char *topic, byte *payload, unsigned int length);
void reconnect();
void setup_bmp280();
void readCalibrationData();
void configureSensor();
float getTemperature();
float getPressure();
void write8(byte reg, byte value);
uint8_t read8(byte reg);
int16_t readS16_LE(byte reg);
uint16_t read16_LE(byte reg);

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);
  Wire.begin(); // Pindahkan Wire.begin() ke atas agar bisa dipakai OLED & BMP

  // -- Setup Layar OLED --
  Serial.println("Menginisialisasi layar OLED...");
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    Serial.println(F("Alokasi SSD1306 gagal"));
    // Tidak perlu berhenti, program bisa lanjut tanpa OLED jika perlu
  } else {
    Serial.println("Layar OLED berhasil diinisialisasi.");
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0,0);
    display.println("Menghubungkan WiFi...");
    display.display();
  }
  
  // -- Setup WiFi --
  Serial.println("\nMulai koneksi WiFi...");
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nTerhubung ke WiFi!");
  Serial.print("Alamat IP: ");
  Serial.println(WiFi.localIP());

  // -- Setup MQTT --
  client.setServer(mqtt_broker, mqtt_port);
  client.setCallback(callback);

  // -- Setup Sensor BMP280 --
  setup_bmp280();

  // -- Setup Sensor DHT11 --
  Serial.println("Menginisialisasi sensor DHT11...");
  dht.begin();
  Serial.println("------------------------------------------------");
  display.clearDisplay();
  display.println("Setup Selesai.");
  display.println("Mulai membaca data...");
  display.display();
  delay(1000);
}

void loop() {
  unsigned long now = millis();

  if (WiFi.status() == WL_CONNECTED) {
    if (now - lastBlink > blinkInterval) {
      lastBlink = now;
      ledState = !ledState;
      digitalWrite(LED_BUILTIN, ledState);
    }
    
    if (!client.connected()) {
      reconnect();
    }
    client.loop(); 

    if (now - lastMsg > msgInterval) {
      lastMsg = now;
      
      float temperatur = getTemperature();
      float tekanan = getPressure();
      float kelembapan = dht.readHumidity();

      bool dht_ok = !isnan(kelembapan);
      bool bmp_ok = (tekanan > 800 && tekanan < 1200);

      if (dht_ok || bmp_ok) {
        // Kirim data ke MQTT Broker
        char jsonBuffer[128];
        snprintf(jsonBuffer, sizeof(jsonBuffer), 
          "{\"temperatur\":%.2f, \"tekanan\":%.2f, \"kelembapan\":%.1f}", 
          bmp_ok ? temperatur : -99.9,
          bmp_ok ? tekanan : -999.0,
          dht_ok ? kelembapan : -99.0
        );
        Serial.print("Mengirim data ke MQTT: ");
        Serial.println(jsonBuffer);
        client.publish(topic, jsonBuffer);

        // [OLED] Tampilkan data yang sama ke layar OLED
        display.clearDisplay();
        display.setTextSize(2);
        display.setTextColor(SSD1306_WHITE);

        // Tampilkan Suhu
        display.setCursor(0, 0);
        if (bmp_ok) {
          display.print(temperatur, 1);
          display.print(" ");
          display.setTextSize(1);
          display.write(247); // Simbol derajat
          display.setTextSize(2);
          display.print("C");
        } else {
          display.print("Suhu: -");
        }

        // Tampilkan Kelembapan
        display.setCursor(0, 24);
        if (dht_ok) {
          display.print(kelembapan, 0);
          display.print(" %");
        } else {
          display.print("Kelemb: -");
        }

        // Tampilkan Tekanan
        display.setCursor(0, 48);
        if (bmp_ok) {
          display.print(tekanan, 0); // Tekanan dibulatkan agar muat
          display.setTextSize(1);
          display.print(" hPa");
        } else {
          display.setTextSize(2);
          display.print("Tek: -");
        }
        
        display.display(); // Perintah krusial untuk update layar
        
      } else {
        Serial.println("Semua sensor gagal dibaca.");
        // [OLED] Tampilkan pesan error di layar
        display.clearDisplay();
        display.setTextSize(2);
        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 20);
        display.println("SENSOR");
        display.println("ERROR");
        display.display();
      }
    }
  } else {
    digitalWrite(LED_BUILTIN, LOW);
    Serial.println("Koneksi WiFi terputus...");
    // [OLED] Tampilkan status WiFi terputus
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 20);
    display.println("WiFi Terputus!");
    display.display();
    WiFi.reconnect();
    delay(1000); 
  }
}

// --- Semua fungsi pembantu lainnya tetap sama ---
void callback(char *topic, byte *payload, unsigned int length) {
  Serial.print("Pesan MQTT diterima pada topik: "); Serial.print(topic);
  Serial.print(". Pesan: "); String message;
  for (int i = 0; i < length; i++) { message += (char)payload[i]; }
  Serial.println(message);
}
void reconnect() {
  while (!client.connected()) {
    Serial.println("Mencoba menyambung ke MQTT broker...");
    String client_id = "esp32-bmp280-client-"; client_id += String(random(0xffff), HEX);
    if (client.connect(client_id.c_str(), mqtt_username, mqtt_password)) {
      Serial.println("Terhubung ke MQTT broker");
    } else {
      Serial.print("Koneksi MQTT gagal, status: "); Serial.print(client.state());
      Serial.println(" Mencoba lagi dalam 5 detik"); delay(5000);
    }
  }
}
void setup_bmp280() {
  if (read8(BMP280_REG_ID) != 0x58) {
    Serial.println("Sensor BMP280 tidak ditemukan! Program berhenti.");
    while (1) delay(10);
  }
  Serial.println("Sensor BMP280 ditemukan.");
  readCalibrationData();
  configureSensor();
}
void write8(byte reg, byte value) {
  Wire.beginTransmission(BMP280_ADDRESS); Wire.write(reg); Wire.write(value); Wire.endTransmission();
}
uint8_t read8(byte reg) {
  Wire.beginTransmission(BMP280_ADDRESS); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom((uint8_t)BMP280_ADDRESS, (uint8_t)1); return Wire.read();
}
uint16_t read16_LE(byte reg) {
  Wire.beginTransmission(BMP280_ADDRESS); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom((uint8_t)BMP280_ADDRESS, (uint8_t)2);
  uint8_t lsb = Wire.read(); uint8_t msb = Wire.read(); return (msb << 8) | lsb;
}
int16_t readS16_LE(byte reg) { return (int16_t)read16_LE(reg); }
void readCalibrationData() {
  dig_T1 = read16_LE(0x88); dig_T2 = readS16_LE(0x8A); dig_T3 = readS16_LE(0x8C);
  dig_P1 = read16_LE(0x8E); dig_P2 = readS16_LE(0x90); dig_P3 = readS16_LE(0x92);
  dig_P4 = readS16_LE(0x94); dig_P5 = readS16_LE(0x96); dig_P6 = readS16_LE(0x98);
  dig_P7 = readS16_LE(0x9A); dig_P8 = readS16_LE(0x9C); dig_P9 = readS16_LE(0x9E);
  Serial.println("Data kalibrasi berhasil dibaca.");
}
void configureSensor() {
  uint8_t ctrl_meas_settings = (0b010 << 5) | (0b101 << 2) | 0b11;
  write8(BMP280_REG_CTRL_MEAS, ctrl_meas_settings);
  uint8_t config_settings = (0b100 << 5) | (0b101 << 2) | 0b00;
  write8(BMP280_REG_CONFIG, config_settings);
  Serial.println("Sensor berhasil dikonfigurasi.");
}
float getTemperature() {
  Wire.beginTransmission(BMP280_ADDRESS); Wire.write(0xFA); Wire.endTransmission();
  Wire.requestFrom((uint8_t)BMP280_ADDRESS, (uint8_t)3);
  long adc_T = (long)Wire.read() << 12; adc_T |= (long)Wire.read() << 4; adc_T |= (long)Wire.read() >> 4;
  long var1 = ((((adc_T >> 3) - ((long)dig_T1 << 1))) * ((long)dig_T2)) >> 11;
  long var2 = (((((adc_T >> 4) - ((long)dig_T1)) * ((adc_T >> 4) - ((long)dig_T1))) >> 12) * ((long)dig_T3)) >> 14;
  t_fine = var1 + var2; float T = (t_fine * 5 + 128) >> 8; return T / 100.0;
}
float getPressure() {
  Wire.beginTransmission(BMP280_ADDRESS); Wire.write(0xF7); Wire.endTransmission();
  Wire.requestFrom((uint8_t)BMP280_ADDRESS, (uint8_t)3);
  long adc_P = (long)Wire.read() << 12; adc_P |= (long)Wire.read() << 4; adc_P |= (long)Wire.read() >> 4;
  int64_t var1 = ((int64_t)t_fine) - 128000;
  int64_t var2 = var1 * var1 * (int64_t)dig_P6; var2 = var2 + ((var1 * (int64_t)dig_P5) << 17);
  var2 = var2 + (((int64_t)dig_P4) << 35);
  var1 = ((var1 * var1 * (int64_t)dig_P3) >> 8) + ((var1 * (int64_t)dig_P2) << 12);
  var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)dig_P1) >> 33;
  if (var1 == 0) return 0;
  int64_t p = 1048576 - adc_P; p = (((p << 31) - var2) * 3125) / var1;
  var1 = (((int64_t)dig_P9) * (p >> 13) * (p >> 13)) >> 25;
  var2 = (((int64_t)dig_P8) * p) >> 19;
  p = ((p + var1 + var2) >> 8) + (((int64_t)dig_P7) << 4);
  return (float)p / 256.0 / 100.0;
}