#include <Arduino.h>
#include <Wire.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include <esp_task_wdt.h> 
#include <esp_system.h>


// Configurações WiFi
const char* ssid = "SEU_WIFI"; 
const char* password = "SUA_PASSWORD_WIFI";
const char* serverUrl = "http://radiacaomz.site/dados.php";

// Pinos para ST7789 
#define RXD2 16
#define TXD2 17
#define BUZZER_PIN 14
#define LED_PIN 22
#define TUBE_DETECT_PIN 0
#define TUBE_HV_PIN 5
#define TUBE_HV_FREQ 30000
#define TUBE_HV_DEF_DUTY 252
#define PULSE_DEBOUNCE_US 1000
#define HV_RAMP_STEP_DELAY 50
#define GPS_BAUD 9600
#define WIFI_PAGE 6

#define DEBUG_TOUCH 1   // Ativa debug serial do touch

// Variáveis globais
volatile unsigned long pulseCount = 0;
uint16_t count_window[300] = {0};
int cpm = 0;
double usv = 0.0;
double cdose = 0;
unsigned long geiger_counter_millis = 0;
int update_period = 1000; 
int window_size = 60;
hw_timer_t *geigerTimer = NULL;
String radiationLevel = "Normal";
unsigned long totalCounts = 0;
bool buzzerEnabled = true;
bool ledEnabled = true;
unsigned long lastTouchTime = 0;
unsigned long startTime = 0; // Tempo de início
String startDate = ""; // Data de início
bool wifiConnected = false;
unsigned long lastUpdate = 0;
bool wifiAttempted = false;
unsigned long lastWifiAttempt = 0;
unsigned long wifiRetryInterval = 30000; // 30 segundos
unsigned long wifiConnectStart = 0;
int batteryUpdateCounter = 0;
unsigned long lastBatteryUpdate = 0;

// Variáveis para settings
int page = 0;
bool wasTouched = false;
int conversionFactor = 151;
bool doseUnits = 0; // 0 = uSv/h, 1 = mR/h

// Variáveis para estatística de contagem
float meanCPM = 0.0;
//float stdDevCPM = 0.0;
float uncertaintyCPM = 0.0;
unsigned long measurementCount = 0;
const int STATS_WINDOW = 60; // Janela de 60 medições para estatísticas
float cpmHistory[STATS_WINDOW] = {0};
int historyIndex = 0;
bool statsInitialized = false;
static bool wifiConnecting = false;
bool wifiEnabled = false; // WiFi desligado por padrão


// Instâncias
HardwareSerial gpsSerial(2);
TinyGPSPlus gps;
TFT_eSPI tft = TFT_eSPI();

// Definições de fontes
#define FONT_HEADER 2
#define FONT_TITLE 2
#define FONT_NORMAL 1
#define FONT_SMALL 1

// Cores personalizadas
#define COLOR_BG 0x0000
#define COLOR_PANEL 0x2104
#define COLOR_TEXT 0xFFFF
#define COLOR_WARNING 0xFFE0
#define COLOR_NORMAL 0xF81F
#define COLOR_ELEVATED 0xF800
#define COLOR_BUTTON 0x4A49
#define COLOR_BUTTON_ACTIVE 0x7BCF
#define DOSEBACKGROUND 0x0455

// Botões touch 
#define BUTTON_BUZZER_X 190
#define BUTTON_BUZZER_Y 205
#define BUTTON_BUZZER_W 46
#define BUTTON_BUZZER_H 45

#define BUTTON_LED_X 190
#define BUTTON_LED_Y 153
#define BUTTON_LED_W 46
#define BUTTON_LED_H 47

#define BUTTON_SETTINGS_X 182
#define BUTTON_SETTINGS_Y 257
#define BUTTON_SETTINGS_W 60
#define BUTTON_SETTINGS_H 60

#define BETA_SYMBOL_X 103
#define BETA_SYMBOL_Y 2
#define GAMMA_SYMBOL_X 128
#define GAMMA_SYMBOL_Y 2

// Bitmaps para os ícones (simplificados)
const unsigned char buzzerOnBitmap[] PROGMEM = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x80, 0x0c, 0x00,
    0x00, 0x00, 0x07, 0x80, 0x0e, 0x00, 0x00, 0x00, 0x0f, 0x80, 0x0f, 0x00, 0x00, 0x00, 0x1f, 0x80,
    0x07, 0x00, 0x00, 0x00, 0x3f, 0x80, 0xc7, 0x80, 0x00, 0x00, 0xff, 0x80, 0xe3, 0x80, 0x00, 0x01,
    0xff, 0x80, 0xf3, 0xc0, 0x00, 0x03, 0xff, 0x80, 0x71, 0xc0, 0x00, 0x07, 0xff, 0x8c, 0x79, 0xc0,
    0x3f, 0xff, 0xff, 0x9e, 0x38, 0xe0, 0x3f, 0xff, 0xff, 0x8e, 0x38, 0xe0, 0x3f, 0xff, 0xff, 0x8e,
    0x3c, 0xe0, 0x3f, 0xff, 0xff, 0x87, 0x1c, 0xe0, 0x3f, 0xff, 0xff, 0x87, 0x1c, 0x60, 0x3f, 0xff,
    0xff, 0x87, 0x1c, 0x70, 0x3f, 0xff, 0xff, 0x87, 0x1c, 0x70, 0x3f, 0xff, 0xff, 0x87, 0x1c, 0x70,
    0x3f, 0xff, 0xff, 0x87, 0x1c, 0x70, 0x3f, 0xff, 0xff, 0x87, 0x1c, 0x70, 0x3f, 0xff, 0xff, 0x87,
    0x1c, 0xe0, 0x3f, 0xff, 0xff, 0x8e, 0x3c, 0xe0, 0x3f, 0xff, 0xff, 0x8e, 0x38, 0xe0, 0x3f, 0xff,
    0xff, 0x9e, 0x38, 0xe0, 0x00, 0x07, 0xff, 0x8c, 0x79, 0xc0, 0x00, 0x03, 0xff, 0x80, 0x71, 0xc0,
    0x00, 0x00, 0xff, 0x80, 0xf1, 0xc0, 0x00, 0x00, 0x7f, 0x80, 0xe3, 0x80, 0x00, 0x00, 0x3f, 0x80,
    0xc7, 0x80, 0x00, 0x00, 0x1f, 0x80, 0x07, 0x00, 0x00, 0x00, 0x0f, 0x80, 0x0f, 0x00, 0x00, 0x00,
    0x07, 0x80, 0x0e, 0x00, 0x00, 0x00, 0x03, 0x80, 0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

