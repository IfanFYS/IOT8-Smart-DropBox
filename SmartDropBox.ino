/* ==========================================
   SMART DROP-BOX - SECURE PACKAGE RECEIVER
   By: Group 8 IoT Practicum 2025
   
   Sistem keamanan paket berbasis ESP32 dengan
   fitur Deep Sleep, FreeRTOS multitasking,
   dan monitoring real-time via Blynk.
   ========================================== */

#define BLYNK_PRINT Serial
#define BLYNK_TEMPLATE_ID "TMPL6Ls61aqF5"
#define BLYNK_TEMPLATE_NAME "PA IOT Smart DropBox"
#define BLYNK_AUTH_TOKEN "3MmbpwLaLNSVdvk_ZWh8hdNWxqQnWIOC"

#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <Keypad.h>
#include <LiquidCrystal_I2C.h> 

// Kredensial WiFi (Rangkaian Asli - Ganti dengan WiFi Anda)
char ssid[] = "Ifan S23+"; 
char pass[] = "12345678";            

/* ==========================================
   KONFIGURASI HARDWARE
   ========================================== */

// Pin untuk Aktuator & Sensor
#define SOLENOID_PIN 4   // Relay Module untuk Solenoid Lock 12V
#define TRIG_PIN     5   // Ultrasonic Trigger
#define ECHO_PIN     18  // Ultrasonic Echo
#define BUZZER_PIN   19  // Feedback Audio

// Pin untuk Input Tombol
#define BEL_BUTTON   23  // Tombol Bell (Wakeup dari Deep Sleep)
#define LOCK_BUTTON  2   // Tombol Manual Lock oleh Kurir

// LCD Display I2C
LiquidCrystal_I2C lcd(0x27, 16, 2);

/* ==========================================
   RTC MEMORY VARIABLES
   Variabel ini tetap ada meskipun ESP32
   masuk Deep Sleep (hemat daya maksimal)
   ========================================== */
RTC_DATA_ATTR int bootCount = 0;           // Counter jumlah boot
RTC_DATA_ATTR bool isLocked = true;        // Status kunci saat ini
RTC_DATA_ATTR char savedOTP[5] = "1234";   // Password OTP (default 1234)

/* ==========================================
   FREERTOS OBJECTS
   ========================================== */
TaskHandle_t TaskNetworkHandle;   // Handle untuk task networking
TaskHandle_t TaskSecurityHandle;  // Handle untuk task security logic
TaskHandle_t TaskSensorHandle;    // Handle untuk task sensor monitoring

SemaphoreHandle_t xMutexOTP;      // Mutex untuk protect shared OTP variable
QueueHandle_t logQueue;           // Queue untuk sistem logging ke Blynk
TimerHandle_t inactivityTimer;    // Software timer untuk auto-sleep

/* ==========================================
   KEYPAD 4x4 CONFIGURATION
   ========================================== */
const byte ROWS = 4; 
const byte COLS = 4; 
char hexaKeys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {32, 33, 25, 26}; 
byte colPins[COLS] = {27, 14, 12, 13}; 
Keypad customKeypad = Keypad(makeKeymap(hexaKeys), rowPins, colPins, ROWS, COLS);

/* ==========================================
   HELPER FUNCTIONS
   ========================================== */

// Fungsi untuk mengirim log ke Serial Monitor dan Blynk Terminal
// Menggunakan Queue untuk thread-safe communication antar task
void logStatus(String msg) {
  Serial.println("[LOG] " + msg); 
  
  if (logQueue != NULL) {
    if (xQueueSend(logQueue, &msg, 0) != pdTRUE) {
      Serial.println("Error: Queue Full");
    }
  }
}

// Fungsi untuk memberikan feedback audio via buzzer
// Parameter: durasi (ms) dan jumlah beep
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

// Fungsi untuk update tampilan LCD 16x2
// Otomatis clear display dan set posisi cursor
void updateLCD(String line1, String line2) {
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print(line1);
  lcd.setCursor(0, 1); lcd.print(line2);
}

