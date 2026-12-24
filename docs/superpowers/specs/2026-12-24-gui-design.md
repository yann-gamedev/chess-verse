# Desain: GUI Chess-Verse

Tanggal: 2026-12-24 · Status: menunggu persetujuan

## Tujuan

Aplikasi desktop untuk bermain catur melawan Chess-Verse, seperti Cute Chess,
dengan saran langkah dan tombol "Pass the Controller to AI".

Diminta pemilik proyek:

- Tampilan GUI seperti Cute Chess untuk Chess-Verse.
- AI merekomendasikan langkah.
- AI bisa mengambil alih permainan ("Pass the Controller to AI").
- Versi lanjutan: Claude, ChatGPT, Gemini, atau API key lain ikut bermain.
- Fokus sekarang: GUI.

Hal lain di dokumen ini adalah usulan perancang.

## Lingkup

**Versi 1 (dokumen ini):** offline sepenuhnya; "AI" berarti Chess-Verse.

- Main melawan Chess-Verse sebagai Putih atau Hitam.
- Klik atau seret bidak; langkah legal ditandai; pilihan bidak saat promosi.
- Jam catur (5+3 sebagai awal, bisa diubah) atau tanpa jam.
- Tiga tingkat lawan: Mudah, Sedang, Kuat.
- Panah saran dan skor, bisa dimatikan.
- Pass the Controller to AI / Take Back Control.
- Daftar langkah, undo, putar papan, menyerah, game baru, simpan PGN.

**Bukan versi 1:** integrasi LLM dan API key, engine lain, turnamen antar
engine, main online, buka PGN, analisis multi-varian, rilis publik.

**Yang membuatnya gagal:** langkah ilegal diterima; tampilan membeku saat
engine berpikir; AI tetap melangkah setelah kendali diambil kembali.

## Tampilan

    +------------------+-------------------------+
    |                  | Chess-Verse      04:31  |
    |                  | Saran: Nf3     (+0.35)  |
    |   papan catur    | 1. e4 e5                |
    |  (panah saran)   | 2. ...                  |
    |                  | Anda             04:12  |
    +------------------+-------------------------+
    | [Game baru] [Undo] [Pass Controller to AI] |
    +--------------------------------------------+

Bahasa antarmuka: Indonesia, kecuali nama fitur "Pass the Controller to AI"
dan "Take Back Control".

## Pendekatan

| Pilihan | Kelebihan | Kekurangan |
|---|---|---|
| **A. Tauri + React/TypeScript (dipilih)** | Node, Rust, dan WebView2 sudah terpasang; pustaka papan catur siap pakai; kunci API kelak bisa dipegang sisi Rust | Tiga bahasa dalam repo |
| B. Qt (C++), seperti Cute Chess | Satu bahasa dengan engine | Qt belum terpasang; papan dibuat sendiri |
| C. Memodifikasi Cute Chess | Fitur catur sudah lengkap | Lisensi GPL, sedangkan proyek ini MIT; basis kode besar |

A dipilih perancang; pemilik proyek menyetujuinya lewat dokumen ini.

## Cara kerja

GUI berada di folder `gui/`. Engine C++ tetap program terpisah yang dijalankan
GUI dan diajak bicara lewat UCI, jadi engine tidak perlu diubah.

| Bagian | Tugas |
|---|---|
| Tampilan (React) | Papan, jam, daftar langkah, tombol |
| Permainan (TypeScript) | Aturan, giliran, jam, undo, hasil, PGN |
| Pemain (TypeScript) | Antarmuka tunggal: "minta langkah" dan "batalkan" |
| Proses engine (Rust) | Menjalankan engine, meneruskan baris UCI, mematikannya saat keluar |

- Aturan catur memakai `chess.js`; papan memakai `react-chessboard`.
  Keduanya berlisensi permisif. Chessground dihindari karena GPL.
- Setiap sisi dikendalikan satu Pemain: Manusia atau Chess-Verse. Claude,
  ChatGPT, dan Gemini kelak menjadi Pemain tambahan tanpa mengubah permainan.
- Setiap langkah dari Pemain mana pun diperiksa `chess.js` sebelum dimainkan.
  Ini penting untuk LLM, yang bisa mengusulkan langkah ilegal.
- Lawan dan pemberi saran memakai dua proses engine, supaya saran tidak
  mengganggu lawan.

## Aturan perilaku

- **Saran:** dihitung hanya saat giliran manusia, maksimal 2 detik, lalu
  berhenti. Skor selalu dari sudut pandang pemain manusia.
- **Pass the Controller:** AI memainkan sisi manusia mulai giliran sisi itu,
  dengan kekuatan Kuat. Jam tetap berjalan. Panah saran disembunyikan.
- **Take Back Control:** berlaku seketika. Pencarian dibatalkan dan hasilnya
  diabaikan; langkah yang sudah dimainkan tetap berlaku.
- **Pembatalan:** setiap permintaan langkah bernomor. Jawaban dengan nomor lama
  dibuang. Setelah `stop`, GUI menunggu `bestmove` sebelum `go` berikutnya.
- **Undo:** kembali ke giliran manusia sebelumnya beserta jamnya. Jika AI
  sedang memegang kendali, undo juga mengembalikan kendali ke manusia.
- **Tingkat:** engine belum punya opsi kekuatan. Mudah = depth 2, Sedang =
  depth 5, Kuat = mengikuti jam (tanpa jam: 3 detik per langkah). Mudah dan
  Sedang juga dibatasi waktu jam.
- **Selesai:** mat, pat, materi tidak cukup, tiga kali posisi sama, aturan 50
  langkah, waktu habis, atau menyerah. Remis berlaku otomatis.
- **Engine mati:** permainan dan jam berhenti sementara, muncul pesan dengan
  tombol untuk menjalankan ulang engine dari posisi yang sama.

## Pengujian

- Tes otomatis permainan: giliran, jam, undo, hasil, PGN.
- Tes otomatis Pemain dengan engine tiruan: jawaban terlambat, pembatalan,
  langkah ilegal, engine mati.
- Tes dengan engine asli: satu game penuh engine lawan engine lewat GUI.
- CI menjalankan tes GUI di Windows.
- Manual: satu game penuh sebagai manusia, dengan pindah kendali bolak-balik.

## Selesai jika

1. Satu game penuh bisa dimainkan sampai hasil akhir, dan PGN-nya tersimpan.
2. Kendali bisa diserahkan dan diambil kembali kapan saja, juga saat AI berpikir.
3. Tampilan tetap responsif saat engine berpikir.
4. Aplikasi berjalan di Windows 11 lewat satu installer lokal.

## Versi lanjutan: LLM

Belum dirancang rinci. Yang dijaga dari sekarang: antarmuka Pemain dibuat
asinkron dan bisa dibatalkan, dan kunci API kelak disimpan di Windows
Credential Manager, bukan di file proyek.

## Diserahkan ke pembuat

Warna, gaya bidak (lisensi harus cocok dengan MIT), susunan komponen, dan
versi pustaka.