const unsigned char buzzerOffBitmap[] PROGMEM = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0x80,
    0x00, 0x00, 0x00, 0x00, 0x0f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x1f, 0x80, 0x00, 0x00, 0x00, 0x00,
    0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x7f, 0x80, 0x00, 0x00, 0x00, 0x00, 0xff, 0x80, 0x00, 0x00,
    0x00, 0x03, 0xff, 0x80, 0x00, 0x00, 0x00, 0x07, 0xff, 0x80, 0x00, 0x00, 0x00, 0x0f, 0xff, 0x80,
    0x00, 0x00, 0x0f, 0xff, 0xff, 0x80, 0x00, 0x00, 0x1f, 0xff, 0xff, 0x80, 0x00, 0x00, 0x3f, 0xff,
    0xff, 0x8f, 0x00, 0x78, 0x7f, 0xff, 0xff, 0x8f, 0x80, 0xf8, 0x7f, 0xff, 0xff, 0x8f, 0xc1, 0xf8,
    0x7f, 0xff, 0xff, 0x87, 0xe3, 0xf0, 0x7f, 0xff, 0xff, 0x83, 0xf7, 0xe0, 0x7f, 0xff, 0xff, 0x81,
    0xff, 0xc0, 0x7f, 0xff, 0xff, 0x80, 0xff, 0x80, 0x7f, 0xff, 0xff, 0x80, 0x7f, 0x00, 0x7f, 0xff,
    0xff, 0x80, 0x7f, 0x00, 0x7f, 0xff, 0xff, 0x80, 0xff, 0x80, 0x7f, 0xff, 0xff, 0x81, 0xff, 0xc0,
    0x7f, 0xff, 0xff, 0x83, 0xf7, 0xe0, 0x7f, 0xff, 0xff, 0x87, 0xe3, 0xf0, 0x7f, 0xff, 0xff, 0x8f,
    0xc1, 0xf0, 0x7f, 0xff, 0xff, 0x8f, 0x80, 0xf8, 0x3f, 0xff, 0xff, 0x8f, 0x00, 0x70, 0x3f, 0xff,
    0xff, 0x84, 0x00, 0x20, 0x1f, 0xff, 0xff, 0x80, 0x00, 0x00, 0x0f, 0xff, 0xff, 0x80, 0x00, 0x00,
    0x00, 0x07, 0xff, 0x80, 0x00, 0x00, 0x00, 0x03, 0xff, 0x80, 0x00, 0x00, 0x00, 0x01, 0xff, 0x80,
    0x00, 0x00, 0x00, 0x00, 0xff, 0x80, 0x00, 0x00, 0x00, 0x00, 0x7f, 0x80, 0x00, 0x00, 0x00, 0x00,
    0x1f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x0f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x07, 0x80, 0x00, 0x00,
    0x00, 0x00, 0x03, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

const unsigned char ledOnBitmap[] PROGMEM = {
    0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00,
    0x00, 0x00, 0x00, 0x18, 0x07, 0x00, 0xc0, 0x00, 0x00, 0x1c, 0x07, 0x01, 0xc0, 0x00, 0x00, 0x1e,
    0x07, 0x03, 0xc0, 0x00, 0x00, 0x0e, 0x07, 0x03, 0x80, 0x00, 0x00, 0x0f, 0x00, 0x07, 0x80, 0x00,
    0x00, 0x07, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x1e, 0x00, 0x1f, 0xc0, 0x03, 0xc0, 0x0f, 0x80, 0x7f, 0xf0, 0x0f, 0x80, 0x07, 0xc1,
    0xff, 0xfc, 0x1f, 0x00, 0x03, 0xc3, 0xe0, 0x3e, 0x1e, 0x00, 0x00, 0x07, 0xc0, 0x0f, 0x00, 0x00,
    0x00, 0x07, 0x00, 0x07, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x07, 0x80, 0x00, 0x00, 0x0e, 0x00, 0x03,
    0x80, 0x00, 0x00, 0x0e, 0x00, 0x03, 0x80, 0x00, 0x00, 0x1c, 0x00, 0x01, 0xc0, 0x00, 0x7f, 0x1c,
    0x00, 0x01, 0xc3, 0xf0, 0x7f, 0x1c, 0x00, 0x01, 0xc7, 0xf0, 0x3c, 0x0e, 0x00, 0x03, 0x81, 0xe0,
    0x00, 0x0e, 0x00, 0x03, 0x80, 0x00, 0x00, 0x0e, 0x00, 0x03, 0x80, 0x00, 0x00, 0x0f, 0x00, 0x07,
    0x80, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00, 0x00, 0x00, 0x07, 0x80, 0x0f, 0x00, 0x00, 0x01, 0xc3,
    0xc0, 0x1e, 0x1c, 0x00, 0x07, 0xc1, 0xc0, 0x1c, 0x1f, 0x00, 0x0f, 0x81, 0xe0, 0x3c, 0x0f, 0x80,
    0x1e, 0x00, 0xe0, 0x38, 0x03, 0xc0, 0x0c, 0x00, 0xe0, 0x38, 0x01, 0x80, 0x00, 0x00, 0xf0, 0x78,
    0x00, 0x00, 0x00, 0x00, 0x7f, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x7f, 0xf0, 0x00, 0x00, 0x00, 0x00,
    0x3f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0, 0x00, 0x00,
    0x00, 0x00, 0x3f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0,
    0x00, 0x00, 0x00, 0x00, 0x1f, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00};

