// Mobil Remote Control — REMOTE (TX)
// ESP32 + NRF24L01 + joystick KY-023
//
// Cara kerja:
//  - Joystick KY-023 dibaca (VRx, VRy analog + tombol SW).
//  - Nilai analog diubah jadi -100..100 dengan deadzone di tengah.
//  - Paket kecil dikirim lewat NRF24L01 (2,4 GHz) tiap 50 ms.
//  - Tombol joystick = rem darurat (mobil berhenti saat ditekan).
//
// Wiring:
//  - NRF24L01 : MOSI -> GPIO23, MISO -> GPIO19, SCK -> GPIO18 (SPI VSPI),
//    CE -> GPIO4, CSN -> GPIO5, VCC -> 3V3, GND -> GND
//    (modul NRF24L01 standar WAJIB dicatu 3V3, bukan 5V)
//  - Joystick KY-023 : VRx -> GPIO34, VRy -> GPIO35, SW -> GPIO32,
//    +5V -> VIN 5V, GND -> GND
//
// Library yang dibutuhkan:
//  - RF24 (sudah terinstal di ~/Arduino/libraries/RF24)
// Compile: arduino-cli compile --fqbn esp32:esp32:esp32 MobilRemoteControlTX

#include <SPI.h>
#include <RF24.h>

// ---------- KONFIGURASI PIN ----------
#define PIN_RADIO_CE 4    // CE NRF24L01
#define PIN_RADIO_CSN 5   // CSN NRF24L01
#define PIN_JOYSTICK_X 34 // VRx joystick KY-023 (analog)
#define PIN_JOYSTICK_Y 35 // VRy joystick KY-023 (analog)
#define PIN_TOMBOL 32     // SW joystick (aktif LOW, INPUT_PULLUP)

// ---------- KONFIGURASI RADIO & JOYSTICK ----------
#define ALAMAT_RADIO 0xE8E8F0F0E1LL // alamat pipa, harus SAMA dengan di mobil
#define INTERVAL_KIRIM_MS 50       // kirim paket tiap 50 ms
#define NILAI_TENGAH_ADC 2048      // tengah ADC 12-bit (0..4095)
#define DEADZONE_ADC 15            // joystick diam bila selisih <= 15 dari tengah
#define NILAI_MAKS 100             // skala keluaran -100..100

// Paket kendali yang dikirim ke mobil (3 byte).
struct PaketKendali {
  int8_t x;      // -100 (kiri) .. 100 (kanan)
  int8_t y;      // -100 (mundur) .. 100 (maju)
  bool tombol;   // true = tombol ditekan (rem darurat)
};

RF24 radio(PIN_RADIO_CE, PIN_RADIO_CSN);
PaketKendali paket;
unsigned long waktuKirimTerakhir = 0;

// Ubah bacaan ADC jadi -100..100; diam (0) bila di dalam deadzone.
int8_t bacaJoystick(int pin) {
  int mentah = analogRead(pin);
  int selisih = mentah - NILAI_TENGAH_ADC;
  if (abs(selisih) <= DEADZONE_ADC) {
    return 0;
  }
  // Sisi atas (selisih positif) dipetakan 0..100, sisi bawah -100..0.
  int hasil = (selisih > 0)
    ? map(selisih, DEADZONE_ADC, NILAI_TENGAH_ADC, 0, NILAI_MAKS)
    : map(selisih, -DEADZONE_ADC, -NILAI_TENGAH_ADC, 0, -NILAI_MAKS);
  return (int8_t)constrain(hasil, -NILAI_MAKS, NILAI_MAKS);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  analogReadResolution(12);

  if (!radio.begin()) {
    Serial.println("NRF24L01 tidak terdeteksi! Periksa wiring SPI.");
    while (true) {
      delay(1000); // berhenti: radio wajib ada sebelum kirim
    }
  }
  radio.setPALevel(RF24_PA_LOW); // modul standar: daya rendah cukup
  radio.setDataRate(RF24_250KBPS); // laju rendah = jangkauan lebih jauh
  radio.openWritingPipe(ALAMAT_RADIO);
  radio.stopListening(); // mode pemancar
  Serial.println("Remote siap. Gerakkan joystick!");
}

void loop() {
  unsigned long sekarang = millis();
  if (sekarang - waktuKirimTerakhir < INTERVAL_KIRIM_MS) {
    return;
  }
  waktuKirimTerakhir = sekarang;

  paket.x = bacaJoystick(PIN_JOYSTICK_X);
  paket.y = bacaJoystick(PIN_JOYSTICK_Y);
  paket.tombol = (digitalRead(PIN_TOMBOL) == LOW);

  bool terkirim = radio.write(&paket, sizeof(paket));
  Serial.print("X=");
  Serial.print(paket.x);
  Serial.print(" Y=");
  Serial.print(paket.y);
  Serial.print(" tombol=");
  Serial.print(paket.tombol ? "YA" : "tidak");
  Serial.print(" kirim=");
  Serial.println(terkirim ? "OK" : "GAGAL");
}
