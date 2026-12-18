/*
 * Kasir Barcode Warung — ESP32 + Scanner GM65 + LCD I2C
 *
 * Video YouTube (Short): https://youtube.com/shorts/upkkkt2aNpw
 * Video tutorial lengkap: https://www.youtube.com/watch?v=9484Wrt_f1E
 * Channel: Sagalana — https://www.youtube.com/@sagalana8347
 *
 * Cara kerja:
 *   1. Scanner GM65 membaca barcode barang, lalu mengirim kodenya
 *      sebagai teks lewat UART TTL 9600 baud (8N1) ke ESP32.
 *   2. ESP32 mencocokkan kode itu dengan tabel DAFTAR_BARANG di bawah.
 *   3. Nama + harga barang tampil di LCD I2C 16x2, buzzer berbunyi
 *      sekali, dan total belanja bertambah sendiri.
 *   4. Tombol reset mengosongkan total untuk pembeli berikutnya.
 *
 * PENTING sebelum dipakai:
 *   - GM65 dari pabrik biasanya dalam mode keyboard USB. Ubah dulu ke
 *     mode serial TTL dengan memindai kode konfigurasi "TTL-232"
 *     dari buku manual GM65, kalau tidak, scanner berbunyi tapi
 *     tidak mengirim apa-apa lewat pin TX.
 *   - Kode barcode di DAFTAR_BARANG adalah CONTOH. Ganti dengan kode
 *     asli barang di warungmu (lihat angka di bawah garis barcode
 *     kemasan, atau baca dari Serial Monitor saat pertama dipindai).
 *
 * Wiring:
 *   GM65 VCC -> VIN/5V ESP32 (GM65 butuh 5 V, sekitar 160 mA saat
 *               memindai; jangan dari pin 3V3)
 *   GM65 GND -> GND
 *   GM65 TX  -> GPIO16 (RX2)
 *   GM65 RX  -> GPIO17 (TX2)
 *   LCD I2C VCC -> 5V, GND -> GND, SDA -> GPIO21, SCL -> GPIO22
 *   GPIO25 -> resistor 220 ohm -> basis 2N2222
 *   Buzzer aktif (+) -> 5V, (-) -> kolektor 2N2222, emitor -> GND
 *   Tombol reset: GPIO26 -> tombol -> GND (pull-up internal)
 *
 * Library: LiquidCrystal_I2C (sudah termasuk di folder libraries/).
 */

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------------- Konfigurasi ----------------
constexpr uint8_t PIN_SCANNER_RX = 16;   // GM65 TX masuk ke sini
constexpr uint8_t PIN_SCANNER_TX = 17;   // ke GM65 RX
constexpr uint8_t PIN_BUZZER = 25;       // lewat R220 ke basis 2N2222
constexpr uint8_t PIN_TOMBOL_RESET = 26; // tombol ke GND, pull-up internal
constexpr uint8_t PIN_SDA = 21;
constexpr uint8_t PIN_SCL = 22;
constexpr uint8_t ALAMAT_LCD = 0x27;
constexpr uint32_t BAUD_SCANNER = 9600;  // bawaan pabrik GM65, 8N1
constexpr size_t PANJANG_KODE_MAKS = 32;
constexpr uint32_t DEBOUNCE_MS = 40;
constexpr uint32_t BEEP_SUKSES_MS = 120;
constexpr uint32_t BEEP_GAGAL_MS = 70;

struct Barang {
  const char *kode;  // angka barcode pada kemasan
  const char *nama;  // maks 16 karakter agar muat di LCD
  uint32_t harga;    // rupiah
};

// CONTOH — ganti kode, nama, dan harga dengan barang warungmu.
constexpr Barang DAFTAR_BARANG[] = {
    {"8991001001001", "Kopi Sachet", 2000},
    {"8991001002008", "Mie Instan", 3500},
    {"8991001003005", "Teh Botol", 5000},
    {"8991001004002", "Sabun Mandi", 4500},
    {"8991001005009", "Biskuit Kecil", 2500},
};
constexpr size_t JUMLAH_BARANG =
    sizeof(DAFTAR_BARANG) / sizeof(DAFTAR_BARANG[0]);

LiquidCrystal_I2C lcd(ALAMAT_LCD, 16, 2);