const unsigned char ledOffBitmap[] PROGMEM = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x1f, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x7f, 0xf0, 0x00, 0x00, 0x00, 0x01,
    0xff, 0xfc, 0x00, 0x00, 0x00, 0x03, 0xe0, 0x3e, 0x00, 0x00, 0x00, 0x07, 0xc0, 0x0f, 0x00, 0x00,
    0x00, 0x07, 0x00, 0x07, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x07, 0x80, 0x00, 0x00, 0x0e, 0x00, 0x03,
    0x80, 0x00, 0x00, 0x0e, 0x00, 0x03, 0x80, 0x00, 0x00, 0x1c, 0x00, 0x01, 0xc0, 0x00, 0x00, 0x1c,
    0x00, 0x01, 0xc0, 0x00, 0x00, 0x1c, 0x00, 0x01, 0xc0, 0x00, 0x00, 0x0e, 0x00, 0x03, 0x80, 0x00,
    0x00, 0x0e, 0x00, 0x03, 0x80, 0x00, 0x00, 0x0e, 0x00, 0x03, 0x80, 0x00, 0x00, 0x0f, 0x00, 0x07,
    0x80, 0x00, 0x00, 0x07, 0x00, 0x07, 0x00, 0x00, 0x00, 0x07, 0x80, 0x0f, 0x00, 0x00, 0x00, 0x03,
    0xc0, 0x1e, 0x00, 0x00, 0x00, 0x01, 0xc0, 0x1c, 0x00, 0x00, 0x00, 0x01, 0xe0, 0x3c, 0x00, 0x00,
    0x00, 0x00, 0xe0, 0x38, 0x00, 0x00, 0x00, 0x00, 0xe0, 0x38, 0x00, 0x00, 0x00, 0x00, 0xf0, 0x78,
    0x00, 0x00, 0x00, 0x00, 0x7f, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x7f, 0xf0, 0x00, 0x00, 0x00, 0x00,
    0x3f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0, 0x00, 0x00,
    0x00, 0x00, 0x3f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xe0,
    0x00, 0x00, 0x00, 0x00, 0x1f, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00};

	const unsigned char settingsBitmap[] PROGMEM = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1f, 0x80, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x3f, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xc0, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x3f, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7f, 0xe0, 0x00, 0x00, 0x00,
    0x00, 0x01, 0xc0, 0x7f, 0xe0, 0x38, 0x00, 0x00, 0x00, 0x03, 0xf0, 0x7f, 0xe0, 0xfc, 0x00, 0x00,
    0x00, 0x07, 0xf9, 0xff, 0xf9, 0xfe, 0x00, 0x00, 0x00, 0x0f, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00,
    0x00, 0x0f, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x0f, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00,
    0x00, 0x07, 0xff, 0xff, 0xff, 0xfe, 0x00, 0x00, 0x00, 0x07, 0xff, 0xff, 0xff, 0xfe, 0x00, 0x00,
    0x00, 0x03, 0xff, 0xff, 0xff, 0xfc, 0x00, 0x00, 0x00, 0x01, 0xff, 0xff, 0xff, 0xf8, 0x00, 0x00,
    0x00, 0x01, 0xff, 0xff, 0xff, 0xf8, 0x00, 0x00, 0x00, 0x03, 0xff, 0xf0, 0x7f, 0xfc, 0x00, 0x00,
    0x00, 0x03, 0xff, 0xc0, 0x3f, 0xfc, 0x00, 0x00, 0x00, 0x1f, 0xff, 0x80, 0x1f, 0xff, 0x80, 0x00,
    0x00, 0xff, 0xff, 0x00, 0x0f, 0xff, 0xf0, 0x00, 0x01, 0xff, 0xff, 0x00, 0x07, 0xff, 0xf8, 0x00,
    0x01, 0xff, 0xfe, 0x00, 0x07, 0xff, 0xf8, 0x00, 0x01, 0xff, 0xfe, 0x00, 0x07, 0xff, 0xf8, 0x00,
    0x01, 0xff, 0xfe, 0x00, 0x07, 0xff, 0xf8, 0x00, 0x01, 0xff, 0xfe, 0x00, 0x07, 0xff, 0xf8, 0x00,
    0x01, 0xff, 0xfe, 0x00, 0x07, 0xff, 0xf8, 0x00, 0x00, 0xff, 0xff, 0x00, 0x0f, 0xff, 0xf0, 0x00,
    0x00, 0x1f, 0xff, 0x80, 0x1f, 0xff, 0x80, 0x00, 0x00, 0x03, 0xff, 0xc0, 0x3f, 0xfc, 0x00, 0x00,
    0x00, 0x03, 0xff, 0xe0, 0x7f, 0xfc, 0x00, 0x00, 0x00, 0x01, 0xff, 0xff, 0xff, 0xf8, 0x00, 0x00,
    0x00, 0x01, 0xff, 0xff, 0xff, 0xf8, 0x00, 0x00, 0x00, 0x03, 0xff, 0xff, 0xff, 0xfc, 0x00, 0x00,
    0x00, 0x07, 0xff, 0xff, 0xff, 0xfe, 0x00, 0x00, 0x00, 0x07, 0xff, 0xff, 0xff, 0xfe, 0x00, 0x00,
    0x00, 0x0f, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x0f, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00,
    0x00, 0x0f, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x07, 0xf9, 0xff, 0xf9, 0xfe, 0x00, 0x00,
    0x00, 0x03, 0xf0, 0x7f, 0xe0, 0xfc, 0x00, 0x00, 0x00, 0x01, 0xc0, 0x7f, 0xe0, 0x38, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x7f, 0xe0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xc0, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x3f, 0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0xc0, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x1f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
	
	const unsigned char gammaBitmap [] PROGMEM = {
	0x30, 0x00, 0x78, 0x70, 0xe8, 0xe0, 0xc4, 0xe0, 0x84, 0xc0, 0x05, 0xc0, 0x05, 0x80, 0x07, 0x80, 
	0x03, 0x00, 0x07, 0x00, 0x0e, 0x00, 0x0e, 0x00, 0x1e, 0x00, 0x1e, 0x00, 0x1e, 0x00, 0x3e, 0x00, 
	0x1c, 0x00, 0x00, 0x00
};

    const unsigned char betaBitmap [] PROGMEM = {
	0x00, 0xc0, 0x00, 0x03, 0xf0, 0x00, 0x07, 0x18, 0x00, 0x06, 0x18, 0x00, 0x0e, 0x18, 0x00, 0x0e, 
	0x18, 0x00, 0x0e, 0xf8, 0x00, 0x0e, 0x1c, 0x00, 0x0e, 0x0c, 0x00, 0x0e, 0x0c, 0x00, 0x0e, 0x0c, 
	0x00, 0x0e, 0x0c, 0x00, 0x0f, 0x1c, 0x00, 0x0f, 0xf8, 0x00, 0x0e, 0x00, 0x00, 0x0e, 0x00, 0x00, 
	0x0c, 0x00, 0x00, 0x00, 0x00, 0x00
};
	const unsigned char wifiBitmap [] PROGMEM = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0xf0, 0x00, 0x0f, 0xfe, 0x00, 0x3f, 0xff, 0x80, 0x78, 
	0x03, 0xc0, 0xe0, 0x00, 0xe0, 0x47, 0xfc, 0x40, 0x0f, 0xfe, 0x00, 0x1c, 0x07, 0x00, 0x08, 0x02, 
	0x00, 0x01, 0xf0, 0x00, 0x03, 0xf8, 0x00, 0x01, 0x10, 0x00, 0x00, 0x40, 0x00, 0x00, 0xe0, 0x00, 
	0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

    

void drawHomePage();
void drawSettingsPage();
void drawUnitsPage();
void drawCalibrationPage();
void drawButtonLED();
void drawButtonBuzzer();
void checkTouch();
void updateDisplay();
void calculateStatistics();
void drawCharacteristicsPage();
void updateCharacteristicsPage();
void drawWifiPage();
void drawRadiationSymbols();

