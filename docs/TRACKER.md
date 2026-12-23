# Audit & Tracker Chess-Verse

Audit terakhir: 2026-12-23 · Kode terakhir diubah: 2026-02-27 · Versi: 0.1.0

## Status

Kode bisa di-build, tetapi **engine belum layak dipakai**: generator langkah bishop/queen salah, evaluasi terbalik, dan `go infinite` crash.

| Pemeriksaan | Hasil pada kode asli |
|---|---|
| Build GCC 15.2 (Release, Debug) | Berhasil, 5 dan 4 warning |
| Build MSVC 14.51 (Release, tanpa tes) | Berhasil, 5 warning |
| Unit test | **55 lulus, 12 gagal** dari 67 (sama di Release dan Debug) |
| Perft 5 posisi awal | 4.364.457, seharusnya 4.865.609 |
| Perft 4 Kiwipete | 2.505.638, seharusnya 4.085.603 |
| Version control / CI | Tidak ada |

Empat perbaikan minimal (T01-T04) sudah dicoba pada salinan di luar project. Kedua perft menjadi tepat dan 66 dari 67 tes lulus. Satu tes yang tersisa memang salah tulis (T05). **Perbaikan ini belum diterapkan ke source.**

## Daftar pekerjaan

Prioritas = (Dampak + Risiko) x (6 - Usaha), masing-masing berskala 1-5.
Status: `[ ]` belum, `[~]` dikerjakan, `[x]` selesai.

### Fase 1: Buat engine benar

| Status | ID | Masalah | Lokasi | D | R | U | Prioritas |
|---|---|---|---|---|---|---|---|
| [ ] | T00 | Tidak ada git; perubahan tidak bisa dilacak atau dibatalkan | root | 4 | 5 | 1 | 45 |
| [ ] | T01 | Magic number bishop bertabrakan di 59 dari 64 petak | `src/core/pieces/attacks.cpp:42` | 5 | 5 | 2 | 40 |
| [ ] | T02 | Tabel PST terbalik: ditulis dari rank 8, dibaca dari rank 1 | `src/engine/evaluation/evaluation.cpp:73` | 5 | 4 | 1 | 45 |
| [ ] | T03 | Fase permainan terbalik: posisi awal dinilai sebagai endgame | `src/engine/evaluation/evaluation.cpp:41` | 5 | 4 | 1 | 45 |
| [ ] | T04 | Skor mate 100000 disimpan ke `int16_t`: 99997 menjadi -31075 | `src/engine/transposition/tt.cpp:47`, `tt.hpp:39` | 4 | 5 | 1 | 45 |
| [ ] | T05 | Tes `PromotionMoves` salah: pion e7 terhalang raja di e8 | `tests/test_movegen.cpp:178` | 2 | 2 | 1 | 20 |

Catatan:

- **T01** adalah akar 10 dari 12 kegagalan tes. Akibatnya raja bisa ikut tertangkap saat search: `go infinite` dari posisi awal segfault di Release, dan gagal di assert `kingBB` pada Debug. Dengan T01-T04 diterapkan, crash itu tidak muncul lagi dalam uji 25 detik.
- **T02** membuat pion putih di e2 bernilai +68 dan di e7 bernilai -15. Setelah 1.e4, putih dinilai -149.
- **T04**: field `score` perlu `int32_t` (entry menjadi lebih besar dari 16 byte), atau turunkan `MATE_SCORE` ke bawah 32767. Skor mate juga perlu disesuaikan dengan ply saat disimpan dan dibaca. Bukti: pada K+Q lawan K dengan waktu 5 detik, mate baru ditemukan setelah perbaikan ini.

### Fase 2: Layak dipakai di GUI catur

| Status | ID | Masalah | Lokasi | D | R | U | Prioritas |
|---|---|---|---|---|---|---|---|
| [ ] | T06 | FEN tidak valid membuat program crash: tanpa raja (assert/segfault), angka bukan digit (`stoi` melempar exception) | `src/core/board/board.cpp:67` | 3 | 5 | 2 | 32 |
| [ ] | T07 | `stop`, `isready`, dan `quit` tidak dibaca selama search, karena search berjalan di thread yang sama | `src/main.cpp:198`, `search.hpp:81` | 5 | 4 | 3 | 27 |
| [ ] | T08 | Array PV berukuran 64, tetapi ply bisa mencapai 64 (dari pembacaan kode, belum tereproduksi) | `src/engine/search/search.cpp:141`, `search.hpp:87` | 2 | 4 | 1 | 30 |
| [ ] | T09 | `winc`, `binc`, dan `movestogo` diabaikan; `go depth 64` diam-diam menjadi depth 6 | `src/main.cpp:179` | 3 | 2 | 2 | 20 |
| [ ] | T10 | Skor mate dikirim sebagai `score cp 99997`, bukan `score mate N` | `src/engine/search/search.cpp:115` | 3 | 2 | 1 | 25 |
| [ ] | T11 | `quiescence` tidak memeriksa batas waktu dan tidak menangani posisi skak | `src/engine/search/search.cpp:254` | 3 | 3 | 2 | 24 |
| [ ] | T12 | Perintah `undo` diiklankan di mode `play`, tetapi tidak ada | `src/main.cpp:210` | 2 | 1 | 1 | 15 |

### Fase 3: Rawat dan kembangkan

| Status | ID | Masalah | Lokasi | D | R | U | Prioritas |
|---|---|---|---|---|---|---|---|
| [ ] | T13 | Tidak ada CI; 12 tes gagal tidak pernah ketahuan | root | 3 | 4 | 2 | 28 |
| [ ] | T14 | Celah tes: `StalemateDetection` tidak menguji apa pun (b8 masih legal); serangan bishop/rook tidak dibandingkan dengan ray-cast; TT, FEN rusak, dan UCI tanpa tes | `tests/` | 3 | 4 | 2 | 28 |
| [ ] | T15 | README tidak akurat: "production-quality", URL `yourusername`; komentar evaluasi menyebut mobility yang tidak ada | `README.md`, `evaluation.cpp:11` | 2 | 2 | 1 | 20 |
| [ ] | T16 | Build type default kosong, jadi tanpa optimasi jika flag lupa diisi | `CMakeLists.txt` | 2 | 2 | 1 | 20 |
| [ ] | T17 | Warning variabel tak terpakai dan konversi tipe | `movegen.cpp:69`, `movegen.cpp:121`, `gamestate.cpp:84`, `evaluation.cpp:181`, `tt.cpp:77` | 1 | 1 | 1 | 10 |
| [ ] | T18 | `nodes_` bertipe `int`, akan overflow pada analisis panjang | `src/engine/search/search.hpp:82` | 1 | 3 | 1 | 20 |

Fitur di "Future Improvements" pada README (null move, LMR, opening book, NNUE) sebaiknya ditunda sampai Fase 1 dan 2 selesai.

## Syarat selesai

- **Fase 1:** semua tes lulus; perft 5 posisi awal = 4.865.609; perft 4 Kiwipete = 4.085.603.
- **Fase 2:** `stop` menghasilkan `bestmove`; FEN rusak ditolak tanpa crash; satu game penuh selesai di GUI UCI.
- **Fase 3:** CI menjalankan build dan tes di setiap perubahan.

## Riwayat

| Tanggal | Catatan |
|---|---|
| 2026-12-23 | Audit awal. Belum ada perubahan pada source. |
