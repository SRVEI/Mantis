# Mantis — BrowserMonitor

Hak Cipta © 2026 SRVEI. Seluruh hak dilindungi.

Mantis adalah kumpulan program kecil untuk Windows yang memantau judul jendela browser di komputer lokal. Ketika judul jendela mengandung kata kunci tertentu, program menjalankan sebuah aksi. Proyek ini dibuat untuk tujuan pembelajaran pemrograman C++ dan Windows API, serta sebagai alat bantu pengendalian diri (*self-control*) pada perangkat milik sendiri.

Sebelum mengunduh, meng-compile, memasang, atau menggunakan program ini, bacalah seluruh dokumen ini, khususnya bagian **Peringatan** dan **Penafian Tanggung Jawab**.

## Daftar Isi

1. Gambaran Umum
2. Struktur Proyek
3. Cara Kerja
4. Persyaratan Sistem
5. Kompilasi
6. Instalasi dan Penghapusan Autostart
7. Konfigurasi
8. Peringatan Penting
9. Penggunaan yang Diperbolehkan dan Dilarang
10. Penafian Tanggung Jawab
11. Hak Cipta dan Lisensi
12. Privasi dan Data
13. Pelaporan Masalah

## 1. Gambaran Umum

Proyek ini terdiri dari dua program:

- **BrowserMonitor.exe** — program utama yang berjalan di latar belakang. Program ini memeriksa judul jendela browser setiap 500 milidetik.
- **main.exe** — installer kecil yang mendaftarkan BrowserMonitor ke Windows Task Scheduler agar berjalan otomatis setiap kali pengguna login.

Browser yang dikenali: Google Chrome, Microsoft Edge, Mozilla Firefox, Brave, Opera, dan Vivaldi.

## 2. Struktur Proyek

```text
Mantis/
├── main.cpp                       Installer/uninstaller autostart
├── BrowserMonitor.exe             Hasil build BrowserMonitor
├── README.md                      Dokumen ini
└── modules/
    ├── BrowserMonitor.cpp         Source code program pemantau
    ├── BrowserMonitor.manifest    Manifest (meminta hak administrator)
    └── BrowserMonitor.rc          Resource script yang memuat manifest
```

## 3. Cara Kerja

1. BrowserMonitor menelusuri semua jendela yang terlihat di desktop.
2. Untuk setiap jendela, program memeriksa apakah prosesnya adalah salah satu browser yang dikenali.
3. Judul jendela dibandingkan dengan daftar kata kunci. Perbandingan tidak membedakan huruf besar dan kecil.
4. Jika ada kecocokan dan masa jeda (*cooldown*) untuk kata kunci tersebut sudah lewat, program menjalankan aksi.
5. Aksi bawaan: menulis file `detection.txt` di folder program, lalu membukanya dengan Notepad.

Program **hanya membaca judul jendela**. Program tidak membaca isi halaman, riwayat browser, cookie, kata sandi, atau ketikan keyboard, dan tidak mengirim data apa pun melalui jaringan.

## 4. Persyaratan Sistem

- Windows 10 atau Windows 11, 64-bit.
- Hak administrator untuk memasang autostart.
- Untuk meng-compile: MinGW-w64 (misalnya `x86_64-w64-mingw32-g++` di Linux) atau Microsoft Visual C++.

## 5. Kompilasi

Contoh kompilasi silang dari Linux (misalnya Fedora) menggunakan MinGW-w64:

```bash
# BrowserMonitor (dengan manifest administrator)
x86_64-w64-mingw32-windres modules/BrowserMonitor.rc -O coff -o BrowserMonitor.res
x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -mwindows -static \
    -o BrowserMonitor.exe modules/BrowserMonitor.cpp BrowserMonitor.res

# Installer autostart
x86_64-w64-mingw32-g++ -std=c++17 -O2 -municode -mwindows -static \
    -o main.exe main.cpp -lshell32
```

## 6. Instalasi dan Penghapusan Autostart

### Memasang