void IRAM_ATTR handlePulse() {
  static unsigned long last_pulse = 0;
  if (micros() - last_pulse > PULSE_DEBOUNCE_US) {
    pulseCount++;
    totalCounts++;
    
    if (buzzerEnabled) {
      tone(BUZZER_PIN, 2471, 50);
    }
    
    if (ledEnabled) {
      digitalWrite(LED_PIN, HIGH);
      delayMicroseconds(1000);
      digitalWrite(LED_PIN, LOW);
    }
    
    last_pulse = micros();
  }
}

void measurement_init() {
  window_size = 60;
  update_period = 1000;
  cdose = 0;
  totalCounts = 0;
  startTime = millis(); // Inicia contagem do tempo
}

void geiger_loop() {
  if ((millis() - geiger_counter_millis) >= update_period) {
    if (millis() - startTime < 30000) return; // Ignora os primeiros 30s

    for (int i = (window_size - 1); i > 0; i--) {
      count_window[i] = count_window[i - 1];
    }
    count_window[0] = pulseCount;
    pulseCount = 0;

    cpm = 0;
    for (int i = 0; i < window_size; i++) {
      cpm += count_window[i];
    }
    cpm *= (60.0 / window_size);

    // --- Atualiza dose sempre em µSv/h ---
    float usv_internal = cpm / float(conversionFactor); // sempre µSv/h

    // --- Exibição / modo selecionado ---
    if (doseUnits == 0) {
      // Exibir e enviar em µSv/h
      usv = usv_internal;
    } else {
      // Exibir em mR/h (1 mR/h = 10 µSv/h)
      usv = usv_internal * 0.1;
    }

    // --- Acumula sempre em µSv ---
    cdose += usv_internal * (update_period / 3600000.0);

    measurementCount++;
    double delta = cpm - meanCPM;
    meanCPM += delta / measurementCount;
    uncertaintyCPM = sqrt(meanCPM);
    // -------------------------------

    geiger_counter_millis = millis();
  }
}



void updateCharacteristicsPage() {
  if (page != 5) return;
  
  tft.setTextColor(COLOR_TEXT, COLOR_BG);
  tft.setTextSize(1);
  
  // Média CPM 
  tft.fillRect(140, 60, 80, 10, COLOR_BG);
  tft.setCursor(150, 60);
  tft.printf("%.1f", meanCPM);
  
 /* // Desvio Padrão
  tft.fillRect(140, 80, 80, 10, COLOR_BG);
  tft.setCursor(150, 80);
  tft.printf("%.2f", stdDevCPM);*/
  
  // Incerteza
  tft.fillRect(140, 80, 80, 10, COLOR_BG);
  tft.setCursor(150, 80);
  tft.printf("%.2f", uncertaintyCPM);
  
  // Número de Medições
  tft.fillRect(140, 100, 80, 10, COLOR_BG);
  tft.setCursor(150, 100);
  tft.print(measurementCount);
  
  Serial.printf("Stats Updated - Mean: %.1f, StdDev: %.2f, Uncertainty: %.2f, Measurements: %d\n", 
                meanCPM, uncertaintyCPM, measurementCount);
}

void geiger_tube_init() {
  pinMode(TUBE_HV_PIN, OUTPUT);
  ledcSetup(0, TUBE_HV_FREQ, 8);
  ledcAttachPin(TUBE_HV_PIN, 0);
  
  for(int i=0; i<=TUBE_HV_DEF_DUTY; i+=5) {
    ledcWrite(0, i);
    delay(HV_RAMP_STEP_DELAY);
  }

  pinMode(TUBE_DETECT_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TUBE_DETECT_PIN), handlePulse, FALLING);
}

/*void IRAM_ATTR geiger_isr() {
  // Apenas sinaliza, não executa lógica complexa
  static unsigned long lastISR = 0;
  if (micros() - lastISR > 1000) {
    geiger_counter_millis = millis(); // Apenas atualiza timestamp
    lastISR = micros();
  }
}*/

String getRuntime() {
  unsigned long runtime = (millis() - startTime) / 1000; // segundos
  int hours = runtime / 3600;
  int minutes = (runtime % 3600) / 60;
  int seconds = runtime % 60;
  
  char buffer[12];
  snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", hours, minutes, seconds);
  return String(buffer);
}

void drawWifiIcon() {
  // Desenhar ícone WiFi se estiver conectado
  if (wifiConnected) {
    tft.drawBitmap(188, 1, wifiBitmap, 19, 19, COLOR_TEXT);
  } else {
    // Limpa a área do ícone WiFi se não estiver conectado
    tft.fillRect(188, 1, 19, 19, COLOR_BG);
  }
}

void calculateStatistics() {
    // Calcula a média
    meanCPM = 0.0;
    for (int i = 0; i < STATS_WINDOW; i++) {
        meanCPM += cpmHistory[i];
    }
    meanCPM /= STATS_WINDOW;

  /*  // Calcula o desvio padrão
    stdDevCPM = 0.0;
    for (int i = 0; i < STATS_WINDOW; i++) {
        stdDevCPM += pow(cpmHistory[i] - meanCPM, 2);
    }
    stdDevCPM = sqrt(stdDevCPM / STATS_WINDOW);*/

    // Calcula a incerteza (raiz quadrada da média para distribuição de Poisson)
    uncertaintyCPM = sqrt(meanCPM);

    measurementCount++;
    
    // Debug
    Serial.printf("Stats - Mean: %.2f, StdDev: %.2f, Uncertainty: %.2f\n", 
                  meanCPM, uncertaintyCPM);
}


