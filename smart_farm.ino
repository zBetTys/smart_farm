#include <ModbusMaster.h>

// ===== RS485 Pins =====
#define RXD2 16
#define TXD2 17
#define MAX485_DE 4

// ===== Soil Moisture =====
#define SOIL_PIN 34

// ===== Relay =====
#define RELAY_SOIL 5     // ปั๊มน้ำ
#define RELAY_LIGHT 18   // ไฟ

// ===== Modbus =====
ModbusMaster nodeTempHumid;  // ID 4
ModbusMaster nodeNPK;        // ID 3

// ===== Variables =====
float temperature = 0, humidity = 0;
int light = 0;
int nitrogen = 0, phosphorus = 0, potassium = 0;
int soilPercent = 0;

// ===== สถานะ =====
bool pumpState = false;
bool lightState = false;

// ===== RS485 Control =====
void preTransmission() {
  digitalWrite(MAX485_DE, HIGH);
}
void postTransmission() {
  digitalWrite(MAX485_DE, LOW);
}

// ===== อ่าน Soil =====
void readSoil() {
  int value = analogRead(SOIL_PIN);
  soilPercent = map(value, 4095, 0, 0, 100);
}

// ===== คุมปั๊มน้ำ =====
void controlSoilRelay() {
  if (soilPercent <= 40 && !pumpState) {
    digitalWrite(RELAY_SOIL, HIGH);
    pumpState = true;
    Serial.println("💧 Pump ON");
  }
  else if (soilPercent >= 80 && pumpState) {
    digitalWrite(RELAY_SOIL, LOW);
    pumpState = false;
    Serial.println("🛑 Pump OFF");
  }
}

// ===== คุมไฟ =====
void controlLightRelay() {
  if (light <= 800 && !lightState) {
    digitalWrite(RELAY_LIGHT, HIGH);
    lightState = true;
    Serial.println("💡 Light ON");
  }
  else if (light >= 2000 && lightState) {
    digitalWrite(RELAY_LIGHT, LOW);
    lightState = false;
    Serial.println("🌙 Light OFF");
  }
}

// ===== อ่าน ENV =====
void readEnv() {
  uint8_t result = nodeTempHumid.readHoldingRegisters(0x0000, 3);

  if (result == nodeTempHumid.ku8MBSuccess) {
    temperature = nodeTempHumid.getResponseBuffer(0) / 10.0;
    humidity    = nodeTempHumid.getResponseBuffer(1) / 10.0;
    light       = nodeTempHumid.getResponseBuffer(2);
  } else {
    Serial.println("❌ Read ENV Failed");
  }
}

// ===== อ่าน NPK =====
void readNPK() {
  uint8_t result = nodeNPK.readHoldingRegisters(0x0000, 3);

  if (result == nodeNPK.ku8MBSuccess) {
    nitrogen   = nodeNPK.getResponseBuffer(0);
    phosphorus = nodeNPK.getResponseBuffer(1);
    potassium  = nodeNPK.getResponseBuffer(2);
  } else {
    Serial.println("❌ Read NPK Failed");
  }
}

// ===== แสดงผล =====
void printData() {
  Serial.println("===== SENSOR DATA =====");
  Serial.print("🌡 Temp: "); Serial.println(temperature);
  Serial.print("💧 Humidity: "); Serial.println(humidity);
  Serial.print("☀ Light: "); Serial.println(light);
  Serial.print("🌱 Soil: "); Serial.print(soilPercent); Serial.println(" %");

  Serial.print("N: "); Serial.print(nitrogen);
  Serial.print(" | P: "); Serial.print(phosphorus);
  Serial.print(" | K: "); Serial.println(potassium);

  Serial.println("=======================");
}

// ===== Setup =====
void setup() {
  Serial.begin(115200);

  pinMode(SOIL_PIN, INPUT);

  pinMode(RELAY_SOIL, OUTPUT);
  digitalWrite(RELAY_SOIL, LOW);

  pinMode(RELAY_LIGHT, OUTPUT);
  digitalWrite(RELAY_LIGHT, LOW);

  pinMode(MAX485_DE, OUTPUT);
  digitalWrite(MAX485_DE, LOW);

  Serial2.begin(4800, SERIAL_8N1, RXD2, TXD2);

  // Modbus Device
  nodeTempHumid.begin(4, Serial2);
  nodeTempHumid.preTransmission(preTransmission);
  nodeTempHumid.postTransmission(postTransmission);

  nodeNPK.begin(3, Serial2);
  nodeNPK.preTransmission(preTransmission);
  nodeNPK.postTransmission(postTransmission);

  Serial.println("🚀 System Ready (No WiFi Mode)");
}

// ===== Loop =====
void loop() {
  readSoil();
  controlSoilRelay();

  delay(200);

  readEnv();
  controlLightRelay();

  delay(200);

  readNPK();

  delay(200);

  printData();

  delay(5000);
}