1. Letakkan `main.exe` dan `BrowserMonitor.exe` di **folder yang sama** dan di lokasi permanen. Task Scheduler menyimpan path lengkap, sehingga memindahkan folder akan memutus autostart.
2. Klik dua kali `main.exe`, lalu setujui permintaan UAC.
3. BrowserMonitor langsung berjalan dan akan berjalan lagi otomatis sekitar 30 detik setelah setiap login.

Detail teknis: `main.exe` membuat scheduled task bernama `BrowserMonitor` dengan pemicu *at logon*, hak tertinggi (`/RL HIGHEST`), dan mode interaktif (`/IT`).

### Memeriksa

```bat
schtasks /Query /TN BrowserMonitor
```

### Menghapus

Jalankan dari Command Prompt:

```bat
main.exe uninstall
```

Perintah ini menghentikan BrowserMonitor dan menghapus scheduled task. Sebagai alternatif, task dapat dihapus manual melalui aplikasi **Task Scheduler** Windows.

## 7. Konfigurasi

Konfigurasi dilakukan langsung di `modules/BrowserMonitor.cpp`, lalu program di-compile ulang:

- `KEYWORDS` — daftar kata kunci yang dipantau.
- `COOLDOWN_SECONDS` — jeda minimum sebelum kata kunci yang sama memicu aksi lagi (bawaan 10 detik).
- `MONITOR_INTERVAL_MS` — interval pemeriksaan (bawaan 500 milidetik).
- `ExecuteAction()` — aksi yang dijalankan ketika kata kunci terdeteksi.

## 8. Peringatan Penting

> **PERINGATAN:** Program ini berjalan dengan hak administrator dan dapat berjalan otomatis setiap kali komputer digunakan. Gunakan hanya pada perangkat yang Anda miliki atau yang Anda berwenang kelola, dan hanya dengan sepengetahuan setiap orang yang menggunakan perangkat tersebut.

- Memasang perangkat lunak pemantau pada perangkat orang lain **tanpa izin** dapat melanggar hukum, termasuk namun tidak terbatas pada Undang-Undang Nomor 11 Tahun 2008 tentang Informasi dan Transaksi Elektronik beserta perubahannya, Undang-Undang Nomor 27 Tahun 2022 tentang Pelindungan Data Pribadi, serta peraturan serupa di negara lain.
- Jangan memodifikasi program ini untuk menyembunyikan keberadaannya, mengumpulkan data pribadi, merekam aktivitas, atau mengirim data ke pihak lain.
- Program ini disediakan apa adanya dan belum melalui audit keamanan. Program yang berjalan dengan hak administrator dapat berdampak pada stabilitas sistem. Uji terlebih dahulu di lingkungan yang aman, misalnya mesin virtual.
- Perangkat lunak antivirus dapat menandai program yang memantau jendela lain dan berjalan otomatis. Jangan menonaktifkan perlindungan keamanan pada perangkat yang bukan milik Anda.

## 9. Penggunaan yang Diperbolehkan dan Dilarang

### Diperbolehkan

- Pembelajaran pemrograman C++, Windows API, dan Task Scheduler.
- Alat bantu pengendalian diri pada perangkat milik sendiri, misalnya pengingat untuk mengurangi waktu di media sosial.
- Pengawasan pada perangkat yang Anda kelola secara sah (misalnya perangkat keluarga atau perangkat kerja milik organisasi), **dengan pemberitahuan yang jelas** kepada pengguna dan sesuai hukum serta kebijakan yang berlaku.

### Dilarang

- Memasang program pada perangkat orang lain tanpa izin atau sepengetahuan pemiliknya maupun penggunanya.
- Menggunakan program untuk memata-matai, menguntit, melecehkan, atau mengintimidasi seseorang.
- Memodifikasi program menjadi *malware*, *spyware*, *stalkerware*, atau perangkat lunak berbahaya lainnya.
- Menggunakan program untuk tindakan apa pun yang melanggar hukum, hak privasi, atau ketentuan layanan pihak ketiga.

## 10. Penafian Tanggung Jawab

