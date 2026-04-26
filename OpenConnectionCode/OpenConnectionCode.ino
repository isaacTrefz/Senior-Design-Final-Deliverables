#include "HX711.h"
#include <time.h>      
#include <sys/time.h>
#include "BluetoothSerial.h"
#include "Wire.h"            

// --- BLUETOOTH SETUP ---
BluetoothSerial SerialBT;
#define BT_DEVICE_NAME "ESP32_Multi_Scale"

// --- PIN CONFIGURATION ---
// SCALES
#define DOUT1 27 // Moved to avoid conflict with I2C SCL (22)
#define CLK1  23
#define DOUT2 18
#define CLK2  19

// ANALOG
#define ANALOG_PIN_1 32
#define ANALOG_PIN_2 33
#define ANALOG_PIN_3 34
#define ANALOG_PIN_4 35

// MPU-6050 (GY-521)
const int I2C_SDA = 21;
const int I2C_SCL = 22;
const int MPU_ADDR = 0x68;

// --- GLOBALS ---
HX711 scale1;
HX711 scale2;

char timeStringBuffer[32];
bool timeSynced = false;

// MPU Variables
int16_t accel_x, accel_y, accel_z;
int16_t gyro_x, gyro_y, gyro_z;

void setup() {
  Serial.begin(115200);
  
  // Initialize Bluetooth
  SerialBT.begin(BT_DEVICE_NAME);
  Serial.println("Bluetooth Started. Pair with: " BT_DEVICE_NAME);

  // --- WAIT FOR SYNC ---
  Serial.println("Waiting for Time Sync from Laptop...");
  while (!timeSynced) {
    if (SerialBT.available()) {
      String incoming = SerialBT.readStringUntil('\n');
      incoming.trim();
      if (incoming.startsWith("SYNC:")) {
        long timestamp = incoming.substring(5).toInt();
        struct timeval now = { .tv_sec = (time_t)timestamp, .tv_usec = 0 };
        settimeofday(&now, NULL);
        
        timeSynced = true;
        SerialBT.println("ACK_SYNC_MULTI");
        Serial.println("Time Synced!");
      }
    } else {
      SerialBT.println("WAITING_FOR_SYNC_MULTI");
      delay(500);
    }
  }

  // --- SENSOR SETUP ---
  
  // 1. Scales
  scale1.begin(DOUT1, CLK1);
  scale2.begin(DOUT2, CLK2);

  // 2. MPU-6050 Stability Setup
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(100000); // 100kHz is more stable for breadboards than 400kHz
  Wire.setTimeOut(50);    // Prevent the code from hanging if I2C fails

  // Hard Reset MPU-6050
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); // PWR_MGMT_1
  Wire.write(0x80); // DEVICE_RESET bit
  Wire.endTransmission(true);
  delay(100);

  // Wake up MPU-6050
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0);    
  byte error = Wire.endTransmission(true);

  if (error != 0) {
    Serial.printf("MPU-6050 Init Failed! Error code: %d\n", error);
    SerialBT.printf("ERROR: MPU Fail %d\n", error);
  } else {
    Serial.println("MPU-6050 Woken Up Successfully");
  }

  // Tare Scales
  SerialBT.println("Taring scales... Remove any weight.");
  scale1.tare();
  scale2.tare();
  delay(2000);
  SerialBT.println("Tare complete.");
  
  // Header
  SerialBT.println("Time,Scale_Sum,Analog1,Analog2,Analog3,Analog4,AccelX,AccelY,AccelZ,GyroX,GyroY,GyroZ");
}

void loop() {
  if (!timeSynced) return;

  // Check if scales are ready
  bool s1_ready = scale1.is_ready();
  bool s2_ready = scale2.is_ready();

  if (s1_ready && s2_ready) {
    // 1. Read Scales
    long reading1 = scale1.read();
    long reading2 = scale2.read();

    // 2. Read Analog
    int ana1 = analogRead(ANALOG_PIN_1);
    int ana2 = analogRead(ANALOG_PIN_2);
    int ana3 = analogRead(ANALOG_PIN_3);
    int ana4 = analogRead(ANALOG_PIN_4);

    // 3. Read MPU-6050 Acceleration and Gyroscope
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(0x3B);
    Wire.endTransmission(false);
    
    // Request 14 bytes: 6 for Accel, 2 for Temp, 6 for Gyro
    Wire.requestFrom(MPU_ADDR, 14, true); 
    
    if (Wire.available() >= 14) {
        accel_x = Wire.read() << 8 | Wire.read();
        accel_y = Wire.read() << 8 | Wire.read();
        accel_z = Wire.read() << 8 | Wire.read();
        
        // Skip the two temperature bytes
        Wire.read(); 
        Wire.read(); 
        
        gyro_x = Wire.read() << 8 | Wire.read();
        gyro_y = Wire.read() << 8 | Wire.read();
        gyro_z = Wire.read() << 8 | Wire.read();
    } else {
        // If reading fails, flag it in the serial monitor
        Serial.println("I2C Read Failed mid-loop");
    }

    // 4. Get Time
    struct timeval tv;
    gettimeofday(&tv, NULL);
    struct tm* timeinfo = gmtime(&tv.tv_sec);
    strftime(timeStringBuffer, sizeof(timeStringBuffer), "%H:%M:%S", timeinfo);
    int millisec = tv.tv_usec / 1000;

    // 5. Print Data Row
    char dataRow[200]; // Increased buffer to accommodate extra data
    sprintf(dataRow, "%s.%03d, %ld, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d",
            timeStringBuffer, millisec,
            (reading1 + reading2),
            ana1, ana2, ana3, ana4,
            accel_x, accel_y, accel_z,
            gyro_x, gyro_y, gyro_z);

    SerialBT.println(dataRow);
    Serial.println(dataRow);

  }
  
  delay(50); // 10Hz Sample Rate
}