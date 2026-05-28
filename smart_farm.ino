#include <WiFi.h>
#include <PubSubClient.h>
#include <ModbusMaster.h>

const char* ssid = "4G-CPE-E8E3";
const char* password = "12345678";

const char* mqtt_server = "mqtt.thingsboard.cloud";
const char* token = "qThTjXHk90PpnYwpBjrZ";

#define RXD2 16
#define TXD2 17

#define MAX485_DE 4
#define MAX485_RE 4

ModbusMaster node;

#define SOIL_PIN 34

#define RELAY_PUMP 5
#define RELAY_PUMP2 19
#define RELAY_LIGHT 18


#define LIGHT_ON HIGH
#define LIGHT_OFF LOW

#define PUMP_ON HIGH
#define PUMP_OFF LOW

#define SOIL_MIN 60
#define SOIL_MAX 75

#define LIGHT_MIN 3000
#define LIGHT_MAX 6000

bool manualPump = false;
bool manualLight = false;

WiFiClient espClient;
PubSubClient client(espClient);


void preTransmission() {

  digitalWrite(MAX485_RE, HIGH);
  digitalWrite(MAX485_DE, HIGH);

  delay(2);
}

void postTransmission() {

  delay(2);

  digitalWrite(MAX485_RE, LOW);
  digitalWrite(MAX485_DE, LOW);
}


void connectWiFi() {

  Serial.print("Connecting WiFi");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {

    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Connected");

  Serial.print("IP : ");
  Serial.println(WiFi.localIP());
}

void publishSwitchState() {

  String attr = "{";

  attr += "\"pump\":false,";
  attr += "\"light\":false";

  attr += "}";

  client.publish(
    "v1/devices/me/attributes",
    attr.c_str()
  );
}

// MQTT CALLBACK
void callback(char* topic, byte* payload, unsigned int length) {

  String msg;

  for (int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }

  Serial.println("RPC MESSAGE:");
  Serial.println(msg);


  if (msg.indexOf("on3") >= 0) {

    manualPump = true;

    digitalWrite(RELAY_PUMP, PUMP_ON);
    digitalWrite(RELAY_PUMP2, PUMP_ON);

    Serial.println("MANUAL PUMP ON");
  }

  // SWITCH OFF = AUTO MODE
  if (msg.indexOf("off3") >= 0) {

    manualPump = false;

    Serial.println("AUTO PUMP MODE");
  }

  // LIGHT


  // SWITCH ON = AUTO MODE
  if (msg.indexOf("on4") >= 0) {

    manualLight = false;

    Serial.println("AUTO LIGHT MODE");
  }

  // SWITCH OFF = MANUAL ON
  if (msg.indexOf("off4") >= 0) {

    manualLight = true;

    digitalWrite(RELAY_LIGHT, LIGHT_ON);

    Serial.println("MANUAL LIGHT ON");
  }
}


void reconnectMQTT() {

  while (!client.connected()) {

    Serial.print("Connecting MQTT...");

    if (client.connect("ESP32", token, NULL)) {

      Serial.println("CONNECTED");

      client.subscribe("v1/devices/me/rpc/request/+");

      // RESET MODE
      manualPump = false;
      manualLight = false;

      // RESET RELAY
      digitalWrite(RELAY_PUMP, PUMP_OFF);
      digitalWrite(RELAY_PUMP2, PUMP_OFF);
      digitalWrite(RELAY_LIGHT, LIGHT_OFF);

      // RESET SWITCH
      publishSwitchState();

    } else {

      Serial.print("FAILED : ");
      Serial.println(client.state());

      delay(2000);
    }
  }
}


// READ MODBUS REGISTER

uint16_t readRegister(uint8_t id, uint16_t reg) {

  // เปลี่ยน Modbus ID
  node.begin(id, Serial2);

  uint8_t result =
    node.readHoldingRegisters(reg, 1);

  if (result == node.ku8MBSuccess) {

    return node.getResponseBuffer(0);

  } else {

    Serial.print("Modbus Error ID ");
    Serial.print(id);

    Serial.print(" : ");
    Serial.println(result);

    return 0;
  }
}

void setup() {

  Serial.begin(115200);

  // RELAY
  pinMode(RELAY_PUMP, OUTPUT);
  pinMode(RELAY_PUMP2, OUTPUT);
  pinMode(RELAY_LIGHT, OUTPUT);

  digitalWrite(RELAY_PUMP, PUMP_OFF);
  digitalWrite(RELAY_PUMP2, PUMP_OFF);
  digitalWrite(RELAY_LIGHT, LIGHT_OFF);

  // SOIL
  pinMode(SOIL_PIN, INPUT);

  // RS485
  pinMode(MAX485_DE, OUTPUT);
  pinMode(MAX485_RE, OUTPUT);

  digitalWrite(MAX485_DE, LOW);
  digitalWrite(MAX485_RE, LOW);

  // UART2
  Serial2.begin(
    4800,
    SERIAL_8N1,
    RXD2,
    TXD2
  );

  // เริ่มต้นที่ ID4
  node.begin(4, Serial2);

  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);

  // WIFI
  connectWiFi();

  // MQTT
  client.setServer(mqtt_server, 1883);

  client.setCallback(callback);

  Serial.println("===== SMART FARM START =====");
}


