# Audit & Tracker Chess-Verse

Audit terakhir: 2026-12-23 · Kode terakhir diubah: 2026-02-27 · Versi: 0.1.0

## Status

**Semua pekerjaan T00-T19 selesai.** Engine bermain dengan langkah yang benar, menolak FEN rusak, dan merespons `stop`. Game penuh lewat UCI dengan jam berjalan sudah diuji antar dua proses engine; uji di GUI catur belum dilakukan.

| Pemeriksaan | Saat audit | Sekarang |
|---|---|---|
| Tes otomatis (GCC dan MSVC, Release dan Debug) | 55 dari 67 lulus (GCC) | 88 dari 88 lulus |
| Perft 5 posisi awal (benar: 4.865.609) | 4.364.457 | 4.865.609 |
| Perft 4 Kiwipete (benar: 4.085.603) | 2.505.638 | 4.085.603 |
| `go infinite` dari posisi awal | Crash | Berjalan sampai `stop` |
| Version control | Tidak ada | Git, repo private di GitHub |
| CI | Tidak ada | Lulus di Linux dan Windows |

## Daftar pekerjaan

Prioritas = (Dampak + Risiko) x (6 - Usaha), masing-masing berskala 1-5.
Status: `[ ]` belum, `[~]` dikerjakan, `[x]` selesai.

### Fase 1: Buat engine benar

| Status | ID | Masalah | Lokasi | D | R | U | Prioritas |
|---|---|---|---|---|---|---|---|
| [x] | T00 | Tidak ada git; perubahan tidak bisa dilacak atau dibatalkan | root | 4 | 5 | 1 | 45 |
| [x] | T01 | Magic number bishop bertabrakan di 59 dari 64 petak | `src/core/pieces/attacks.cpp:42` | 5 | 5 | 2 | 40 |
| [x] | T02 | Tabel PST terbalik: ditulis dari rank 8, dibaca dari rank 1 | `src/engine/evaluation/evaluation.cpp:73` | 5 | 4 | 1 | 45 |
| [x] | T03 | Fase permainan terbalik: posisi awal dinilai sebagai endgame | `src/engine/evaluation/evaluation.cpp:41` | 5 | 4 | 1 | 45 |
| [x] | T04 | Skor mate 100000 disimpan ke `int16_t`: 99997 menjadi -31075 | `src/engine/transposition/tt.cpp:47`, `tt.hpp:39` | 4 | 5 | 1 | 45 |
| [x] | T05 | Tes `PromotionMoves` salah: pion e7 terhalang raja di e8 | `tests/test_movegen.cpp:178` | 2 | 2 | 1 | 20 |

Yang dikerjakan:

- **T01**: 64 magic number bishop diganti. Tes baru membandingkan semua susunan penghalang bishop dan rook dengan ray-cast. Masalah ini menyebabkan 10 dari 12 kegagalan tes awal dan crash pada `go infinite`.
- **T02, T03**: orientasi tabel dan arah fase dibetulkan, dengan tes untuk raja di pembukaan/endgame dan 1.e4.
- **T04**: `MATE_SCORE` diturunkan ke 32000 supaya entry TT tetap 16 byte, dijaga `static_assert`. Skor mate kini disesuaikan dengan ply saat disimpan dan dibaca.
- **T05**: posisi tes diganti supaya pion e7 benar-benar bisa promosi.

Nomor baris di tabel mengacu pada commit awal.

### Fase 2: Layak dipakai di GUI catur

| Status | ID | Masalah | Lokasi | D | R | U | Prioritas |
|---|---|---|---|---|---|---|---|
| [x] | T06 | FEN tidak valid membuat program crash: tanpa raja (assert/segfault), angka bukan digit (`stoi` melempar exception) | `src/core/board/board.cpp:67` | 3 | 5 | 2 | 32 |
| [x] | T07 | `stop`, `isready`, dan `quit` tidak dibaca selama search, karena search berjalan di thread yang sama | `src/main.cpp:198`, `search.hpp:81` | 5 | 4 | 3 | 27 |
| [x] | T08 | Array PV berukuran 64, tetapi ply bisa mencapai 64 (dari pembacaan kode, belum tereproduksi) | `src/engine/search/search.cpp:141`, `search.hpp:87` | 2 | 4 | 1 | 30 |
| [x] | T09 | `winc`, `binc`, dan `movestogo` diabaikan; `go depth 64` diam-diam menjadi depth 6 | `src/main.cpp:179` | 3 | 2 | 2 | 20 |
| [x] | T10 | Skor mate dikirim sebagai `score cp 31997`, bukan `score mate N` | `src/engine/search/search.cpp:115` | 3 | 2 | 1 | 25 |
| [x] | T11 | `quiescence` tidak memeriksa batas waktu dan tidak menangani posisi skak | `src/engine/search/search.cpp:254` | 3 | 3 | 2 | 24 |
| [x] | T19 | `setoption name Hash` tidak memeriksa nilai; `-1` membuat program crash | `src/main.cpp` | 2 | 3 | 1 | 25 |
| [x] | T12 | Perintah `undo` diiklankan di mode `play`, tetapi tidak ada | `src/main.cpp:210` | 2 | 1 | 1 | 15 |

