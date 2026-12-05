# Mobil Remote Control — ESP32 + NRF24L01 + Joystick KY-023 + L298N

Mobil-mobilan yang dikendalikan dari remote joystick tanpa kabel.
Joystick di remote dibaca ESP32, dikirim lewat radio NRF24L01
(2,4 GHz), lalu ESP32 di mobil menerjemahkannya jadi kecepatan dan
belok dua motor DC lewat driver L298N.

Video penjelasan (60 detik):
https://www.youtube.com/shorts/qFKxd-NlJh8

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit (2x) | Satu di remote, satu di mobil |
| NRF24L01 (2x) | Radio 2,4 GHz, modul standar (dicatu 3V3) |
| Joystick KY-023 | 2 sumbu analog + tombol tekan |
| Driver L298N | Driver 2 motor DC |
| Motor DC (2x) | Roda kiri dan kanan |
| Baterai 2S 7,4V | Catu motor (ke L298N 12V) |
| Powerbank USB 5V | Catu remote (ke VIN ESP32) |

## Wiring remote (TX)

| Dari | Ke |
|---|---|
| NRF24L01 MOSI | ESP32 GPIO23 |
| NRF24L01 MISO | ESP32 GPIO19 |
| NRF24L01 SCK | ESP32 GPIO18 |
| NRF24L01 CE | ESP32 GPIO4 |
| NRF24L01 CSN | ESP32 GPIO5 |
| NRF24L01 VCC | ESP32 3V3 (modul standar WAJIB 3V3, bukan 5V) |
| Joystick VRx | ESP32 GPIO34 |
| Joystick VRy | ESP32 GPIO35 |
| Joystick SW | ESP32 GPIO32 (tombol rem darurat) |
| Joystick VCC | ESP32 VIN 5V |
| Powerbank 5V | ESP32 VIN |
| Semua GND | Digabung |

## Wiring mobil (RX)

| Dari | Ke |
|---|---|
| NRF24L01 MOSI / MISO / SCK / CE / CSN | Sama seperti remote (GPIO23 / 19 / 18 / 4 / 5) |
| NRF24L01 VCC | ESP32 3V3 |
| L298N ENA | ESP32 GPIO25 (PWM motor kiri) |
| L298N IN1 | ESP32 GPIO26 |
| L298N IN2 | ESP32 GPIO27 |
| L298N IN3 | ESP32 GPIO14 |
| L298N IN4 | ESP32 GPIO12 |
| L298N ENB | ESP32 GPIO13 (PWM motor kanan) |
| L298N OUT1 / OUT2 | Motor DC kiri |
| L298N OUT3 / OUT4 | Motor DC kanan |
| L298N 12V | Baterai 2S 7,4V |
| L298N 5V | ESP32 VIN (L298N memberi 5V ke ESP32) |
| L298N GND + baterai GND | Digabung dengan GND ESP32 |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

1. Remote membaca joystick tiap 50 ms: VRx jadi belok (kiri-kanan),
   VRy jadi maju-mundur, masing-masing -100 sampai 100 dengan
   deadzone ±15 dari tengah supaya mobil diam saat joystick dilepas.
2. Nilai X/Y + status tombol dikirim sebagai paket kecil (3 byte)
   lewat NRF24L01 di 2,4 GHz, laju 250 kbps.
3. Mobil menerima paket, lalu menghitung kecepatan roda kiri dan kanan
   (differential drive): roda kiri = maju + belok, roda kanan =
   maju - belok, masing-masing diubah jadi PWM 0-255 di L298N.
4. Tombol joystick = rem darurat: selama ditekan, motor langsung
   berhenti.
5. Failsafe: kalau tidak ada paket lebih dari 500 ms (remote mati
   atau sinyal hilang), motor berhenti sendiri supaya mobil tidak kabur.

## Konfigurasi (di awal sketch)

Remote (`MobilRemoteControlTX.ino`):

- `INTERVAL_KIRIM_MS` (50) — kirim paket tiap 50 ms
- `DEADZONE_ADC` (15) — joystick diam bila selisih dari tengah ≤ 15
- `ALAMAT_RADIO` — alamat pipa, harus SAMA dengan di mobil

Mobil (`MobilRemoteControlRX.ino`):

- `FAILSAFE_MS` (500) — berhenti bila tanpa paket lebih dari 500 ms
- `FREKUENSI_PWM_HZ` (1000) — frekuensi PWM motor
- `ALAMAT_RADIO` — harus SAMA dengan di remote

## Jarak

Modul NRF24L01 standar bekerja tanpa kabel sampai puluhan meter
line-of-sight. Bukan klaim 1 km — itu hanya untuk modul PA+LNA
dengan antena eksternal, yang tidak dipakai di proyek ini.

## Library yang dibutuhkan

| Library | Versi | Keterangan |
|---|---|---|
| RF24 | 1.6.2 | Radio NRF24L01 (ada di folder `libraries/`) |

## Angka compile terverifikasi

Diuji 5 Desember 2026 dengan `arduino-cli` 1.6.0, ESP32 core 4.0.0,
`arduino-cli compile --fqbn esp32:esp32:esp32`:

| Sketch | Flash | RAM |
|---|---|---|
| MobilRemoteControlTX | 306.909 byte (23%) | 23.456 byte (7%) |
| MobilRemoteControlRX | 307.787 byte (23%) | 23.540 byte (7%) |

Catatan: ESP32 core 4.0.0 menghapus `ledcSetup`/`ledcAttachPin` —
sketch mobil memakai API baru `ledcAttach(pin, freq, resolusi)` dan
`ledcWrite(pin, duty)`.
