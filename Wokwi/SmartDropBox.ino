// PROJECT: Smart Drop-Box (Wokwi Version)
// By: Group 8 IoT

#define BLYNK_PRINT Serial
#define BLYNK_TEMPLATE_ID ""
#define BLYNK_TEMPLATE_NAME ""
#define BLYNK_AUTH_TOKEN ""

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <Keypad.h>
#include <LiquidCrystal_I2C.h> 

char ssid[] = "Wokwi-GUEST"; 
char pass[] = "";            

// PIN MAPPING
#define LOCK_LED_PIN 4   
#define TRIG_PIN     5
#define ECHO_PIN     18
#define BUZZER_PIN   19  
#define BEL_BUTTON   23  // Tombol Bangun (Wakeup)
#define LOCK_BUTTON  2   // Tombol Kurir Kunci Pintu

// I2C LCD
LiquidCrystal_I2C lcd(0x27, 16, 2);

// VARIABEL RTC (Data tidak hilang saat sleep)
RTC_DATA_ATTR int bootCount = 0;
RTC_DATA_ATTR bool isLocked = true;
RTC_DATA_ATTR char savedOTP[5] = "1234"; 

// RTOS Objects
TaskHandle_t TaskNetworkHandle;
TaskHandle_t TaskSecurityHandle;
TaskHandle_t TaskSensorHandle;
SemaphoreHandle_t xMutexOTP;   
QueueHandle_t logQueue;        
TimerHandle_t inactivityTimer; 

// Keypad
const byte ROWS = 4; const byte COLS = 4; 
char hexaKeys[ROWS][COLS] = {{'1','2','3','A'},{'4','5','6','B'},{'7','8','9','C'},{'*','0','#','D'}};
byte rowPins[ROWS] = {32, 33, 25, 26}; 
byte colPins[COLS] = {27, 14, 12, 13}; 
Keypad customKeypad = Keypad(makeKeymap(hexaKeys), rowPins, colPins, ROWS, COLS);

// HELPER: LOGGING SYSTEM
void logStatus(String msg) {
  Serial.println("[LOG] " + msg); 
  // Pastikan Queue sudah ada sebelum kirim!
  if (logQueue != NULL) {
    if (xQueueSend(logQueue, &msg, 0) != pdTRUE) {
      Serial.println("Error: Queue Full");
    }
  }
}

// HELPER: BEEP
void beep(int duration, int count) {
  for (int i = 0; i < count; i++) {
    #ifdef ESP32
      tone(BUZZER_PIN, 1000, duration); 
    #else
      digitalWrite(BUZZER_PIN, HIGH);
    #endif
    delay(duration);
    #ifdef ESP32
      noTone(BUZZER_PIN);
    #else
      digitalWrite(BUZZER_PIN, LOW);
    #endif
    delay(50);
  }
}

// HELPER: UPDATE LCD
void updateLCD(String line1, String line2) {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(line1);
  lcd.setCursor(0, 1); lcd.print(line2);
}

// FUNGSI TIDUR (MODUL 7)
void goToSleep(String reason) {
  logStatus("Going to Sleep. Reason: " + reason);
  logStatus("Status Lock: " + String(isLocked ? "LOCKED" : "OPEN"));
  
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Device Asleep");
  lcd.setCursor(0, 1); lcd.print("Press Bell ->");
  
  if (!isLocked) {
     digitalWrite(LOCK_LED_PIN, LOW);
     isLocked = true;
  }

  Blynk.virtualWrite(V0, "--- SLEEPING (" + reason + ") ---");
  Blynk.run(); 
  delay(1000); 

  esp_sleep_enable_ext0_wakeup((gpio_num_t)BEL_BUTTON, 0); 
  esp_deep_sleep_start();
}

void inactivityCallback(TimerHandle_t xTimer) {
  goToSleep("Timeout (No Activity)");
}

// ==========================================
// TASKS
// ==========================================