void drawHomePage() {
  tft.fillScreen(COLOR_BG);
  tft.drawRect(0, 0, tft.width(), tft.height(), COLOR_TEXT);
  
  // Desenhar símbolos de radiação
  drawRadiationSymbols();
  
   // Desenhar ícone WiFi
  drawWifiIcon(); 
  
  // Cabeçalho com hora
  tft.setTextColor(COLOR_TEXT);
    tft.setTextFont(2);
    tft.setTextSize(1);
    tft.setCursor(4, 5);
  
  if (gps.time.isValid()) {
    int horaLocal = (gps.time.hour() + 2 + 24) % 24;
    char timeStr[9];
    snprintf(timeStr, sizeof(timeStr), "%02d:%02d:%02d", 
             horaLocal, gps.time.minute(), gps.time.second());
    tft.setTextFont(1);
	tft.println(timeStr);
  } else {
    tft.println("--:--:--"); // Placeholder quando não há GPS
  }
  
    // RESET das configurações de texto para os outros elementos
  tft.setTextFont(1);
  tft.setTextSize(1);
  
  
  // Painel de dose - CORRIGIDO: usar fillRoundRect em vez de drawRoundRect
  tft.fillRoundRect(3, 26, 234, 69, 3, 0x630C);
  tft.setTextSize(2);
  tft.setCursor(12, 36);
  tft.println("TAXA DE DOSE:");
  
  // Painel do nível de radiação - ADICIONAR para garantir que seja redesenhado
  tft.fillRoundRect(3, 94, 234, 21, 3, 0xF9BF); // Cor padrão "Normal"
  tft.setTextSize(2);
  tft.setCursor(15, 98);
  tft.setTextColor(0xFFFF);
  tft.println("NORMAL");
  
  // CPM
  tft.setTextFont(2);
  tft.setCursor(12, 120);
  tft.println("CPM:");
  tft.drawRoundRect(3, 117, 234, 32, 3, DOSEBACKGROUND);
  
  // Dose acumulada
  tft.fillRoundRect(3, 151, 185, 25, 4, 0x630C);
  tft.setTextFont(1);
  tft.setCursor(9, 158);
  tft.setTextColor(TFT_WHITE, 0x630C);
  tft.println("DOSE TOTAL");

  // Runtime
  tft.setTextColor(0xFFFF, 0x0000);
  tft.setCursor(7, 260);
  tft.println("Run time");
  
  // Área da dose total - LIMPAR e redesenhar
  tft.fillRect(7, 184, 100, 20, COLOR_BG);
  tft.setCursor(7, 184);
  tft.setTextFont(1);
  tft.setTextSize(2);
  tft.print("uSv: ");
  tft.print(cdose, 4);
  
  // Área do runtime - LIMPAR e redesenhar
  tft.fillRect(7, 280, 100, 20, COLOR_BG);
  tft.setCursor(7, 280);
  tft.println(getRuntime());
  
  // Botão Settings
  tft.fillRoundRect(184, 259, 58, 57, 3, 0x6269);
  tft.drawBitmap(182, 257, settingsBitmap, 60, 60, 0xFFFF);

  // Botões de controle
  drawButtonLED();
  drawButtonBuzzer();
  
  // Forçar atualização imediata dos valores
  updateDisplay();
} 

 void drawRadiationSymbols() {
  // Símbolo beta
  tft.drawBitmap(BETA_SYMBOL_X, BETA_SYMBOL_Y, betaBitmap, 18, 18, COLOR_TEXT);
  
  // Símbolo gama
  tft.drawBitmap(GAMMA_SYMBOL_X, GAMMA_SYMBOL_Y, gammaBitmap, 12, 18, COLOR_TEXT);
  
  // Sinal de "+" entre os símbolos
  tft.setTextSize(2);
  tft.setCursor(118, 4);
  tft.println("+");
}

void drawWifiPage() {
  tft.fillScreen(COLOR_BG);
  tft.drawRect(0, 0, tft.width(), tft.height(), COLOR_TEXT);
  
  // Cabeçalho
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.setCursor(10, 20);
  tft.println("CONFIGURACAO WIFI");
  
  // Botão Ligar/Desligar WiFi
  if (wifiEnabled) {
    tft.fillRoundRect(20, 50, 200, 40, 5, 0x3B8F); // Verde quando ligado
  } else {
    tft.fillRoundRect(20, 50, 200, 40, 5, 0xB9C7); // Vermelho quando desligado
  }
  tft.drawRoundRect(20, 50, 200, 40, 5, COLOR_TEXT);
  tft.setCursor(37, 61);
  tft.println("WIFI: ");
  tft.setCursor(100, 61);
  if (wifiEnabled) {
    tft.println("LIGADO");
  } else {
    tft.println("DESLIGADO");
  }
  
  // Status da conexão
tft.fillRoundRect(20, 100, 200, 40, 5, COLOR_PANEL);
tft.setCursor(30, 115);
tft.println("Status: ");

// Limpa a área do ícone antes de desenhar
tft.fillRect(115, 110, 25, 25, COLOR_PANEL);

if (wifiConnected) {
  // Ícone WiFi conectado
  tft.drawBitmap(115, 110, wifiBitmap, 19, 19, COLOR_TEXT);
} else if (wifiConnecting) {
  // Desenha um círculo animado (pontos) para indicar conexão
  tft.fillCircle(125, 120, 3, COLOR_TEXT);
  tft.fillCircle(132, 120, 3, COLOR_TEXT);
  tft.fillCircle(139, 120, 3, COLOR_TEXT);
} else {
  // Ícone WiFi com "X" (desconectado)
  tft.drawBitmap(115, 110, wifiBitmap, 19, 19, COLOR_TEXT);
  // Desenha um "X" sobre o ícone
  tft.drawLine(115, 110, 134, 129, TFT_RED);
  tft.drawLine(134, 110, 115, 129, TFT_RED);
}
  
  // Botão Conectar
  tft.fillRoundRect(20, 150, 200, 40, 5, 0x2A86);
  tft.setTextSize(2);
  tft.setCursor(75, 165);
  tft.println("CONECTAR");
  
  // Botão Desconectar
  tft.fillRoundRect(20, 200, 200, 40, 5, 0xB9C7);
  tft.setCursor(59, 215);
  tft.println("DESCONECTAR");
  
  // Botão Voltar
  tft.fillRoundRect(20, 250, 200, 40, 5, 0x3B8F);
  tft.setCursor(85, 265);
  tft.println("VOLTAR");
}

void drawSettingsPage() {
  tft.fillScreen(COLOR_BG);
  tft.drawRect(0, 0, tft.width(), tft.height(), COLOR_TEXT);
  
  // Cabeçalho
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.setCursor(40, 20);
  tft.println("CONFIGURACOES");
  
  // Botões das opções
  tft.fillRoundRect(20, 50, 200, 40, 5, 0x6269);
  tft.setCursor(80, 65);
  tft.println("UNIDADES");
  
  tft.fillRoundRect(20, 100, 200, 40, 5, 0x6269);
  tft.setCursor(50, 115);
  tft.println("ESTATISTICAS");
  
  tft.fillRoundRect(20, 150, 200, 40, 5, 0x6269);
  tft.setCursor(60, 165);
  tft.println("CALIBRACAO");
  
  // NOVO BOTÃO: Configuração WiFi
  tft.fillRoundRect(20, 200, 200, 40, 5, 0x6269);
  tft.setCursor(100, 215);
  tft.println("WIFI");
  
  // Botão Voltar
  tft.fillRoundRect(20, 250, 200, 40, 5, 0x3B8F);
  tft.setCursor(90, 265);
  tft.println("VOLTAR");
}