void loop() {

  if (!client.connected()) {
    reconnectMQTT();
  }

  client.loop();


  node.begin(4, Serial2);

  uint8_t result =
    node.readHoldingRegisters(0x0000, 3);

  float temperature = 0;
  float humidity = 0;
  int light = 0;

  if (result == node.ku8MBSuccess) {

    int tempRaw =
      node.getResponseBuffer(0);

    int humRaw =
      node.getResponseBuffer(1);

    light =
      node.getResponseBuffer(2);

    temperature =
      tempRaw / 10.0;

    humidity =
      humRaw / 10.0;

  } else {

    Serial.print("ENV ERROR : ");
    Serial.println(result);
  }

  delay(200);


  int nitrogen =
    readRegister(3, 0x001E);

  delay(200);

  int phosphorus =
    readRegister(3, 0x001F);

  delay(200);

  int potassium =
    readRegister(3, 0x0020);

  delay(200);

  // =================================================
  // SOIL SENSOR
  // =================================================

  int soilRaw = analogRead(SOIL_PIN);

  int soilPercent =
    map(soilRaw, 4095, 1500, 0, 100);

  soilPercent =
    constrain(soilPercent, 0, 100);

  if (!manualPump) {

    // ดินแห้ง -> เปิดปั๊ม
    if (soilPercent < SOIL_MIN) {

      digitalWrite(RELAY_PUMP, PUMP_ON);
      digitalWrite(RELAY_PUMP2, PUMP_ON);

      Serial.println("AUTO PUMP ON");
    }

    // ดินชื้น -> ปิดปั๊ม
    else if (soilPercent > SOIL_MAX) {

      digitalWrite(RELAY_PUMP, PUMP_OFF);
      digitalWrite(RELAY_PUMP2, PUMP_OFF);

      Serial.println("AUTO PUMP OFF");
    }
  }

  if (!manualLight) {

    // มืด -> เปิดไฟ
    if (light < LIGHT_MIN) {

      digitalWrite(RELAY_LIGHT, LIGHT_ON);

      Serial.println("AUTO LIGHT ON");
    }

    // สว่าง -> ปิดไฟ
    else if (light > LIGHT_MAX) {

      digitalWrite(RELAY_LIGHT, LIGHT_OFF);

      Serial.println("AUTO LIGHT OFF");
    }
  }


  // STATUS

  bool pumpStatus =
    (digitalRead(RELAY_PUMP) == PUMP_ON);

  bool lightStatus =
    (digitalRead(RELAY_LIGHT) == LIGHT_ON);



  Serial.print("Temperature : ");
  Serial.println(temperature);

  Serial.print("Humidity : ");
  Serial.println(humidity);

  Serial.print("Light : ");
  Serial.println(light);

  Serial.print("Nitrogen : ");
  Serial.println(nitrogen);

  Serial.print("Phosphorus : ");
  Serial.println(phosphorus);

  Serial.print("Potassium : ");
  Serial.println(potassium);

  Serial.print("Soil : ");
  Serial.println(soilPercent);

  Serial.print("Pump : ");
  Serial.println(pumpStatus ? "ON" : "OFF");

  Serial.print("Light Relay : ");
  Serial.println(lightStatus ? "ON" : "OFF");

  Serial.print("Manual Pump : ");
  Serial.println(manualPump ? "YES" : "AUTO");

  Serial.print("Manual Light : ");
  Serial.println(manualLight ? "YES" : "AUTO");

  String payload = "{";

  payload += "\"Temperature\":" +
             String(temperature, 1) + ",";

  payload += "\"Humidity\":" +
             String(humidity, 1) + ",";

  payload += "\"Light\":" +
             String(light) + ",";

  payload += "\"Nitrogen\":" +
             String(nitrogen) + ",";

  payload += "\"Phosphorus\":" +
             String(phosphorus) + ",";

  payload += "\"Potassium\":" +
             String(potassium) + ",";

  payload += "\"SoilMoisture\":" +
             String(soilPercent) + ",";

  payload += "\"PumpRelay\":\"";
  payload += (pumpStatus ? "ON" : "OFF");
  payload += "\",";

  payload += "\"LightRelay\":\"";
  payload += (lightStatus ? "ON" : "OFF");
  payload += "\"";

  payload += "}";

  // =================================================
  // SEND MQTT
  // =================================================
  client.publish(
    "v1/devices/me/telemetry",
    payload.c_str()
  );

  Serial.println(payload);

  Serial.println("================================");
  Serial.println();

  delay(3000);
}