/* ==========================================
   POWER MANAGEMENT - DEEP SLEEP FUNCTION
   
   Mengaktifkan Deep Sleep mode untuk hemat daya.
   Sistem hanya bisa bangun melalui GPIO interrupt
   dari tombol Bell (ext0 wakeup).
   Variabel RTC tetap tersimpan saat sleep.
   ========================================== */
void goToSleep(String reason) {
  logStatus("Going to Sleep. Reason: " + reason);
  logStatus("Status Lock: " + String(isLocked ? "LOCKED" : "OPEN"));
  
  // Tampilkan pesan sleep di LCD
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("Device Asleep");
  lcd.setCursor(0, 1); lcd.print("Press Bell ->");
  
  // Pastikan pintu terkunci sebelum tidur (keamanan)
  if (!isLocked) {
     digitalWrite(SOLENOID_PIN, HIGH); // HIGH = Lock (relay NC)
     isLocked = true;
  }

  // Kirim notifikasi terakhir ke Blynk
  Blynk.virtualWrite(V0, "--- SLEEPING (" + reason + ") ---");
  Blynk.run(); 
  delay(1000); 

  // Konfigurasi wakeup source: GPIO23 (BEL_BUTTON) dengan level LOW
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BEL_BUTTON, 0); 
  esp_deep_sleep_start();
}

// Callback function untuk Software Timer (inactivity timeout)
// Dipanggil otomatis saat timer habis
void inactivityCallback(TimerHandle_t xTimer) {
  goToSleep("Timeout (No Activity)");
}

/* ==========================================
   FREERTOS TASKS
   ========================================== */

/* ------------------------------------------
   TASK 1: NETWORK MANAGEMENT (Core 1)
   
   Tanggung jawab:
   - Mengelola koneksi WiFi dengan auto-reconnect
   - Maintain koneksi ke Blynk Cloud
   - Memproses Queue log dan mengirim ke Blynk Terminal
   - Sinkronisasi data antar device dan cloud
   
   Priority: 1 (Normal)
   Stack: 8KB
   ------------------------------------------ */
void TaskNetwork(void *pvParameters) {
  // Step 1: Reset WiFi untuk menghindari stuck connection
  // (Penting untuk recovery dari Deep Sleep)
  WiFi.disconnect(true);
  WiFi.mode(WIFI_STA);
  vTaskDelay(100 / portTICK_PERIOD_MS);
  
  // Step 2: Koneksi WiFi dengan timeout protection
  WiFi.begin(ssid, pass);
  Serial.print("[NET] Connecting to WiFi");
  
  int wifiTimeout = 0;
  while (WiFi.status() != WL_CONNECTED) {
    vTaskDelay(500 / portTICK_PERIOD_MS);
    Serial.print(".");
    wifiTimeout++;
    
    // Auto-restart jika WiFi tidak konek dalam 15 detik
    // Mencegah sistem hang di tahap koneksi
    if (wifiTimeout > 30) { 
       Serial.println("\n[NET] WiFi Timeout! Force Restarting...");
       ESP.restart();
    }
  }
  Serial.println("\n[NET] WiFi Connected. IP: " + WiFi.localIP().toString());

  // Step 3: Koneksi ke Blynk Server
  Blynk.config(BLYNK_AUTH_TOKEN);
  bool result = Blynk.connect();
  
  if (result) {
     Serial.println("[NET] Blynk Connected!");
  } else {
     Serial.println("[NET] Blynk Connection Failed (Check Token)");
  }
  
  // Step 4: Sinkronisasi state awal ke Blynk Dashboard
  Blynk.virtualWrite(V2, String(savedOTP)); 
  Blynk.virtualWrite(V1, !isLocked); 

  // Main loop: Polling Blynk & memproses log queue
  String logMsg;
  for (;;) {
    // Maintain Blynk connection
    if (WiFi.status() == WL_CONNECTED) {
       Blynk.run();
    } else {
       // Auto-reconnect jika WiFi terputus
       Serial.println("[NET] WiFi Lost. Reconnecting...");
       WiFi.disconnect();
       WiFi.reconnect();
       vTaskDelay(5000 / portTICK_PERIOD_MS);
    }

    // Kirim log dari queue ke Blynk Terminal (V0)
    if (xQueueReceive(logQueue, &logMsg, 0) == pdTRUE) {
      if (Blynk.connected()) {
        Blynk.virtualWrite(V0, logMsg); 
      }
      Serial.println("[LOG_OUT] " + logMsg);
    }
    
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

/* ------------------------------------------
   TASK 2: SENSOR MONITORING (Core 0)
   
   Tanggung jawab:
   - Membaca sensor ultrasonik HC-SR04
   - Mendeteksi keberadaan paket dalam box
   - Update status ke Blynk Virtual Pin V6
   
   Priority: 1 (Normal)
   Stack: 4KB
   Core: 0 (untuk load balancing)
   ------------------------------------------ */
void TaskSensor(void *pvParameters) {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  for (;;) {
    // Kirim pulse trigger ke sensor
    digitalWrite(TRIG_PIN, LOW); 
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH); 
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);
    
    // Baca echo duration dan hitung jarak
    long duration = pulseIn(ECHO_PIN, HIGH);
    int distance = duration * 0.034 / 2; // cm

    // Logika deteksi paket (jarak < 30cm = ada paket)
    if (distance > 0 && distance < 30) {
       Blynk.virtualWrite(V6, "PACKET INSIDE");
    } else {
       Blynk.virtualWrite(V6, "EMPTY");
    }
    
    vTaskDelay(2000 / portTICK_PERIOD_MS); 
  }
}