uint32_t totalBelanja = 0;
uint16_t jumlahItem = 0;
char bufferKode[PANJANG_KODE_MAKS + 1];
size_t panjangBuffer = 0;
bool tombolTerakhir = HIGH;
uint32_t tombolBerubahPada = 0;

// ---------------- Tampilan LCD ----------------
void tampilBaris(uint8_t baris, const String &teks) {
  lcd.setCursor(0, baris);
  String potong = teks.substring(0, 16);
  lcd.print(potong);
  for (size_t i = potong.length(); i < 16; i++) lcd.print(' ');
}

void tampilSiap() {
  tampilBaris(0, "Scan barang...");
  tampilBaris(1, "Total Rp" + String(totalBelanja));
}

void tampilBarang(const Barang &barang) {
  tampilBaris(0, barang.nama);
  tampilBaris(1, "Rp" + String(barang.harga) +
                     " Tot " + String(totalBelanja));
}

void tampilTidakDikenal(const String &kode) {
  tampilBaris(0, "Belum terdaftar");
  tampilBaris(1, kode);
}

// ---------------- Buzzer ----------------
void beep(uint32_t durasiMs) {
  digitalWrite(PIN_BUZZER, HIGH);
  delay(durasiMs);
  digitalWrite(PIN_BUZZER, LOW);
}

void beepSukses() { beep(BEEP_SUKSES_MS); }

void beepGagal() {
  beep(BEEP_GAGAL_MS);
  delay(BEEP_GAGAL_MS);
  beep(BEEP_GAGAL_MS);
}

// ---------------- Logika kasir ----------------
const Barang *cariBarang(const String &kode) {
  for (size_t i = 0; i < JUMLAH_BARANG; i++) {
    if (kode.equals(DAFTAR_BARANG[i].kode)) return &DAFTAR_BARANG[i];
  }
  return nullptr;
}

void prosesKode(const String &kode) {
  Serial.print("Barcode terbaca: ");
  Serial.println(kode);
  const Barang *barang = cariBarang(kode);
  if (barang == nullptr) {
    tampilTidakDikenal(kode);
    beepGagal();
    return;
  }
  totalBelanja += barang->harga;
  jumlahItem++;
  tampilBarang(*barang);
  beepSukses();
  Serial.printf("%s Rp%lu | item %u | total Rp%lu\n", barang->nama,
                static_cast<unsigned long>(barang->harga), jumlahItem,
                static_cast<unsigned long>(totalBelanja));
}

void resetTotal() {
  totalBelanja = 0;
  jumlahItem = 0;
  tampilBaris(0, "Total dikosongkan");
  tampilBaris(1, "Pembeli berikut");
  beep(BEEP_SUKSES_MS);
  delay(600);
  tampilSiap();
}

// Baca byte UART scanner sampai akhir baris (CR/LF dari GM65).
void bacaScanner() {
  while (Serial2.available() > 0) {
    char c = static_cast<char>(Serial2.read());
    if (c == '\r' || c == '\n') {
      if (panjangBuffer > 0) {
        bufferKode[panjangBuffer] = '\0';
        prosesKode(String(bufferKode));
        panjangBuffer = 0;
      }
    } else if (panjangBuffer < PANJANG_KODE_MAKS) {
      bufferKode[panjangBuffer++] = c;
    }
  }
}

void bacaTombolReset() {
  bool sekarang = digitalRead(PIN_TOMBOL_RESET);
  if (sekarang != tombolTerakhir) {
    tombolBerubahPada = millis();
    tombolTerakhir = sekarang;
  }
  static bool sudahReset = false;
  if (sekarang == LOW && !sudahReset &&
      millis() - tombolBerubahPada >= DEBOUNCE_MS) {
    sudahReset = true;
    resetTotal();
  }
  if (sekarang == HIGH) sudahReset = false;
}

void setup() {
  Serial.begin(115200);
  Serial2.begin(BAUD_SCANNER, SERIAL_8N1, PIN_SCANNER_RX, PIN_SCANNER_TX);
  Wire.begin(PIN_SDA, PIN_SCL);
  lcd.init();
  lcd.backlight();
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_TOMBOL_RESET, INPUT_PULLUP);
  tampilBaris(0, "Kasir Barcode");
  tampilBaris(1, "GM65 siap");
  delay(800);
  tampilSiap();
  Serial.println("Kasir barcode siap. Pindai barang pertama.");
}

void loop() {
  bacaScanner();
  bacaTombolReset();
}
