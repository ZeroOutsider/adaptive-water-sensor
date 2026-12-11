# Kontrol Dua Katup melalui Serial Monitor

Sketch ESP32 mandiri untuk mengendalikan dua relay katup pada GPIO 26 dan 27. Sketch ini tidak menggunakan Wi-Fi atau Firebase.

## Cara memakai

1. Buka `two_valve_serial.ino` di Arduino IDE, pilih board ESP32 dan port yang sesuai, lalu unggah.
2. Buka Serial Monitor pada baud rate **115200**. Pilih line ending `Newline` atau `Both NL & CR`.
3. Kirim salah satu perintah berikut:

| Perintah | Aksi |
|---|---|
| `1` | Buka katup 1 pada GPIO 26 |
| `2` | Buka katup 2 pada GPIO 27 |
| `0` atau `tutup` | Tutup kedua katup |
| `status` | Tampilkan status perintah kedua katup |
| `help` | Tampilkan daftar perintah |

Kedua katup dapat dibuka secara bersamaan. Status yang dicetak adalah status perintah, bukan umpan balik posisi fisik katup.

## Relay dan keselamatan

- Sambungkan input relay katup 1 ke GPIO 26 dan katup 2 ke GPIO 27.
- `RELAY_ACTIVE_LOW` di sketch disetel `true`, sama seperti firmware utama proyek. Ubah ke `false` jika modul relay aktif pada level HIGH.
- Saat ESP32 mulai, sketch memerintahkan kedua relay mati dan kedua katup tertutup.
- Gunakan catu daya eksternal yang sesuai untuk katup; jangan memberi daya solenoid langsung dari GPIO ESP32. Periksa polaritas relay, rating kontak, jenis katup, dan rangkaian beban sebelum menyambungkan daya katup.