/* ------------------------------------------
   TASK 3: SECURITY & USER INTERFACE (Core 1)
   
   Tanggung jawab:
   - Scan input dari keypad 4x4
   - Validasi OTP yang dimasukkan kurir
   - Kontrol solenoid lock & feedback (LCD, buzzer)
   - Deteksi tombol manual lock
   - Reset inactivity timer saat ada aktivitas
   
   Priority: 2 (High - Critical untuk keamanan)
   Stack: 4KB
   ------------------------------------------ */
void TaskSecurity(void *pvParameters) {
  String inputBuffer = "";
  
  // Set tampilan awal sesuai status kunci
  if (isLocked) updateLCD("Enter Code:", "");
  else updateLCD("Status: OPEN", "Press LOCK Btn");
  
  for (;;) {
    /* --- Bagian 1: Scan Keypad --- */
    char key = customKeypad.getKey();
    
    if (key) {
      xTimerReset(inactivityTimer, 0); // Reset timer tidur
      beep(50, 1); // Feedback suara
      
      // Tombol '#' = ENTER (submit OTP)
      if (key == '#') {
        // Validasi OTP dengan savedOTP di RTC Memory
        if (String(savedOTP).equals(inputBuffer)) {
          logStatus("Auth Success. Opening Door.");
          
          updateLCD("ACCESS GRANTED", "Door Open");
          beep(100, 2);
          
          // Buka kunci solenoid
          digitalWrite(SOLENOID_PIN, LOW); // LOW = Unlock (energize relay)
          isLocked = false;
          Blynk.virtualWrite(V1, 1); 
          
          vTaskDelay(2000 / portTICK_PERIOD_MS);
          updateLCD("Status: OPEN", "Press LOCK Btn");
          
        } else {
          // OTP salah
          logStatus("Auth Failed. Wrong OTP.");
          updateLCD("ACCESS DENIED", "Try Again");
          beep(500, 3);
          vTaskDelay(1500 / portTICK_PERIOD_MS);
          updateLCD("Enter Code:", ""); 
        }
        inputBuffer = ""; // Clear buffer
        
      } 
      // Tombol '*' = CLEAR (hapus input)
      else if (key == '*') {
        inputBuffer = "";
        updateLCD("Enter Code:", "Cleared");
        vTaskDelay(500 / portTICK_PERIOD_MS);
        updateLCD("Enter Code:", "");
      } 
      // Tombol angka/huruf = input karakter
      else {
        inputBuffer += key;
        lcd.setCursor(0, 1); 
        lcd.print(inputBuffer); 
      }
    }

    /* --- Bagian 2: Deteksi Tombol Manual Lock --- */
    if (digitalRead(LOCK_BUTTON) == LOW) { 
       xTimerReset(inactivityTimer, 0); // Reset timer
       
       // Hanya bisa lock jika sedang terbuka
       if (!isLocked) {
          logStatus("Courier pressed LOCK button.");
          
          updateLCD("Locking...", "Good Bye");
          beep(200, 1);
          
          // Kunci pintu solenoid
          digitalWrite(SOLENOID_PIN, HIGH); // HIGH = Lock (de-energize relay)
          isLocked = true;
          Blynk.virtualWrite(V1, 0);
          
          delay(2000);
          goToSleep("Courier Locked Manually"); // Langsung sleep
       } else {
          beep(50, 2); // Beep error jika sudah terkunci
       }
       vTaskDelay(500 / portTICK_PERIOD_MS); // Debounce
    }
    
    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}

/* ==========================================
   BLYNK EVENT HANDLERS
   Fungsi-fungsi yang dipanggil otomatis saat
   ada perubahan dari Blynk Dashboard
   ========================================== */

// V3: Button "Generate OTP" (Random 4-digit)
BLYNK_WRITE(V3) { 
  if (param.asInt() == 1) {
    xTimerReset(inactivityTimer, 0);
    
    // Generate random OTP 1000-9999
    int randomNum = random(1000, 9999);
    String s = String(randomNum);
    s.toCharArray(savedOTP, 5); // Simpan ke RTC Memory
    
    // Update display di Blynk
    Blynk.virtualWrite(V2, s);
    logStatus("New OTP Generated: " + s);
    
    // Feedback ke LCD
    updateLCD("New Code Set!", "");
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    updateLCD("Enter Code:", "");
  }
}

// V4: Text Input "Manual OTP Entry"
BLYNK_WRITE(V4) {
  String newPass = param.asStr();
  
  // Validasi panjang OTP (max 4 digit)
  if (newPass.length() > 0 && newPass.length() <= 4) {
    xTimerReset(inactivityTimer, 0);
    
    // Simpan OTP baru ke RTC Memory
    newPass.toCharArray(savedOTP, 5); 
    
    // Update Virtual Pin V2 (Current OTP Display)
    Blynk.virtualWrite(V2, newPass);
    logStatus("Manual OTP Set: " + newPass);
    
    // Feedback ke LCD
    updateLCD("New Code Set!", "");
    vTaskDelay(2000 / portTICK_PERIOD_MS);
    updateLCD("Enter Code:", "");
    
  } else {
    logStatus("Error: OTP Max 4 Digits!");
  }
}

// V5: Slider "Sleep Timeout Setting" (10-120 detik)
BLYNK_WRITE(V5) {
  int newTimeSec = param.asInt();
  
  // Validasi minimal 10 detik
  if (newTimeSec < 10) newTimeSec = 10;

  // Update periode timer secara real-time
  if (xTimerChangePeriod(inactivityTimer, pdMS_TO_TICKS(newTimeSec * 1000), 100) == pdPASS) {
    logStatus("Sleep Timer Updated to: " + String(newTimeSec) + " sec");
    
    // Feedback visual di LCD
    updateLCD("Timeout Set:", String(newTimeSec) + "s");
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    
    // Kembalikan tampilan sesuai status
    if (isLocked) updateLCD("Enter Code:", "");
    else updateLCD("Status: OPEN", "Press LOCK Btn");
    
  } else {
    logStatus("Error: Failed to update Timer!");
  }
}

// V1: Switch "Remote Lock Control"
BLYNK_WRITE(V1) { 
  xTimerReset(inactivityTimer, 0);
  
  int val = param.asInt(); // 1=Open, 0=Lock
  // Logika terbalik: LOW=unlock, HIGH=lock
  digitalWrite(SOLENOID_PIN, !val);
  isLocked = !val;
  
  logStatus(val ? "Owner Opened Remote" : "Owner Locked Remote");
}

/* ==========================================
   SETUP FUNCTION (Dijalankan sekali saat boot)
   
   Flow:
   1. Inisialisasi objek FreeRTOS (Queue, Mutex, Timer)
   2. Setup hardware (LCD, GPIO, Buzzer)
   3. Deteksi penyebab wakeup (Power On / Deep Sleep)
   4. Spawn FreeRTOS tasks ke dual-core ESP32
   ========================================== */
void setup() {
  Serial.begin(115200);

  /* --- Step 1: Buat Objek RTOS --- */
  // PENTING: Buat dulu sebelum digunakan oleh task!
  xMutexOTP = xSemaphoreCreateMutex();
  logQueue = xQueueCreate(10, sizeof(String));
  
  // Software timer untuk auto-sleep (default 60 detik)
  inactivityTimer = xTimerCreate(
    "SleepTmr", 
    pdMS_TO_TICKS(60000),  // 60 detik
    pdFALSE,               // One-shot (tidak repeat)
    (void*)0, 
    inactivityCallback
  );
  xTimerStart(inactivityTimer, 0);

  /* --- Step 2: Inisialisasi Hardware --- */
  lcd.init();
  lcd.backlight();
  
  pinMode(SOLENOID_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BEL_BUTTON, INPUT_PULLUP);
  pinMode(LOCK_BUTTON, INPUT_PULLUP);
  
  // Set state solenoid sesuai RTC Memory
  // HIGH = Locked, LOW = Unlocked (relay logic)
  digitalWrite(SOLENOID_PIN, isLocked ? HIGH : LOW); 

  /* --- Step 3: Deteksi Penyebab Wakeup --- */
  esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
  
  if (wakeup_reason == ESP_SLEEP_WAKEUP_EXT0) {
    // Bangun dari Deep Sleep karena tombol Bell
    delay(50); // Debounce anti-noise
    
    // Validasi apakah tombol masih ditekan (cegah false wakeup)
    if (digitalRead(BEL_BUTTON) == HIGH) {
       Serial.println("False Wakeup. Sleep Again.");
       esp_sleep_enable_ext0_wakeup((gpio_num_t)BEL_BUTTON, 0); 
       esp_deep_sleep_start();
    }
    
    logStatus("System AWAKE (Reason: Bell Button)");
    lcd.setCursor(0, 0); 
    lcd.print("Welcome Courier");
    
  } else {
    // Boot pertama kali (Power On atau Reset)
    logStatus("System BOOT (Reason: Power On)");
    lcd.setCursor(0, 0); 
    lcd.print("Booting...");
  }
  
  bootCount++;

  /* --- Step 4: Spawn FreeRTOS Tasks --- */
  // TaskNetwork: Core 1, Priority 1, Stack 8KB
  xTaskCreatePinnedToCore(
    TaskNetwork, 
    "NetTask", 
    8192, 
    NULL, 
    1, 
    &TaskNetworkHandle, 
    1
  );
  
  // TaskSecurity: Core 1, Priority 2 (High), Stack 4KB
  xTaskCreatePinnedToCore(
    TaskSecurity, 
    "SecTask", 
    4096, 
    NULL, 
    2, 
    &TaskSecurityHandle, 
    1
  );
  
  // TaskSensor: Core 0, Priority 1, Stack 4KB
  // Berjalan di core terpisah untuk load balancing
  xTaskCreatePinnedToCore(
    TaskSensor, 
    "SensTask", 
    4096, 
    NULL, 
    1, 
    &TaskSensorHandle, 
    0
  );
}

// Loop function (tidak digunakan karena FreeRTOS)
void loop() {}