PERANGKAT LUNAK INI DISEDIAKAN "SEBAGAIMANA ADANYA" (*AS IS*), TANPA JAMINAN APA PUN, BAIK TERSURAT MAUPUN TERSIRAT, TERMASUK NAMUN TIDAK TERBATAS PADA JAMINAN KELAYAKAN UNTUK DIPERDAGANGKAN, KESESUAIAN UNTUK TUJUAN TERTENTU, DAN KETIADAAN PELANGGARAN.

Dengan mengunduh, meng-compile, memasang, memodifikasi, atau menggunakan perangkat lunak ini, Anda menyatakan bahwa:

1. Anda telah membaca, memahami, dan menyetujui seluruh isi dokumen ini.
2. Anda bertanggung jawab penuh dan sendiri atas cara Anda menggunakan perangkat lunak ini, termasuk kepatuhan terhadap seluruh hukum dan peraturan yang berlaku di wilayah Anda.
3. Pengembang **tidak bertanggung jawab** atas penyalahgunaan perangkat lunak ini, baik dalam bentuk aslinya maupun setelah dimodifikasi oleh pihak lain.
4. Dalam keadaan apa pun, pengembang atau pemegang hak cipta tidak bertanggung jawab atas klaim, kerusakan, kehilangan data, gangguan sistem, kerugian finansial, tuntutan hukum, atau kewajiban lain, baik dalam tindakan kontrak, perbuatan melawan hukum, maupun lainnya, yang timbul dari, berkaitan dengan, atau sehubungan dengan perangkat lunak ini atau penggunaannya.
5. Segala akibat dari penggunaan yang melanggar hukum, melanggar privasi orang lain, atau bertentangan dengan dokumen ini menjadi tanggung jawab sepenuhnya pengguna.

Penafian ini berlaku sejauh diizinkan oleh hukum yang berlaku. Jika ada bagian dari penafian ini yang dinyatakan tidak berlaku oleh hukum, bagian lainnya tetap berlaku.

## 11. Hak Cipta dan Lisensi

Hak Cipta © 2026 SRVEI. Seluruh hak dilindungi.

Seluruh source code, hasil build, dan dokumentasi dalam repositori ini dilindungi hak cipta. Repositori ini saat ini **tidak** menyertakan lisensi sumber terbuka. Artinya:

- Anda boleh melihat source code dan melakukan *fork* di GitHub sesuai Ketentuan Layanan GitHub.
- Anda tidak boleh menyalin, mendistribusikan ulang, menjual, atau menerbitkan ulang perangkat lunak ini, seluruhnya maupun sebagian, tanpa izin tertulis dari pemegang hak cipta.
- Penggunaan pribadi untuk keperluan belajar diperbolehkan, dengan tetap tunduk pada bagian Peringatan dan Penafian Tanggung Jawab di atas.

Nama produk dan merek dagang pihak ketiga yang disebut dalam dokumen ini (Windows, Chrome, Edge, Firefox, Brave, Opera, Vivaldi, YouTube, Facebook, Instagram) adalah milik pemiliknya masing-masing. Penyebutannya hanya untuk keperluan identifikasi dan tidak menunjukkan afiliasi atau dukungan.

## 12. Privasi dan Data

Dalam bentuk aslinya, BrowserMonitor:

- tidak mengirim data apa pun melalui internet;
- tidak menyimpan riwayat judul jendela;
- hanya menulis satu file, `detection.txt`, berisi kata kunci terakhir yang terdeteksi, dan file tersebut ditimpa setiap kali ada deteksi baru.

Jika Anda memodifikasi program sehingga mengumpulkan atau menyimpan data, Anda bertanggung jawab memastikan kepatuhan terhadap peraturan pelindungan data pribadi yang berlaku.

## 13. Pelaporan Masalah

Laporkan bug atau pertanyaan melalui halaman **Issues** repositori ini di GitHub: <https://github.com/SRVEI/Mantis/issues>.

Jika Anda menemukan perangkat lunak ini disalahgunakan atau dipasang di perangkat Anda tanpa izin, hapus scheduled task `BrowserMonitor` melalui Task Scheduler, lalu hapus file programnya.

---

Hak Cipta © 2026 SRVEI. Seluruh hak dilindungi.