Yang dikerjakan:

- **T06**: FEN diperiksa penuh sebelum dipakai, dan posisi lama tetap utuh jika FEN ditolak. `GameState` juga menolak posisi yang tidak bisa dimainkan (raja tidak lengkap, pion di baris ujung, materi mustahil, lawan sedang skak). Hak rokade dan petak en passant yang tidak cocok dengan posisi dibuang.
- **T07**: search berjalan di thread terpisah. `stop`, `isready`, dan `quit` langsung direspons, dan `go infinite` menahan `bestmove` sampai `stop`. `quit` atau akhir input menghentikan search yang sedang berjalan.
- **T08**: array PV diperbesar satu dan depth dibatasi 64.
- **T09**: waktu per langkah dihitung di `timeman.hpp` dari sisa waktu, increment, dan `movestogo`. `go depth 64` kini benar-benar mencari sampai 64.
- **T10**: skor mate dikirim sebagai `score mate N`, negatif jika pihak yang melangkah akan kena mate.
- **T19**: nilai `Hash` dibatasi 1-1024 MB; nilai yang bukan angka diabaikan.
- **T11**: `quiescence` memeriksa batas waktu, dan saat skak mencari semua langkah penyelamatan sehingga skakmat di ujung pencarian dikenali.
- **T12**: `undo` di mode `play` membatalkan langkah pemain beserta balasan engine.

### Fase 3: Rawat dan kembangkan

| Status | ID | Masalah | Lokasi | D | R | U | Prioritas |
|---|---|---|---|---|---|---|---|
| [x] | T13 | Tidak ada CI; 12 tes gagal tidak pernah ketahuan | root | 3 | 4 | 2 | 28 |
| [x] | T14 | Celah tes: `StalemateDetection` tidak menguji apa pun (b8 masih legal); UCI belum punya tes otomatis di repo; TT baru diuji untuk skor mate (tes ray-cast sudah ada) | `tests/` | 3 | 4 | 2 | 28 |
| [x] | T15 | README tidak akurat: "production-quality", URL `yourusername`; komentar evaluasi menyebut mobility yang tidak ada | `README.md`, `evaluation.cpp:11` | 2 | 2 | 1 | 20 |
| [x] | T16 | Build type default kosong, jadi tanpa optimasi jika flag lupa diisi | `CMakeLists.txt` | 2 | 2 | 1 | 20 |
| [x] | T17 | Warning variabel tak terpakai dan konversi tipe | `movegen.cpp:69`, `movegen.cpp:121`, `gamestate.cpp:84`, `evaluation.cpp:181`, `tt.cpp:77` | 1 | 1 | 1 | 10 |
| [x] | T18 | `nodes_` bertipe `int`, akan overflow pada analisis panjang | `src/engine/search/search.hpp:82` | 1 | 3 | 1 | 20 |

Yang dikerjakan:

- **T13**: `.github/workflows/ci.yml` menjalankan build dan tes di Linux dan Windows, Release dan Debug. Lulus di keempat kombinasi pada 2026-12-24.
- **T14**: `StalemateDetection` memakai posisi pat yang benar; ditambah perft 5 dan Kiwipete 4, tes penggantian entry TT, dan 11 skenario UCI di `tests/uci_test.py` (dijalankan CTest jika ada Python 3).
- **T15**: klaim README dan komentar evaluasi disesuaikan. URL repo di README sudah diisi.
- **T16**: build type default menjadi Release.
- **T17, T18**: warning dibersihkan dan penghitung node menjadi 64-bit.

Fitur di "Future Improvements" pada README (null move, LMR, opening book, NNUE) sebaiknya ditunda sampai Fase 1 dan 2 selesai.

## Syarat selesai

- **Fase 1:** semua tes lulus; perft 5 posisi awal = 4.865.609; perft 4 Kiwipete = 4.085.603.
- **Fase 2:** `stop` menghasilkan `bestmove`; FEN rusak ditolak tanpa crash; satu game penuh selesai di GUI UCI.
- **Fase 3:** CI menjalankan build dan tes di setiap perubahan.

## Riwayat

| Tanggal | Catatan |
|---|---|
| 2026-12-23 | Audit awal. |
| 2026-12-23 | Git dibuat; T01-T05 diperbaiki, 5 tes baru ditambahkan. |
| 2026-12-23 | T06-T08 diperbaiki, T11 sebagian; 8 tes baru ditambahkan. |
| 2026-12-23 | T09, T10, T19 diperbaiki; 2 tes baru ditambahkan. |
| 2026-12-23 | T11 dan T12 selesai; 2 tes baru ditambahkan. |
| 2026-12-23 | T14-T18 selesai; workflow CI dibuat (T13). |
| 2026-12-24 | T13 selesai: CI lulus di Linux dan Windows. GUI desktop versi 1 dibuat di `gui/`. |
