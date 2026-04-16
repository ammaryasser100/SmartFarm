/* ---------------------------------------------------
   Smart Irrigation System - Main Controller
   --------------------------------------------------- */
#define BLYNK_TEMPLATE_ID "TMPL2mVqeNEgj"
#define BLYNK_TEMPLATE_NAME "Smart Farm"
#define BLYNK_AUTH_TOKEN "X4Q6cl_byP4OmVmIBtIeU8ntSkUeZWuh"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h> 
#include <Wire.h>
#include <LiquidCrystal_I2C.h> 
#include <FirebaseESP32.h> 

char networkSSID[] = "3mmar";
char networkPASS[] = "Ammarafnan100"; 

#define DB_URL "smart-farm-3531a-default-rtdb.firebaseio.com" 
#define DB_SECRET "2567AhWpXU9qNsP5YScqMUDY6IpVT6l8nUmUo3XQ" 

FirebaseData fbDataObj;
FirebaseAuth fbAuthObj;
FirebaseConfig fbConfigObj;

LiquidCrystal_I2C display(0x27, 16, 2);

#define SENSOR_SOIL  34
#define SENSOR_LIGHT 35
#define RELAY_PUMP   26
#define SENSOR_DHT   4 
#define DHT_MODEL    DHT11 

DHT dhtSensor(SENSOR_DHT, DHT_MODEL);
BlynkTimer mainTimer;

const int VAL_DRY_AIR    = 4095;
const int VAL_PURE_WATER = 1150;
const int THRESHOLD_DRY  = 40;
const int THRESHOLD_WET  = 75;
const float LIMIT_TEMP   = 30.0; 
const int LIMIT_LIGHT    = 40;  

bool automaticState = false;   
bool manualOverride = false; 

volatile int   soilMoistureLevel  = 0;
volatile int   lightIntensityLevel = 0;
volatile float currentTemp        = 0.0;
volatile float currentHum         = 0.0;
volatile bool  isPumpRunning      = false;

// --- AI Variable ---
String aiCommand = "OFF";

// دالة قراءة قرار الـ AI من Firebase كل ثانية
void getAIDecision() {
  if (Firebase.ready()) {
    if (Firebase.getString(fbDataObj, "/AI_Command/pump")) {
      aiCommand = fbDataObj.stringData();
    }
  }
}

int getAverageSensorData(int targetPin) {
  long accumulatedSum = 0;
  for(byte x = 0; x < 10; x++) { 
    accumulatedSum += analogRead(targetPin); 
    delay(2); 
  }
  return accumulatedSum / 10;
}

void refreshDisplayData() {
  display.clear();
  display.setCursor(0, 0);
  display.print("T:"); display.print((int)currentTemp);
  display.print(" H:"); display.print((int)currentHum);
  display.print(" L:"); display.print(lightIntensityLevel);
  display.setCursor(0, 1);
  display.print("S:"); display.print(soilMoistureLevel); display.print("% ");
  display.print("P:"); 
  if(isPumpRunning) {
    display.print(aiCommand == "ON" && !manualOverride ? "AI " : "ON ");
  } else {
    display.print("OFF");
  }
  display.print(automaticState ? "[A]" : "[M]");
}

void processIrrigation() {
  int rawS = getAverageSensorData(SENSOR_SOIL); 
  soilMoistureLevel = constrain(map(rawS, VAL_DRY_AIR, VAL_PURE_WATER, 0, 100), 0, 100);
  
  int rawL = getAverageSensorData(SENSOR_LIGHT);
  lightIntensityLevel = constrain(map(rawL, 0, 4095, 0, 100), 0, 100);

  float humidityRead = dhtSensor.readHumidity();
  float tempRead     = dhtSensor.readTemperature();
  if (!isnan(humidityRead) && !isnan(tempRead)) {
    currentHum  = humidityRead; 
    currentTemp = tempRead;
  }

  // قراءة قرار الـ AI كل ثانية
  getAIDecision();

  Blynk.virtualWrite(V2, soilMoistureLevel);
  Blynk.virtualWrite(V3, lightIntensityLevel); 
  Blynk.virtualWrite(V4, currentTemp); 
  Blynk.virtualWrite(V5, currentHum); 

  // منطق التشغيل
  if (manualOverride) {
    digitalWrite(RELAY_PUMP, LOW);   // يدوي = أولوية قصوى
  } 
  else if (aiCommand == "ON") {
    digitalWrite(RELAY_PUMP, LOW);   // AI قرر يشغل
  }
  else if (!automaticState) {
    digitalWrite(RELAY_PUMP, HIGH);  // إيقاف يدوي
  } 
  else {
    // fallback المنطق العادي
    bool soilNeedsWater = (soilMoistureLevel < THRESHOLD_DRY);     
    bool soilIsFlooded  = (soilMoistureLevel > THRESHOLD_WET);     
    bool tooHot         = (currentTemp > LIMIT_TEMP);     
    bool tooBright      = (lightIntensityLevel >= LIMIT_LIGHT);

    if (tooHot || tooBright || soilIsFlooded) {
      digitalWrite(RELAY_PUMP, HIGH);
    } else if (soilNeedsWater) {
      digitalWrite(RELAY_PUMP, LOW);
    } else {
      digitalWrite(RELAY_PUMP, HIGH);
    }
  }

  isPumpRunning = (digitalRead(RELAY_PUMP) == LOW);
  refreshDisplayData();
}

void cloudSyncTask(void * pvParameters) {
  while(true) { 
    vTaskDelay(30000 / portTICK_PERIOD_MS);
    if (Firebase.ready()) {
      String pumpStatusLabel = isPumpRunning ? "ON" : "OFF";
      FirebaseJson payload;
      payload.set("soil",  soilMoistureLevel);
      payload.set("light", lightIntensityLevel);
      payload.set("temp",  currentTemp);
      payload.set("hum",   currentHum);
      payload.set("pump",  pumpStatusLabel);
      payload.set("timestamp/.sv", "timestamp");
      Firebase.pushJSON(fbDataObj, "/SensorReadings", payload);
    }
  }
}

BLYNK_CONNECTED() {
  Blynk.syncVirtual(V0); 
  Blynk.syncVirtual(V1); 
}

void setup() {
  Serial.begin(115200); 
  delay(1000); 
  pinMode(RELAY_PUMP, OUTPUT);
  digitalWrite(RELAY_PUMP, HIGH); 
  dhtSensor.begin(); 
  Wire.begin();
  display.init();                    
  display.backlight();                 
  display.setCursor(0, 0);             
  display.print("System Booting..");   
  Blynk.begin(BLYNK_AUTH_TOKEN, networkSSID, networkPASS);
  fbConfigObj.host = DB_URL;
  fbConfigObj.signer.tokens.legacy_token = DB_SECRET;
  Firebase.begin(&fbConfigObj, &fbAuthObj);
  Firebase.reconnectWiFi(true);
  mainTimer.setInterval(1000L, processIrrigation); 
  xTaskCreatePinnedToCore(cloudSyncTask, "FirebaseThread", 10000, NULL, 1, NULL, 0);
}

void loop() {
  Blynk.run(); 
  mainTimer.run();
}

BLYNK_WRITE(V0) { 
  automaticState = param.asInt(); 
  processIrrigation(); 
}

BLYNK_WRITE(V1) { 
  manualOverride = param.asInt(); 
  processIrrigation(); 
}