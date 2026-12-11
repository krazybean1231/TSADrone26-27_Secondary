#include <WiFi.h>
#include <esp_now.h>

const int pot1 = 34;
const int pot2 = 33;
const int button1 = 13;
const int button2 = 22;
const int ledPin = 2;
const int voltagePin = 32;

uint8_t broadcastAddress[] = {
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

typedef struct struct_message {
  int pot1;
  int pot2;
  bool button1;
  bool button2;
} struct_message;

struct_message data;

unsigned long lastBlinkTime = 0;
unsigned long lowVoltageStartTime = 0;

bool ledState = false;
bool lowVoltageTiming = false;

void OnDataSent(const wifi_tx_info_t *tx_info,
                esp_now_send_status_t status) {
  // No action needed for transmission status
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  pinMode(button1, INPUT_PULLUP);
  pinMode(button2, INPUT_PULLUP);
  pinMode(ledPin, OUTPUT);

  digitalWrite(ledPin, LOW);

  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW initialization failed");
    return;
  }

  esp_now_register_send_cb(OnDataSent);

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add broadcast peer");
    return;
  }

  Serial.println("Transmitter ready");
  Serial.print("MAC Address: ");
  Serial.println(WiFi.macAddress());
}

void loop() {
  // Read controls
  data.pot1 = analogRead(pot1);
  data.pot2 = analogRead(pot2);
  data.button1 = (digitalRead(button1) == LOW);
  data.button2 = (digitalRead(button2) == LOW);

  // Send ESP-NOW data
  esp_now_send(
    broadcastAddress,
    (uint8_t *)&data,
    sizeof(data)
  );

  // Read voltage
  int raw = analogRead(voltagePin);
  float voltage = raw * (3.398 / 4095.0);

  // Print readings
  Serial.print("Pot1: ");
  Serial.print(data.pot1);
  Serial.print(" | Pot2: ");
  Serial.print(data.pot2);
  Serial.print(" | Button1: ");
  Serial.print(data.button1 ? "PRESSED" : "RELEASED");
  Serial.print(" | Button2: ");
  Serial.print(data.button2 ? "PRESSED" : "RELEASED");
  Serial.print(" | Voltage: ");
  Serial.print(voltage, 3);
  Serial.println(" V");

  // Check low voltage duration
  if (voltage < 2.08) {
    if (!lowVoltageTiming) {
      lowVoltageTiming = true;
      lowVoltageStartTime = millis();
    }

    // Start blinking after 500 ms continuously below 2.08 V
    if (millis() - lowVoltageStartTime >= 500) {
      if (millis() - lastBlinkTime >= 250) {
        lastBlinkTime = millis();
        ledState = !ledState;
        digitalWrite(ledPin, ledState);
      }
    }
  } else {
    // Reset timer and turn LED off
    lowVoltageTiming = false;
    lowVoltageStartTime = 0;
    ledState = false;
    digitalWrite(ledPin, LOW);
  }

  delay(20);
}