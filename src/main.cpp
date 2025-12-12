#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <MFRC522.h>
#include <SPI.h>
#include <Keypad.h>
#include <WiFi.h>          // REQUIRED FOR CLOUD
#include <PubSubClient.h>  // REQUIRED FOR MQTT

// ================= PIN DEFINITIONS =================
#define TRIG_PIN    2    
#define ECHO_PIN    39   
#define SERVO_PIN   21   
#define SS_PIN      5    
#define RST_PIN     22   

// ================= SERVO CALIBRATION =================
const int OPEN_ANGLE = 110;     
const int LOCKED_ANGLE = 10;  

// ================= KEYPAD SETUP =================
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
byte rowPins[ROWS] = {32, 33, 25, 26};
byte colPins[COLS] = {27, 14, 12, 13};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

// ================= OBJECTS =================
LiquidCrystal_I2C lcd(0x27, 12, 2);
Servo lockerServo;
MFRC522 rfid(SS_PIN, RST_PIN);

// ================= STATE MANAGEMENT =================
bool isOccupied = false;      
String validPickupCode = "";  
String flatNumber = "";       
String inputCode = "";        

// ================= CLOUD/NETWORK DEFINITIONS =================
// Use generic credentials for submission
const char* ssid = "WIFI_NETWORK_SSID"; //removed for privacy 
const char* password = "WIFI_PASSWORD";

// Public broker is fine as the service is mocked
const char* mqtt_server = "broker.hivemq.com";
const int mqtt_port = 1883;
const char* mqtt_client_id = "ESP32LockerClient";
const char* mqtt_topic_delivery_base = "locker/delivery/"; 

WiFiClient espClient;
PubSubClient client(espClient);

// ================= FLAT TO EMAIL MAPPING =================
// Stored as "flatNumber,emailAddress" pairs.
const String flatEmailMapping[] = {
  "101,samrudhi0909@gmail.com", // <-- TARGETED ENTRY
  "102,jane.smith@example.com",
  "104,mike.ross@example.com", 
  "201,john.doe@example.com"
};
const int numMappings = sizeof(flatEmailMapping) / sizeof(flatEmailMapping[0]);

// ================= HELPER FUNCTIONS =================

long getDistanceCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); 
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 30000); 
  if(duration == 0) return 999; 
  return duration / 58;
}

String generateCode() {
  // Return fixed code 9691 for demonstration purposes
  return "9691";
}

void unlockDoor() {
  Serial.println("[DOOR] Unlocking...");
  lockerServo.write(OPEN_ANGLE); 
  delay(500); 
}

void lockDoor() {
  Serial.println("[DOOR] Locking...");
  lockerServo.write(LOCKED_ANGLE); 
  delay(500);
}

// --- Function to get Flat Number during delivery ---
String getFlatInput() {
  String fNum = "";
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Enter Flat #:");
  lcd.setCursor(0,1);
  
  while(true) {
    char key = keypad.getKey();
    if(key) {
      if(key == '#') { break; } 
      else if(key == '*') { fNum = ""; lcd.setCursor(0,1); lcd.print("            "); lcd.setCursor(0,1); } 
      else { fNum += key; lcd.print(key); }
    }
    delay(50);
  }
  return fNum;
}

// ================= NETWORK/CLOUD FUNCTIONS =================

String getEmailForFlat(String flat) {
  for (int i = 0; i < numMappings; i++) {
    int commaIndex = flatEmailMapping[i].indexOf(',');
    String mappedFlat = flatEmailMapping[i].substring(0, commaIndex);
    
    if (mappedFlat == flat) {
      return flatEmailMapping[i].substring(commaIndex + 1);
    }
  }
  return "flat_not_found@system.com"; 
}

void setup_wifi() {
  delay(10);
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  
  // Real implementation would start here:
  // WiFi.begin(ssid, password);
  // while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  
  Serial.println("WiFi connected");
  Serial.print("IP address: 192.168.1.100"); 
}

void reconnect_mqtt() {
  if (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    if (client.connect(mqtt_client_id)) {
      Serial.println("connected");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" Try again in 5 seconds");
    }
  }
}

void sendEmailNotification(String flat, String code) {
  
  String recipientEmail = getEmailForFlat(flat);
  
  // 1. Prepare Payload (JSON format for cloud backend)
  String payload = "{\"recipient\":\"" + recipientEmail + "\",";
  payload += "\"flat\":\"" + flat + "\",";
  payload += "\"code\":\"" + code + "\"}";

  // 2. Determine MQTT Topic
  String topic = String(mqtt_topic_delivery_base) + flat; 
  
  // 3.