# Kasir Barcode Warung — ESP32 + Scanner GM65

Harga warung sering salah hitung? Kasir kecil ini memindai barcode
barang sendiri: nama dan harga muncul di LCD, buzzer berbunyi, dan
total belanja bertambah tanpa kalkulator.

Video YouTube (Short): https://youtube.com/shorts/upkkkt2aNpw
Video tutorial lengkap: https://www.youtube.com/watch?v=9484Wrt_f1E
Channel: Sagalana — https://www.youtube.com/@sagalana8347

## Cara kerja

1. Scanner GM65 membaca barcode kemasan, lalu mengirim kodenya
   sebagai teks lewat UART TTL 9600 baud (8N1) ke ESP32.
2. ESP32 mencocokkan kode itu dengan tabel `DAFTAR_BARANG` di sketch.
3. Nama + harga tampil di LCD I2C 16x2, buzzer berbunyi sekali,
   total belanja dan jumlah item bertambah.
4. Kode yang belum terdaftar tampil sebagai "Belum terdaftar"
   dengan bunyi ganda, jadi tidak diam-diam salah hitung.
5. Tombol reset mengosongkan total untuk pembeli berikutnya.

## Wiring

| Dari | Ke | Catatan |
| --- | --- | --- |
| GM65 VCC | VIN/5V ESP32 | GM65 butuh 5 V, sekitar 160 mA saat memindai; jangan dari pin 3V3 |
| GM65 GND | GND | ground bersama |
| GM65 TX | GPIO16 (RX2) | kode barcode masuk |
| GM65 RX | GPIO17 (TX2) | perintah ke scanner |
| LCD VCC / GND | 5V / GND | LCD I2C alamat 0x27 |
| LCD SDA / SCL | GPIO21 / GPIO22 | bus I2C |
| GPIO25 | resistor 220 ohm ke basis 2N2222 | buzzer tidak membebani pin ESP32 |
| Buzzer aktif (+) / (-) | 5V / kolektor 2N2222 | emitor 2N2222 ke GND |
| Tombol reset | GPIO26 ke GND | pull-up internal, debounce 40 ms |

Skema lengkap: `schematic.png` di repo ini.

## Penting sebelum dipakai

- **Mode GM65**: dari pabrik GM65 biasanya dalam mode keyboard USB.
  Ubah dulu ke mode serial TTL dengan memindai kode konfigurasi
  "TTL-232" dari buku manual GM65. Kalau tidak, scanner berbunyi
  saat memindai tapi tidak mengirim apa-apa lewat pin TX.
- **Daftar barang**: kode barcode di `DAFTAR_BARANG` adalah contoh.
  Ganti dengan kode asli barang di warungmu — lihat angka di bawah
  garis barcode kemasan, atau baca dari Serial Monitor (115200)
  saat barang pertama kali dipindai, lalu salin ke tabel.
- Uji satu barang dulu sampai nama dan harganya cocok sebelum
  dipakai jualan sungguhan.

## Konfigurasi di sketch

Semua pengaturan ada di bagian atas `KasirBarcodeGm65.ino`: pin,
baud scanner, alamat LCD, dan tabel barang (kode, nama maks 16
karakter, harga rupiah). Tidak ada placeholder tersembunyi.

## Verifikasi

- Compile terverifikasi dengan arduino-cli 1.6.0, board ESP32 Dev
  Module, ESP32 core 4.0.0: sketch 318.493 byte (24% flash),
  RAM global 24.664 byte (7%).
- Library: LiquidCrystal_I2C (zip di folder `libraries/`).
- Status jujur: desain dan kode terverifikasi compile, belum dites
  fisik sebagai satu alat jadi. Angka GM65 (5 V, 160 mA saat
  memindai, UART TTL 9600 baud 8N1) dari dokumentasi modul GM65.

## Lisensi

MIT — lihat `LICENSE`.
