# Paket website aufst.my.id + dashboard

## Isi paket

| File | Fungsi |
|---|---|
| `index.html` | Halaman portofolio. Isinya otomatis dibaca dari `data.json`. |
| `data.json` | Semua isi website: profil, pengalaman, karya, keahlian, dan lainnya. |
| `admin/index.html` | Dashboard untuk mengubah dan menambah isi. |
| `foto.webp` | Foto utama (tanpa latar). |
| `CV_Khaerul_Mahruf.pdf` | CV yang diunduh pengunjung. |
| `img/` | Gambar karya (termasuk `img/karya/`) dan unggahan dari dashboard. |
| `karya/` | Halaman sublink karya: `prime-medika/`, `plan-konten-jatikarya-fest/`, `esp32-arcade/` (simulasi + kode + rangkaian Wokwi), dan `materi-dasar-fotografi/` (kartunya disembunyikan). |
| `cv/index.html` | Halaman CV ramah ATS (ID/EN) yang selalu sinkron dengan `data.json`. |
| `CV_Khaerul_Mahruf_EN.pdf` | CV bahasa Inggris. |
| `favicon.svg`, `favicon-32.png`, `apple-touch-icon.png` | Ikon tab browser dan ikon di layar HP. |
| `og-image.png` | Gambar yang muncul saat link dibagikan di WhatsApp/LinkedIn. |
| `404.html` | Halaman ketika alamat salah. |
| `sitemap.xml`, `robots.txt` | Untuk Google; halaman admin tidak diindeks. |
| `CNAME` | Menghubungkan GitHub Pages ke domain aufst.my.id. |

## 1. Unggah ke GitHub (sekali saja)

1. Buat repo baru di GitHub, misalnya `aufst.my.id`, dengan visibilitas **Public**.
2. Klik **Add file → Upload files**. Seret **semua isi** folder ini, termasuk folder `admin` dan `img`, lalu klik **Commit changes**.
3. Buka **Settings → Pages**. Pilih Source **Deploy from a branch**, branch **main**, folder **/ (root)**, lalu klik **Save**.
4. Di Pages, isi **Custom domain** dengan `aufst.my.id`. Setelah sertifikat aktif, centang **Enforce HTTPS**.
5. Atur DNS domain (di panel tempat Anda membeli domain):
   - 4 record **A** untuk `@`: `185.199.108.153`, `185.199.109.153`, `185.199.110.153`, `185.199.111.153`
   - Record **CNAME** untuk `www` ke `USERNAME.github.io`

## 2. Membuka dashboard

Buka **https://aufst.my.id/admin/**

Dashboard tetap bisa dipakai tanpa koneksi GitHub. Hanya saja, tombol Simpan akan mengunduh `data.json`, yang lalu harus Anda unggah sendiri ke repo.

## 3. Menghubungkan dashboard ke GitHub

Dengan koneksi ini, tombol **Simpan & publikasikan** langsung memperbarui website.

1. Di GitHub, buka **Settings → Developer settings → Personal access tokens → Fine-grained tokens → Generate new token**.
2. **Repository access**: pilih *Only select repositories* lalu pilih repo website saja.
3. **Permissions → Repository permissions → Contents: Read and write**. Izin lain biarkan seperti semula.
4. Salin token, lalu di dashboard buka menu **Koneksi GitHub**:
   - Isi username, nama repo, dan cabang `main`.
   - Tempel token.
   - Klik **Simpan pengaturan & tes koneksi**.

Tentang keamanan token:
- Token hanya disimpan di browser Anda dan dikirim langsung ke GitHub, tidak ke server lain.
- Tanpa centang "Ingat token", token hilang saat tab ditutup.
- Jangan centang "Ingat token" di komputer kantor atau komputer umum.
- Halaman admin bisa dibuka siapa saja, tetapi tanpa token orang lain **tidak bisa mengubah apa pun**.
- Kalau token bocor, hapus di GitHub lalu buat token baru.

## 4. Mengubah isi

- **Teks**: pilih menu, lalu ketik. Draf tersimpan otomatis di browser.
- **Tambah**: klik **+ Tambah …** di bawah daftar. Pengalaman baru otomatis ditaruh paling atas.
- **Urutan**: gunakan tombol ↑ ↓.
- **Duplikat / hapus**: tombol ⧉ / ✕.
- **Kotak warna di judul**: blok kata, lalu klik *Kotak oranye* atau *Kotak biru*. Tanda yang dipakai: `==kata==` untuk oranye, `++kata++` untuk biru.
- **Gambar karya / foto / CV**: klik *Pilih file*. File diunggah ke GitHub saat menekan Simpan.
- **Pratinjau**: lihat hasilnya dulu sebelum dipublikasikan.
- **Simpan & publikasikan** (atau Ctrl+S): website diperbarui dalam 1–2 menit. Kalau belum berubah, tekan Ctrl+F5.

## 5. Dua bahasa (ID/EN)

- Pengunjung bisa mengganti bahasa lewat tombol **ID | EN** di menu. Link langsung ke versi Inggris: `aufst.my.id/?lang=en`.
- Di dashboard, tombol **ID | EN** di bagian atas menentukan versi mana yang sedang diedit. Profil, kontak, dan file berlaku untuk kedua bahasa.
- Kalau menambah pengalaman atau karya, tambahkan di **kedua** versi.

## 6. Studi kasus, formulir, statistik

- **Studi kasus**: di Karya, isi kolom Masalah / Yang saya kerjakan / Hasil. Tombol "Studi kasus" lalu muncul di kartu.
- **Formulir kontak**: tanpa pengaturan, formulir membuka aplikasi email pengunjung. Supaya pesan masuk langsung, daftar gratis di formspree.io dan tempel endpoint-nya di Profil & kontak.
- **Statistik pengunjung**: daftar gratis di goatcounter.com, lalu isi kodenya di Profil & kontak.

## 7. CV

Buka `aufst.my.id/cv/` (atau `?lang=en`), lalu klik **Cetak / Simpan PDF** dan pilih "Save as PDF". Unggah hasilnya di dashboard → Profil & kontak → File CV.

## 8. Google

1. Buka Google Search Console dan tambahkan properti Domain `aufst.my.id`, verifikasi lewat record TXT di DNS.
2. Kirim sitemap `https://aufst.my.id/sitemap.xml`.
3. Gunakan URL Inspection lalu Request indexing untuk halaman utama.

## 9. Tema, karya tersembunyi, dan sublink

- **Tema:** pengunjung bisa memilih Gelap, Terang, atau Kertas lewat tombol bulat di menu. Tema bawaan diatur di dashboard → Profil & kontak → Tema bawaan website.
- **Sembunyikan karya:** di dashboard → Karya, centang "Sembunyikan dari website". Datanya tetap tersimpan dan bisa ditampilkan lagi.
- **Sublink demo:** isi kolom "Sublink demo" (misalnya `karya/nama-proyek/`) atau unggah file HTML/PDF. Kartu akan menampilkan tombol "Lihat langsung".
- **ESP32 Arcade:** kode ada di `karya/esp32-arcade/ESP32_Arcade.ino`. Kode ini disusun ulang dari laporan UAS dan belum diuji di alat. Compile dulu di Arduino IDE atau Wokwi. Kalau Anda punya file asli, ganti file itu di repo.

## 10. Cadangan

Klik **Unduh JSON** di dashboard untuk menyimpan salinan `data.json`. Untuk memulihkan, gunakan **Impor** lalu **Simpan**. GitHub juga menyimpan riwayat setiap perubahan di tab *Commits*.