// TASK 1: NETWORK (Fixed: Manual Connection & Timeout)
void TaskNetwork(void *pvParameters) {
  // 1. FORCE RESET WIFI (Penting untuk Wokwi/Deep Sleep)
  WiFi.disconnect(true);  // Putus koneksi lama & hapus config
  WiFi.mode(WIFI_STA);    // Set mode Station
  vTaskDelay(100 / portTICK_PERIOD_MS);
  
  // 2. KONEK WIFI MANUAL
  WiFi.begin(ssid, pass);
  Serial.print("[NET] Connecting to WiFi");
  
  int wifiTimeout = 0;
  while (WiFi.status() != WL_CONNECTED) {
    vTaskDelay(500 / portTICK_PERIOD_MS);
    Serial.print(".");
    wifiTimeout++;
    
    // Jika 15 detik gak konek-konek, Restart ESP!
    // Ini solusi anti-stuck paling ampuh.
    if (wifiTimeout > 30) { 
       Serial.println("\n[NET] WiFi Timeout! Force Restarting...");
       ESP.restart();
    }
  }
  Serial.println("\n[NET] WiFi Connected. IP: " + WiFi.localIP().toString());

  // 3. KONEK BLYNK MANUAL
  Blynk.config(BLYNK_AUTH_TOKEN);
  bool result = Blynk.connect(); // Coba konek ke server
  
  if (result) {
     Serial.println("[NET] Blynk Connected!");
  } else {
     Serial.println("[NET] Blynk Connection Failed (Check Token)");
  }
  
  // 4. SYNC DATA SETELAH KONEK
  Blynk.virtualWrite(V2, String(savedOTP)); 
  Blynk.virtualWrite(V1, !isLocked); 

  String logMsg;
  for (;;) {
    // Hanya jalankan Blynk jika terkoneksi
    if (WiFi.status() == WL_CONNECTED) {
       Blynk.run();
    } else {
       // Konek ulang kalau putus di tengah jalan
       Serial.println("[NET] WiFi Lost. Reconnecting...");
       WiFi.disconnect();
       WiFi.reconnect();
       vTaskDelay(5000 / portTICK_PERIOD_MS);
    }

    // Proses Log Queue
    if (xQueueReceive(logQueue, &logMsg, 0) == pdTRUE) {
      if (Blynk.connected()) {
        Blynk.virtualWrite(V0, logMsg); 
      }
      Serial.println("[LOG_OUT] " + logMsg); // Print juga ke Serial biar kebaca di Wokwi
    }
    
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

void TaskSensor(void *pvParameters) {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  for (;;) {
    digitalWrite(TRIG_PIN, LOW); delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);
    long duration = pulseIn(ECHO_PIN, HIGH);
    int distance = duration * 0.034 / 2;

    if (distance > 0 && distance < 30) {
       Blynk.virtualWrite(V6, "PACKET INSIDE");
    } else {
       Blynk.virtualWrite(V6, "EMPTY");
    }
    
    vTaskDelay(2000 / portTICK_PERIOD_MS); 
  }
}

void TaskSecurity(void *pvParameters) {
  String inputBuffer = "";
  
  if (isLocked) updateLCD("Enter Code:", "");
  else updateLCD("Status: OPEN", "Press LOCK Btn");
  
  for (;;) {
    // 1. CEK KEYPAD
    char key = customKeypad.getKey();
    if (key) {
      xTimerReset(inactivityTimer, 0); 
      beep(50, 1);
      
      if (key == '#') { // ENTER
        if (String(savedOTP).equals(inputBuffer)) {
          logStatus("Auth Success. Opening Door.");
          
          updateLCD("ACCESS GRANTED", "Door Open");
          beep(100, 2);
          
          digitalWrite(LOCK_LED_PIN, HIGH);
          isLocked = false;
          Blynk.virtualWrite(V1, 1); 
          
          vTaskDelay(2000 / portTICK_PERIOD_MS);
          updateLCD("Status: OPEN", "Press LOCK Btn");
          
        } else {
          logStatus("Auth Failed. Wrong OTP.");
          updateLCD("ACCESS DENIED", "Try Again");
          beep(500, 3);
          vTaskDelay(1500 / portTICK_PERIOD_MS);
          updateLCD("Enter Code:", ""); 
        }
        inputBuffer = ""; 
        
      } else if (key == '*') {
        inputBuffer = "";
        updateLCD("Enter Code:", "Cleared");
        vTaskDelay(500 / portTICK_PERIOD_MS);
        updateLCD("Enter Code:", "");
      } else {
        inputBuffer += key;
        lcd.setCursor(0, 1); lcd.print(inputBuffer); 
      }
    }

    // 2. CEK TOMBOL LOCK
    if (digitalRead(LOCK_BUTTON) == LOW) { 
       xTimerReset(inactivityTimer, 0); // Reset timer biar ga bentrok sama inactivity
       if (!isLocked) {
          logStatus("Courier pressed LOCK button.");
          
          updateLCD("Locking...", "Good Bye");
          beep(200, 1);
          
          digitalWrite(LOCK_LED_PIN, LOW);
          isLocked = true;
          Blynk.virtualWrite(V1, 0);
          
          delay(2000);
          goToSleep("Courier Locked Manually");
       } else {
          beep(50, 2); 
       }
       vTaskDelay(500 / portTICK_PERIOD_MS); 
    }
    
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

// BLYNK HANDLERS
BLYNK_WRITE(V3) { 
  if (param.asInt() == 1) {
    xTimerReset(inactivityTimer, 0);
    int randomNum = random(1000, 9999);
    String s = String(randomNum);
    s.toCharArray(savedOTP, 5); 
    Blynk.virtualWrite(V2, s);
    logStatus("New OTP Generated: " + s);
    updateLCD("New Code Set!", "");
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    updateLCD("Enter Code:", "");
  }
}

BLYNK_WRITE(V4) { // Input Manual OTP (Widget Text Input)
  String newPass = param.asStr(); // Ambil string dari Blynk
  
  // Validasi: Panjang harus 1-4 digit
  if (newPass.length() > 0 && newPass.length() <= 4) {
    xTimerReset(inactivityTimer, 0); // Reset timer tidur biar gak mati pas lagi setting
    
    // UPDATE VARIABEL RTC (savedOTP)
    // Ini langkah kuncinya: Memindahkan string input ke memori RTC
    newPass.toCharArray(savedOTP, 5); 
    
    // Sinkronisasi Display V2 agar berubah juga
    Blynk.virtualWrite(V2, newPass);
    
    logStatus("Manual OTP Set: " + newPass);
    
    // Info ke LCD (Opsional)
    updateLCD("New Code Set!", "");
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    updateLCD("Enter Code:", "");
    
  } else {
    logStatus("Error: OTP Max 4 Digits!");
  }
}

// V5: Slider Pengatur Waktu Tidur (Sleep Timeout)
BLYNK_WRITE(V5) {
  int newTimeSec = param.asInt(); // Ambil nilai detik dari Slider
  
  // Validasi minimal 10 detik agar tidak glitch
  if (newTimeSec < 10) newTimeSec = 10;

  // Ubah Periode Timer Inactivity secara Real-time
  // xTimerChangePeriod otomatis me-reset timer juga
  if (xTimerChangePeriod(inactivityTimer, pdMS_TO_TICKS(newTimeSec * 1000), 100) == pdPASS) {
    
    // LOGGING (DEBUGGING)
    logStatus("Sleep Timer Updated to: " + String(newTimeSec) + " sec");
    
    // Feedback ke LCD sebentar (Opsional, biar keren)
    updateLCD("Timeout Set:", String(newTimeSec) + "s");
    vTaskDelay(1000 / portTICK_PERIOD_MS); // Tahan 1 detik
    
    // Kembalikan tampilan LCD sesuai status kunci
    if (isLocked) updateLCD("Enter Code:", "");
    else updateLCD("Status: OPEN", "Press LOCK Btn");
    
  } else {
    logStatus("Error: Failed to update Timer!");
  }
}

BLYNK_WRITE(V1) { 
  xTimerReset(inactivityTimer, 0);
  int val = param.asInt();
  digitalWrite(LOCK_LED_PIN, val);
  isLocked = !val;
  logStatus(val ? "Owner Opened Remote" : "Owner Locked Remote");
}

/* ==========================================
   SETUP UTAMA (YANG DIPERBAIKI)
   ========================================== */
void setup() {
  Serial.begin(115200);

  // 1. BUAT OBJEK RTOS DULUAN! (CRITICAL FIX)
  xMutexOTP = xSemaphoreCreateMutex();
  logQueue = xQueueCreate(10, sizeof(String)); // Queue harus jadi sebelum dipanggil logStatus
  
  // Timer Inactivity
  inactivityTimer = xTimerCreate("SleepTmr", pdMS_TO_TICKS(60000), pdFALSE, (void*)0, inactivityCallback);
  xTimerStart(inactivityTimer, 0);

  // 2. Init Hardware
  lcd.init();
  lcd.backlight();
  pinMode(LOCK_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BEL_BUTTON, INPUT_PULLUP);
  pinMode(LOCK_BUTTON, INPUT_PULLUP);
  
  digitalWrite(LOCK_LED_PIN, !isLocked); 

  // 3. Cek Penyebab Bangun & Logging
  esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
  if (wakeup_reason == ESP_SLEEP_WAKEUP_EXT0) {
    delay(50); // Anti-noise
    if (digitalRead(BEL_BUTTON) == HIGH) {
       Serial.println("False Wakeup. Sleep.");
       esp_sleep_enable_ext0_wakeup((gpio_num_t)BEL_BUTTON, 0); 
       esp_deep_sleep_start();
    }
    logStatus("System AWAKE (Reason: Bell Button)");
    lcd.setCursor(0, 0); lcd.print("Welcome Courier");
  } else {
    logStatus("System BOOT (Reason: Power On)");
    lcd.setCursor(0, 0); lcd.print("Booting...");
  }
  bootCount++;

  // 4. Jalankan Task
  xTaskCreatePinnedToCore(TaskNetwork, "NetTask", 8192, NULL, 1, &TaskNetworkHandle, 1);
  xTaskCreatePinnedToCore(TaskSecurity, "SecTask", 4096, NULL, 2, &TaskSecurityHandle, 1);
  xTaskCreatePinnedToCore(TaskSensor, "SensTask", 4096, NULL, 1, &TaskSensorHandle, 0);
}

void loop() {}