void drawUnitsPage() {
  tft.fillScreen(COLOR_BG);
  tft.drawRect(0, 0, tft.width(), tft.height(), COLOR_TEXT);
  
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2); // SEU ESTILO
  tft.setCursor(75, 20);
  tft.println("UNIDADES");
  tft.drawLine(10, 45, 230, 45, COLOR_TEXT);
  
  // Botão uSv/h
  if (doseUnits == 0) {
    tft.fillRoundRect(20, 50, 200, 40, 5, 0x2A86);
  } else {
    tft.fillRoundRect(20, 50, 200, 40, 5, 0x6269);
  }
  tft.setTextFont(1); // SEU ESTILO
  tft.setCursor(80, 65);
  tft.println("uSv/h");
  
  // Botão mR/h
  if (doseUnits == 1) {
    tft.fillRoundRect(20, 100, 200, 40, 5, 0x2A86);
  } else {
    tft.fillRoundRect(20, 100, 200, 40, 5, 0x6269);
  }
  tft.setCursor(80, 115);
  tft.println("mR/h");
  
  // Botão Voltar - MAIS VISÍVEL
  tft.fillRoundRect(20, 150, 200, 40, 5, 0x3B8F);
  tft.setCursor(90, 165);
  tft.println("VOLTAR");
}

void drawCharacteristicsPage() {
  tft.fillScreen(COLOR_BG);
  tft.drawRect(0, 0, tft.width(), tft.height(), COLOR_TEXT);
  
  // Cabeçalho simples
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.setCursor(50, 20);
  tft.println("ESTATISTICAS");
  
  // Linha divisória
  tft.drawLine(10, 45, 230, 45, COLOR_TEXT);
  
  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT);
  
  // Média CPM
  tft.setCursor(10, 60);
  tft.print("Media CPM:");
  tft.setCursor(150, 60);
  tft.printf("%.1f", meanCPM);
  
 /* // Desvio Padrão
  tft.setCursor(10, 80);
  tft.print("Desvio Padrao:");
  tft.setCursor(150, 80);
  tft.printf("%.2f", stdDevCPM);*/
  
  // Incerteza
  tft.setCursor(10, 80);
  tft.print("Incerteza:");
  tft.setCursor(150, 80);
  tft.printf("%.2f", uncertaintyCPM);
  
  // Número de Medições
  tft.setCursor(10, 100);
  tft.print("Medicoes:");
  tft.setCursor(150, 100);
  tft.print(measurementCount);
  
  // Botão Voltar simples
  tft.fillRoundRect(80, 190, 80, 35, 5, 0x3B8F);
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.setCursor(85, 200);
  tft.println("VOLTAR");
  
  // Força cálculo imediato das estatísticas
  if (statsInitialized) {
    calculateStatistics();
  }
  
  Serial.println("Página de Estatísticas desenhada - aguardando atualizações");
}

void drawCalibrationPage() {
  tft.fillScreen(COLOR_BG);
  tft.drawRect(0, 0, tft.width(), tft.height(), COLOR_TEXT);
  
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2); // SEU ESTILO
  tft.setCursor(56, 20);
  tft.println("CALIBRACAO");
  tft.drawLine(10, 45, 230, 45, COLOR_TEXT);

  
  tft.setTextFont(1); // SEU ESTILO
  tft.setCursor(5, 60);
  tft.println("Factor atual:");
  tft.setCursor(170, 60);
  tft.println(conversionFactor);
  //tft.setCursor(180, 60);
  //tft.println("CPM/uSv");
  
  // Botões +/-
  tft.fillRoundRect(80, 90, 80, 40, 5, 0x6269);
  tft.setCursor(110, 105);
  tft.println("+");
  
  tft.fillRoundRect(80, 140, 80, 40, 5, 0x6269);
  tft.setCursor(110, 155);
  tft.println("-");
  
  // Botão Voltar - MAIS VISÍVEL
  tft.fillRoundRect(20, 190, 200, 40, 5, 0x3B8F);
  tft.setCursor(90, 205);
  tft.println("VOLTAR");
}

void updateDisplay() {
  // Se não estiver na página principal, não atualize
  if (page != 0) {
    return;
  }
  
  // Atualiza ícone WiFi
  drawWifiIcon();  
  
  // Atualiza hora
    tft.fillRect(4, 5, 100, 20, COLOR_BG);
    tft.setTextColor(COLOR_TEXT);
    tft.setTextFont(2);
    tft.setTextSize(1);
    tft.setCursor(4, 5);
  
  if (gps.time.isValid()) {
    int horaLocal = (gps.time.hour() + 2 + 24) % 24;
    char timeStr[9];
    snprintf(timeStr, sizeof(timeStr), "%02d:%02d:%02d", 
             horaLocal, gps.time.minute(), gps.time.second());
    tft.println(timeStr);
  } else {
    tft.println("--:--:--"); // Placeholder quando não há GPS
  }
  
  // RESET das configurações de texto para os outros elementos
  tft.setTextFont(1);
  tft.setTextSize(1);
  
  // Atualiza dose rate
  tft.fillRect(44, 52, 120, 20, 0x630C);

  // Primeiro desenha o número com texto grande
  tft.setTextSize(4);
  tft.setTextColor(COLOR_TEXT, 0x630C);

  char doseStr[10];
  if (usv < 10) {
    dtostrf(usv, 4, 2, doseStr);
  } else if (usv < 100) {
    dtostrf(usv, 4, 1, doseStr);
  } else {
    dtostrf(usv, 4, 0, doseStr);
  }

  // Desenha apenas o número
  tft.setCursor(12, 54);
  tft.print(doseStr);

  // Agora desenha a unidade com texto menor
  tft.setTextSize(3);
  tft.setTextColor(COLOR_TEXT, 0x630C);

  // Calcula a posição da unidade (após o número)
  int textWidth = strlen(doseStr) * 24;
  tft.setCursor(12 + textWidth + 5, 60);
  if (doseUnits == 0) {
    tft.print("uSv/h");
  } else {
    tft.print("mR/h");
  }

  // Atualiza CPM
  tft.fillRect(75, 122, 80, 25, COLOR_BG);
  tft.setTextSize(3);
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(75, 125);
  tft.println(cpm);
  
  // Atualiza nível de radiação
  if (usv >= 1.0) {
    radiationLevel = "ALTO!";
    tft.fillRoundRect(3, 94, 234, 21, 3, 0xFFE0);
    tft.setTextSize(2);
    tft.setCursor(15, 98);
    tft.setTextColor(0xFFFF);
    tft.println("PERIGO");
    tft.drawRect(0, 0, tft.width(), tft.height(), 0xFFE0);
  } else if (usv >= 0.5) {
    radiationLevel = "Elevado";
    tft.fillRoundRect(3, 94, 234, 21, 3, 0xF800);
    tft.setTextSize(2);
    tft.setCursor(15, 98);
    tft.setTextColor(0xFFFF);
    tft.println("ELEVADO");
    tft.drawRect(0, 0, tft.width(), tft.height(), 0xF800);
  } else {
    radiationLevel = "Normal";
    tft.fillRoundRect(3, 94, 234, 21, 3, 0xF9BF);
    tft.setTextSize(2);
    tft.setCursor(15, 98);
    tft.setTextColor(0xFFFF);
    tft.println("NORMAL");
    tft.drawRect(0, 0, tft.width(), tft.height(), 0xF9BF);
  }

  // Atualiza runtime
  tft.fillRect(7, 280, 100, 20, COLOR_BG);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextFont(1);
  tft.setTextSize(2);
  tft.setCursor(7, 280);
  tft.println(getRuntime());
  
  // Atualiza dose total
  tft.fillRect(7, 184, 100, 20, COLOR_BG);
  tft.setCursor(7, 184);
  tft.setTextFont(1);
  tft.setTextSize(2);
  tft.print("uSv: ");
  tft.print(cdose, 4);
}

