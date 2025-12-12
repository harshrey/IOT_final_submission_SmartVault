#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <MFRC522.h>
#include <SPI.h>
#include <Keypad.h>

// ================= PIN DEFINITIONS =================
#define TRIG_PIN    2    
#define ECHO_PIN    39   
#define SERVO_PIN   21   
#define SS_PIN      5    
#define RST_PIN     22   

// ================= SERVO CALIBRATION =================
const int OPEN_ANGLE = 110;     // Fixed Angle: Door Open
const int LOCKED_ANGLE = 10;  // Fixed Angle: Door Locked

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
bool isOccupied = false;       // FALSE = Empty, TRUE = Full
String validPickupCode = "";   
String flatNumber = "";        
String inputCode = "";         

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
  String code = "";
  for(int i=0; i<4; i++) code += String(random(0, 10));
  return code;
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

// ================= SETUP =================
void setup() {
  Serial.begin(9600);
  Serial.println("System Booting...");

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  
  lockerServo.attach(SERVO_PIN);
  lockDoor(); 

  Wire.begin(4, 15);
  lcd.init();
  lcd.backlight();

  SPI.begin();
  rfid.PCD_Init();

  lcd.setCursor(0,0);
  lcd.print("System Ready");
  delay(2000);
  lcd.clear();
}

// ================= MAIN LOOP =================
void loop() {
  
  // -------------------------------------------------
  // 1. UPDATE DISPLAY (Unified Default Screen)
  // -------------------------------------------------
  if (inputCode.length() == 0) {
    lcd.setCursor(0,0);
    lcd.print("Welcome!        "); 
    lcd.setCursor(0,1);
    lcd.print("Scan / Type Code");
  }

  // -------------------------------------------------
  // 2. CHECK KEYPAD (User / Pickup Logic)
  // -------------------------------------------------
  char key = keypad.getKey();
  
  if (key) {
    if (key == '*' || key == '#') { 
      inputCode = ""; 
      lcd.clear(); 
    }
    else {
      // === USER STARTED TYPING ===
      
      // CASE 1: LOCKER IS EMPTY (Error)
      if (!isOccupied) {
        inputCode = ""; 
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("No Package Here!");
        lcd.setCursor(0,1);
        lcd.print("Locker Empty");
        delay(5000); 
        lcd.clear();
      }
      // CASE 2: LOCKER IS FULL (Valid Entry)
      else {
        inputCode += key;
        
        lcd.setCursor(0,0);
        lcd.print("Enter Code:     ");
        lcd.setCursor(0,1);
        lcd.print(inputCode + "            ");

        // Check if 4 digits entered
        if(inputCode.length() == 4) {
          if(inputCode == validPickupCode) {
            // --- MATCH: OPEN LOCKER ---
            Serial.println("[PICKUP] Code Verified.");
            lcd.clear();
            lcd.setCursor(0,0);
            lcd.print("Hi Flat " + flatNumber);
            lcd.setCursor(0,1);
            lcd.print("Take Item...");
            
            unlockDoor(); 
            
            // Wait 7 seconds before checking sensors
            delay(7000); 
            
            // Wait for item removal (Max 30s timeout)
            long startTime = millis();
            while(getDistanceCM() < 30 && (millis() - startTime < 30000)) {
               delay(500);
            }
            
            lcd.clear();
            lcd.print("Closing...");
            delay(2000); 
            lockDoor();

            // --- RESET STATE TO EMPTY ---
            isOccupied = false;
            validPickupCode = "";
            flatNumber = "";
            inputCode = "";
            lcd.clear();
            
          } else {
            // --- WRONG CODE ---
            Serial.println("[PICKUP] Wrong Code.");
            lcd.clear();
            lcd.setCursor(0,0);
            lcd.print("Wrong Code!");
            delay(2000);
            inputCode = "";
            lcd.clear();
          }
        }
      }
    }
  }

  // -------------------------------------------------
  // 3. CHECK RFID (Delivery Logic)
  // -------------------------------------------------
  if (inputCode.length() == 0 && rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
    
    // CASE 1: LOCKER IS FULL (Error)
    if (isOccupied) {
      Serial.println("[RFID] Denied. Locker Full.");
      lcd.clear();
      lcd.setCursor(0,0);
      lcd.print("Lockers Full!");
      lcd.setCursor(0,1);
      lcd.print("Pickup First");
      delay(3000);
      lcd.clear();
    } 
    // CASE 2: LOCKER IS EMPTY (Valid Delivery)
    else {
      Serial.println("[RFID] Delivery Started.");
      
      // A. Get Flat Number
      flatNumber = getFlatInput();
      
      // B. Generate Code
      validPickupCode = generateCode(); 
      
      // C. Open Door
      unlockDoor(); 
      
      lcd.clear();
      lcd.setCursor(0,0);
      lcd.print("Place Item...");
      
      // D. Proximity Detection Loop (Max 15s)
      long waitStart = millis();
      bool itemDetected = false;

      while(millis() - waitStart < 15000) {
        long d = getDistanceCM();
        
        lcd.setCursor(0,1);
        lcd.print("Time: ");
        lcd.print((15000 - (millis() - waitStart))/1000);
        lcd.print("s   ");

        // CHANGED back to 10cm because 3cm is too close for reliable sensing
        if(d < 5 && d > 0) {
          itemDetected = true;
          break; 
        }
        delay(200);
      }

      if(itemDetected) {
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Waiting...");
        delay(5000); // 5 sec buffer
      } else {
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Timeout!");
        delay(2000);
      }

      // E. Lock and Verify
      lockDoor();
      lcd.clear();
      lcd.setCursor(0,0);
      lcd.print("Verifying...");
      delay(2000); 

      long finalDist = getDistanceCM();
      
      if (finalDist < 20 && finalDist > 0) {
        // --- DELIVERY SUCCESS ---
        isOccupied = true;
        
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Flat: " + flatNumber);
        lcd.setCursor(0,1);
        lcd.print("Code: " + validPickupCode);
        Serial.println("Code: " + validPickupCode);
        
        // F. Show Code for 5 seconds
        delay(5000); 
        
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Delivery Done.");
        delay(1000);
        lcd.clear();
        
      } else {
        // --- DELIVERY FAILED (Empty) ---
        isOccupied = false;
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("No Item!");
        lcd.setCursor(0,1);
        lcd.print("Unlocking...");
        delay(2000);
        unlockDoor(); 
      }
    }
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
  }
}