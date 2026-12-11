#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <ESP32Servo.h>

#define NRF_CE   4
#define NRF_CSN  5
#define NRF_SCK  18
#define NRF_MISO 19
#define NRF_MOSI 23

#define SERVO1_PIN 13
#define SERVO2_PIN 27
#define LED_PIN 2

#define RADIO_CHANNEL 100

RF24 radio(NRF_CE, NRF_CSN);
Servo servo1;
Servo servo2;

struct Signal {
  byte throttle;
  byte pitch;
  byte roll;
  byte yaw;
  byte aux1;
  byte aux2;
};

Signal data;
const uint64_t pipeIn = 0xABCDABCD71LL;

unsigned long lastRecvTime = 0;
bool everReceived = false;

bool radioReady = false;
unsigned long lastRadioAttempt = 0;   // when we last tried to set up the radio
unsigned long lastRadioCheck = 0;     // when we last confirmed it's still alive

void ResetData()
{
  data.throttle = 0;
  data.pitch = 127;
  data.roll = 127;
  data.yaw = 127;
  data.aux1 = 0;
  data.aux2 = 0;
}

// Configure the radio from scratch. Safe to call repeatedly.
bool initRadio()
{
  if (!radio.begin() || !radio.isChipConnected()) {
    return false;
  }

  radio.openReadingPipe(1, pipeIn);
  radio.setChannel(RADIO_CHANNEL);
  radio.setAutoAck(false);
  radio.setDataRate(RF24_250KBPS);
  radio.setPALevel(RF24_PA_MAX);
  radio.startListening();

  // Read the channel back to confirm the settings really stuck
  return radio.getChannel() == RADIO_CHANNEL;
}

// Is the radio still powered and still holding our settings?
bool radioStillOK()
{
  return radio.isChipConnected() && radio.getChannel() == RADIO_CHANNEL;
}

void setDefaultPositions()
{
  servo1.writeMicroseconds(1500);  // Middle
  servo2.writeMicroseconds(2000);  // Rightmost
}

void setup()
{
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  servo1.attach(SERVO1_PIN);
  servo2.attach(SERVO2_PIN);
  setDefaultPositions();

  ResetData();

  SPI.begin(NRF_SCK, NRF_MISO, NRF_MOSI, NRF_CSN);
  // No radio setup here any more: loop() handles it, including retries
}

void recvData()
{
  uint8_t pipe;
  uint8_t count = 0;

  while (count < 5 && radio.available(&pipe)) {
    radio.read(&data, sizeof(Signal));
    count++;

    if (pipe == 1) {
      lastRecvTime = millis();
      everReceived = true;
    }
  }

  if (count >= 5) {
    radio.flush_rx();
  }
}

void loop()
{
  unsigned long now = millis();

  // ---------- Radio not working: fast blink and keep retrying ----------
  if (!radioReady) {
    digitalWrite(LED_PIN, (now / 100) % 2);   // fast blink
    setDefaultPositions();
    ResetData();

    if (now - lastRadioAttempt >= 500) {
      lastRadioAttempt = now;

      if (initRadio()) {
        radioReady = true;
        everReceived = false;     // wait for a real packet before "connected"
        lastRadioCheck = now;
        Serial.println("Radio OK, listening");
      } else {
        Serial.println("nRF24 not responding, retrying...");
      }
    }
    return;   // skip the rest of loop() until the radio works
  }

  // ---------- Radio working: check once a second it's still alive ----------
  if (now - lastRadioCheck >= 1000) {
    lastRadioCheck = now;

    if (!radioStillOK()) {
      Serial.println("Radio lost (power or wiring) - reinitializing");
      radioReady = false;
      return;
    }
  }

  // ---------- Normal operation ----------
  recvData();

  bool connected = everReceived && (now - lastRecvTime <= 1000);

  if (connected) {
    digitalWrite(LED_PIN, HIGH);

    int servo1Position = map(data.roll,  0, 255, 1000, 2000);
    int servo2Position = map(data.pitch, 0, 255, 1000, 2000);

    servo1.writeMicroseconds(servo1Position);
    servo2.writeMicroseconds(servo2Position);
  }
  else {
    digitalWrite(LED_PIN, (now / 1000) % 2);   // slow blink
    setDefaultPositions();
    ResetData();
  }
}