void checkTouch() {
  uint16_t t_x = 0, t_y = 0;
  if (tft.getTouch(&t_x, &t_y)) {
    #ifdef DEBUG_TOUCH
    Serial.print("Touch detectado em: X=");
    Serial.print(t_x);
    Serial.print(" Y=");
    Serial.println(t_y);
    #endif
    
    if (!wasTouched) {
      wasTouched = true;
      
      // PÁGINA PRINCIPAL (0)
      if (page == 0) {
        // Botão LED
        if (t_x >= BUTTON_LED_X && t_x <= BUTTON_LED_X + BUTTON_LED_W &&
            t_y >= BUTTON_LED_Y && t_y <= BUTTON_LED_Y + BUTTON_LED_H) {
          ledEnabled = !ledEnabled;
          drawButtonLED();
        }
        
        // Botão Buzzer
        else if (t_x >= BUTTON_BUZZER_X && t_x <= BUTTON_BUZZER_X + BUTTON_BUZZER_W &&
                 t_y >= BUTTON_BUZZER_Y && t_y <= BUTTON_BUZZER_Y + BUTTON_BUZZER_H) {
          buzzerEnabled = !buzzerEnabled;
          drawButtonBuzzer();
        }
        
        // Botão Settings
        else if (t_x >= BUTTON_SETTINGS_X && t_x <= BUTTON_SETTINGS_X + BUTTON_SETTINGS_W &&
                 t_y >= BUTTON_SETTINGS_Y && t_y <= BUTTON_SETTINGS_Y + BUTTON_SETTINGS_H) {
          page = 1;
          drawSettingsPage();
        }
      }
      
      // PÁGINA CONFIGURAÇÕES (1)
      else if (page == 1) {
        // Unidades
        if (t_x >= 20 && t_x <= 220 && t_y >= 50 && t_y <= 90) {
          page = 2;
          drawUnitsPage();
        }
        // Estatísticas
        else if (t_x >= 20 && t_x <= 220 && t_y >= 100 && t_y <= 140) {
          page = 5;
          drawCharacteristicsPage();
        }
        // Calibração
        else if (t_x >= 20 && t_x <= 220 && t_y >= 150 && t_y <= 190) {
          page = 4;
          drawCalibrationPage();
        }
        // Configuração WiFi
        else if (t_x >= 20 && t_x <= 220 && t_y >= 200 && t_y <= 240) {
          page = 6;
          drawWifiPage();
        }
        // Voltar
        else if (t_x >= 20 && t_x <= 220 && t_y >= 250 && t_y <= 290) {
          page = 0;
          drawHomePage();
          lastUpdate = 0;
          updateDisplay();
        }
      }
      
      // PÁGINA UNIDADES (2)
      else if (page == 2) {
        // uSv/h
        if (t_x >= 20 && t_x <= 220 && t_y >= 50 && t_y <= 90) {
          doseUnits = 0;
          drawUnitsPage();
        }
        // mR/h
        else if (t_x >= 20 && t_x <= 220 && t_y >= 100 && t_y <= 140) {
          doseUnits = 1;
          drawUnitsPage();
        }
        // Voltar
        else if (t_x >= 20 && t_x <= 220 && t_y >= 150 && t_y <= 190) {
          page = 1;
          drawSettingsPage();
        }
      }
      
      // PÁGINA CALIBRAÇÃO (4)
      else if (page == 4) {
        // Botão +
        if (t_x >= 80 && t_x <= 160 && t_y >= 90 && t_y <= 130) {
          conversionFactor++;
          if (conversionFactor > 255) conversionFactor = 255;
          drawCalibrationPage();
        }
        // Botão -
        else if (t_x >= 80 && t_x <= 160 && t_y >= 140 && t_y <= 180) {
          conversionFactor--;
          if (conversionFactor < 1) conversionFactor = 1;
          drawCalibrationPage();
        }
        // Voltar
        else if (t_x >= 20 && t_x <= 220 && t_y >= 190 && t_y <= 230) {
          page = 1;
          drawSettingsPage();
        }
      }
      
      // PÁGINA ESTATÍSTICAS (5)
      else if (page == 5) {
        // Botão Voltar
        if (t_x >= 70 && t_x <= 170 && t_y >= 190 && t_y <= 230) {
          page = 1;
          drawSettingsPage();
        }
      }
      
      // PÁGINA WIFI (6)
      else if (page == 6) {
        // Ligar/Desligar WiFi
        if (t_x >= 20 && t_x <= 220 && t_y >= 50 && t_y <= 90) {
          wifiEnabled = !wifiEnabled;
          if (!wifiEnabled) {
            WiFi.disconnect();
            wifiConnected = false;
            wifiConnecting = false;
            WiFi.mode(WIFI_OFF);
          }
          drawWifiPage();
        }
        // Conectar
        else if (t_x >= 20 && t_x <= 220 && t_y >= 150 && t_y <= 190) {
          if (wifiEnabled && !wifiConnected && !wifiConnecting) {
            wifiConnecting = true;
            wifiConnectStart = millis();
            WiFi.mode(WIFI_STA);
            WiFi.begin(ssid, password);
            drawWifiPage();
          }
        }
        // Desconectar
        else if (t_x >= 20 && t_x <= 220 && t_y >= 200 && t_y <= 240) {
          if (wifiConnected) {
            WiFi.disconnect();
            wifiConnected = false;
            wifiConnecting = false;
            drawWifiPage();
          }
        }
        // Voltar
        else if (t_x >= 20 && t_x <= 220 && t_y >= 250 && t_y <= 290) {
          page = 1;
          drawSettingsPage();
        }
      }
    }
  } else {
    wasTouched = false;
  }
}

void drawButtonLED() {
  tft.fillRoundRect(BUTTON_LED_X, BUTTON_LED_Y, BUTTON_LED_W, BUTTON_LED_H, 3, 0x6269);
  if (ledEnabled) {
    tft.drawBitmap(BUTTON_LED_X, BUTTON_LED_Y, ledOnBitmap, BUTTON_LED_W, BUTTON_LED_H, COLOR_TEXT);
  } else {
    tft.drawBitmap(BUTTON_LED_X, BUTTON_LED_Y, ledOffBitmap, BUTTON_LED_W, BUTTON_LED_H, COLOR_TEXT);
  }
}

