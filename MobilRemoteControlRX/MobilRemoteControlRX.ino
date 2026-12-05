// Mobil Remote Control — MOBIL (RX)
// ESP32 + NRF24L01 + driver L298N + 2 motor DC
//
// Cara kerja:
//  - Menerima paket {x, y, tombol} dari remote lewat NRF24L01 (2,4 GHz).
//  - X/Y diterjemahkan jadi kecepatan + belok (differential drive):
//    roda kiri = maju + belok, roda kanan = maju - belok.
//  - PWM 0..255 mengatur kecepatan tiap motor lewat L298N.
//  - Tombol remote = rem darurat (motor langsung berhenti).
//  - FAILSAFE: kalau tidak ada paket lebih dari 500 ms, motor berhenti
//    sendiri supaya mobil tidak kabur saat sinyal hilang.
//
// Wiring:
//  - NRF24L01 : MOSI -> GPIO23, MISO -> GPIO19, SCK -> GPIO18 (SPI VSPI),
//    CE -> GPIO4, CSN -> GPIO5, VCC -> 3V3, GND -> GND
//    (modul NRF24L01 standar WAJIB dicatu 3V3, bukan 5V)
//  - L298N : ENA -> GPIO25, IN1 -> GPIO26, IN2 -> GPIO27 (motor kiri),
//    IN3 -> GPIO14, IN4 -> GPIO12, ENB -> GPIO13 (motor kanan),
//    12V -> baterai 2S/3S, GND -> GND ESP32 (GND digabung),
//    5V L298N -> VIN ESP32 (atau ESP32 dicatu USB sendiri)
//  - Motor DC : motor kiri -> OUT1/OUT2, motor kanan -> OUT3/OUT4
//
// Library yang dibutuhkan:
//  - RF24 (sudah terinstal di ~/Arduino/libraries/RF24)
// Compile: arduino-cli compile --fqbn esp32:esp32:esp32 MobilRemoteControlRX

#include <SPI.h>
#include <RF24.h>

// ---------- KONFIGURASI PIN ----------
#define PIN_RADIO_CE 4  // CE NRF24L01
#define PIN_RADIO_CSN 5 // CSN NRF24L01
#define PIN_ENA 25      // PWM motor kiri
#define PIN_IN1 26      // arah motor kiri
#define PIN_IN2 27      // arah motor kiri
#define PIN_IN3 14      // arah motor kanan
#define PIN_IN4 12      // arah motor kanan
#define PIN_ENB 13      // PWM motor kanan

// ---------- KONFIGURASI KENDALI ----------
#define ALAMAT_RADIO 0xE8E8F0F0E1LL // alamat pipa, harus SAMA dengan di remote
#define FAILSAFE_MS 500             // berhenti bila tanpa paket > 500 ms
#define NILAI_MAKS 100              // skala paket -100..100
#define PWM_MAKS 255                // PWM ESP32 0..255
#define FREKUENSI_PWM_HZ 1000      // frekuensi PWM motor
#define RESOLUSI_PWM_BIT 8         // resolusi PWM 8 bit (API core 4.x:
// ledcAttach(pin, freq, resolusi), lalu ledcWrite(pin, duty))

// Paket kendali dari remote (harus SAMA dengan di TX).
struct PaketKendali {
  int8_t x;    // -100 (kiri) .. 100 (kanan)
  int8_t y;    // -100 (mundur) .. 100 (maju)
  bool tombol; // true = rem darurat
};

RF24 radio(PIN_RADIO_CE, PIN_RADIO_CSN);
PaketKendali paket;
unsigned long waktuPaketTerakhir = 0;

// Atur satu motor: kecepatan -100..100 (negatif = mundur).
void aturMotor(int pinArah1, int pinArah2, int pinPwm, int kecepatan) {
  int pwm = map(abs(kecepatan), 0, NILAI_MAKS, 0, PWM_MAKS);
  if (kecepatan > 0) {
    digitalWrite(pinArah1, HIGH);
    digitalWrite(pinArah2, LOW);
  } else if (kecepatan < 0) {
    digitalWrite(pinArah1, LOW);
    digitalWrite(pinArah2, HIGH);
  } else {
    digitalWrite(pinArah1, LOW);
    digitalWrite(pinArah2, LOW);
  }
  ledcWrite(pinPwm, pwm);
}

void berhenti() {
  aturMotor(PIN_IN1, PIN_IN2, PIN_ENA, 0);
  aturMotor(PIN_IN3, PIN_IN4, PIN_ENB, 0);
}

// Terjemahkan X/Y jadi kecepatan roda kiri dan kanan (differential drive).
void kendalikan(int x, int y) {
  int kiri = constrain(y + x, -NILAI_MAKS, NILAI_MAKS);
  int kanan = constrain(y - x, -NILAI_MAKS, NILAI_MAKS);
  aturMotor(PIN_IN1, PIN_IN2, PIN_ENA, kiri);
  aturMotor(PIN_IN3, PIN_IN4, PIN_ENB, kanan);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT);
  pinMode(PIN_IN4, OUTPUT);
  ledcAttach(PIN_ENA, FREKUENSI_PWM_HZ, RESOLUSI_PWM_BIT);
  ledcAttach(PIN_ENB, FREKUENSI_PWM_HZ, RESOLUSI_PWM_BIT);
  berhenti();

  if (!radio.begin()) {
    Serial.println("NRF24L01 tidak terdeteksi! Periksa wiring SPI.");
    while (true) {
      delay(1000); // berhenti: radio wajib ada sebelum menerima
    }
  }
  radio.setPALevel(RF24_PA_LOW); // modul standar: daya rendah cukup
  radio.setDataRate(RF24_250KBPS); // laju rendah = jangkauan lebih jauh
  radio.openReadingPipe(1, ALAMAT_RADIO);
  radio.startListening(); // mode penerima
  Serial.println("Mobil siap. Menunggu paket dari remote...");
}

void loop() {
  if (radio.available()) {
    radio.read(&paket, sizeof(paket));
    waktuPaketTerakhir = millis();

    if (paket.tombol) {
      berhenti(); // rem darurat
      Serial.println("REM DARURAT!");
    } else {
      kendalikan(paket.x, paket.y);
      Serial.print("X=");
      Serial.print(paket.x);
      Serial.print(" Y=");
      Serial.println(paket.y);
    }
    return;
  }

  // Failsafe: sinyal hilang lebih dari 500 ms -> motor berhenti.
  if (millis() - waktuPaketTerakhir > FAILSAFE_MS) {
    berhenti();
  }
}