void drawButtonBuzzer() {
  tft.fillRoundRect(BUTTON_BUZZER_X, BUTTON_BUZZER_Y, BUTTON_BUZZER_W, BUTTON_BUZZER_H, 3, 0x6269);
  if (buzzerEnabled) {
    tft.drawBitmap(BUTTON_BUZZER_X, BUTTON_BUZZER_Y, buzzerOnBitmap, BUTTON_BUZZER_W, BUTTON_BUZZER_H, COLOR_TEXT);
  } else {
    tft.drawBitmap(BUTTON_BUZZER_X, BUTTON_BUZZER_Y, buzzerOffBitmap, BUTTON_BUZZER_W, BUTTON_BUZZER_H, COLOR_TEXT);
  }
}

/*void touchCalibrate() {
  uint16_t calData[5];
  uint8_t calDataOK = 0;

  tft.fillScreen(TFT_BLACK);
  tft.setCursor(20, 0);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);

  tft.println("Touch corners as indicated");
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.println("Set to 0 for default values");

  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.println("");

  // Calibrate
  tft.calibrateTouch(calData, TFT_MAGENTA, TFT_BLACK, 15);

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.println("Calibration complete!");
  
  Serial.println("// Use this calibration code in setup():");
  Serial.print("  uint16_t calData[5] = { ");
  for (uint8_t i = 0; i < 5; i++) {
    Serial.print(calData[i]);
    if (i < 4) Serial.print(", ");
  }
  Serial.println(" };");
  Serial.println("  tft.setTouch(calData);");
  
  delay(5000);
}*/


void setup() {
  Serial.begin(115200);
  
  delay(3000);
  Serial.println("Iniciando sistema...");

  // 1. Inicializa pinos básicos PRIMEIRO
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);
  
  delay(100);

  // 2. Inicializa display
  Serial.println("Inicializando display...");
  tft.init();
  tft.setRotation(2);
  tft.fillScreen(COLOR_BG);
  tft.setTextWrap(false);
  
  delay(300);
  
  esp_task_wdt_init(30, false);

  // Calibração do touch
  uint16_t calData[5] = { 859, 2646, 522, 3021, 4 };
  tft.setTouch(calData);
  
  // Mensagem de inicialização
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.setCursor(20, 100);
  tft.print("INICIANDO...");
  delay(500);

  // 3. Inicializa GPS
  Serial.println("Inicializando GPS...");
  tft.setCursor(20, 130);
  tft.print("GPS...");
  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, RXD2, TXD2);
  delay(500);

  // 4. Inicializa Geiger
  Serial.println("Inicializando Geiger...");
  tft.setCursor(20, 150);
  tft.print("Geiger...");
  measurement_init();
  geiger_tube_init();
  delay(1000);
  
  // REMOVA a conexão WiFi automática do setup
  // WiFi não conecta automaticamente ao iniciar
  
  delay(500);
  
  Serial.println("Sistema pronto!");
  tft.setCursor(20, 190);
  tft.print("PRONTO!");
  delay(1000);
  
  drawHomePage();
}



void sendDataToServer() {
  // Só envia dados se estiver conectado ao WiFi
  if (!wifiConnected) {
    return;
  }
  if (!gps.time.isValid() || !gps.date.isValid()) {
    return;
  }
  char datetime[25];
  int horaLocal = (gps.time.hour() + 2 + 24) % 24;
  snprintf(datetime, sizeof(datetime), "%04d-%02d-%02d %02d:%02d:%02d",
           gps.date.year(), gps.date.month(), gps.date.day(),
           horaLocal, gps.time.minute(), gps.time.second());

  HTTPClient http;
  http.begin(serverUrl);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");

  String postData = 
      "datetime=" + String(datetime) +
      "&latitude=" + String(gps.location.lat(), 6) +
      "&longitude=" + String(gps.location.lng(), 6) +
      "&altitude=" + String(gps.altitude.meters(), 2) +
      "&cpm=" + String(cpm) +
      "&usv=" + String(usv, 4) +
      "&level=" + radiationLevel;

  int httpResponseCode = http.POST(postData);
  
  if (httpResponseCode > 0) {
    Serial.print("Dados enviados. Resposta: ");
    Serial.println(httpResponseCode);
  } else {
    Serial.print("Erro no envio: ");
    Serial.println(httpResponseCode);
  }
  http.end();
}

void loop() {
  static unsigned long lastSend = 0;
  static unsigned long lastTouchCheck = 0;
  static unsigned long lastGeigerUpdate = 0;
  static unsigned long lastGPSProcess = 0;
  static unsigned long lastDataSend = 0;
  unsigned long runtimeMs = millis() - startTime;

  // Processar GPS
  if (millis() - lastGPSProcess >= 100) {
    unsigned long start = millis();
    while (gpsSerial.available() > 0 && (millis() - start) < 50) {
      gps.encode(gpsSerial.read());
    }
    lastGPSProcess = millis();
  }

  // Atualizar Geiger
  if (millis() - lastGeigerUpdate >= 1000) {
    geiger_loop();
    lastGeigerUpdate = millis();
  }

  // Verificar toque
  if (millis() - lastTouchCheck >= 100) {
    checkTouch();
    lastTouchCheck = millis();
  }
  // Atualizar display
  if (millis() - lastSend >= 1000) {
    updateDisplay();
    lastSend = millis();
  }


// Verificar conexão WiFi
if (wifiEnabled && wifiConnecting) {
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    wifiConnecting = false;
    Serial.println("WiFi conectado!");
    if (page == WIFI_PAGE) {
      drawWifiPage(); // Atualizar página se estiver nela
    } else if (page == 0) {
      drawWifiIcon(); // Atualizar ícone na página principal
    }
  } else if (millis() - wifiConnectStart >= 15000) { // Timeout de 15s
    Serial.println("Timeout WiFi");
    wifiConnecting = false;
    wifiConnected = false;
    if (page == WIFI_PAGE) {
      drawWifiPage(); // Atualizar página se estiver nela
    } else if (page == 0) {
      drawWifiIcon(); // Atualizar ícone na página principal
    }
  }
}

  // Enviar dados para servidor
  if (millis() - lastDataSend >= 10000) { // Envia a cada 30 segundos
    if (wifiConnected && gps.location.isValid()) {
      sendDataToServer();
    }
    lastDataSend = millis();
  }

  // Debug GPS (opcional)
  if (gps.location.isUpdated() && gps.altitude.isUpdated() && gps.time.isUpdated()) {
    Serial.print("GPS OK - Lat: ");
    Serial.println(gps.location.lat(), 6);
  }
}