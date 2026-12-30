# CLAUDE.md — Aturan Proyek LibertyNX

## 1. Identitas & Tujuan Proyek
- **Proyek:** LibertyNX (`Holymagi/LibertyNX`) — port native GTA III untuk Nintendo Switch (`.nro`, ARM64).
- **Basis Kode:** `Hezkore/hez-gta-re3`.
- **Repo Lokal:** `E:\LibertyNX`
- **Submodule Aktif:** `vendor/librw`, `vendor/ogg`, `vendor/opus`, `vendor/opusfile`.
- **Target Jangka Panjang:** Stabil di hardware Nintendo Switch (Handheld & Docked), mendukung integrasi GantonLauncher, dengan standar keandalan sekelas CarlNX.

## 2. Kebijakan BYOA (Bring Your Own Assets) — ATURAN MUTLAK
- **DILARANG KERAS** menyalin, memindahkan, membaca untuk di-embed, atau meng-commit file aset game GTA III apa pun ke dalam repo `E:\LibertyNX`.
- Aset GTA III PC milik pengguna berada terpisah di `E:\GTA3_Assets\`. Jangan pernah menaruh path atau salinan aset di dalam direktori yang terlacak Git.
- Pastikan `.gitignore` selalu mengecualikan folder build, hasil kompilasi `.nro`/`.elf`, log diagnostik (`*.log`), benchmark, cache shader, dan folder save/user.

## 3. Lingkungan Build & Target Uji
- **Host:** Windows dengan MSYS2 + devkitPro (`devkitA64`, `libnx`, `switch-portlibs`).
- **Emulator Uji:** Eden (untuk uji cepat boot, aset, dan regresi dasar).
- **Hardware Uji:** Nintendo Switch V2 Mariko (HOS 22.1.0, Atmosphère 1.11.1, sysMMC, dijalankan via Title Takeover).

## 4. Aturan Kerja, Git & Keamanan Perubahan
1. **Audit Sebelum Eksekusi:** Di awal fase atau perubahan arsitektur besar, lakukan inspeksi baca-saja dan laporkan temuan + rencana singkat. Tunggu persetujuan pengguna sebelum mengubah kode, commit, atau push.
2. **Perubahan Minimal & Terukur:** Jangan melakukan refactor massal yang tidak diminta. Jaga perubahan port Switch tetap terisolasi rapi agar mudah dirawat dan dibaca di diff.
3. **Pengelolaan Submodule:** Jangan mengubah pointer submodule secara sepihak tanpa alasan jelas dan persetujuan pengguna. Laporkan jika ada submodule kotor atau detached.
4. **Disiplin Git & Rilis:**
   - Kerjakan setiap fase/fitur di branch terpisah dari `main`.
   - Jangan force-push `main`.
   - Untuk merge PR rilis/tag, gunakan **Create a merge commit** (bukan squash) agar commit yang di-tag tetap berada di riwayat `main`.
   - Jangan membuat atau mengubah GitHub Release / `manifest.json` tanpa instruksi eksplisit.
5. **Verifikasi Build & Binary:**
   - Pastikan build Switch bersih (target zero error, tekan warning baru).
   - Catat SHA-256 setiap binary `.nro` kandidat rilis bersama file simbolnya (`.elf.symbols.txt`) bila sudah tersedia.
6. **Sesi Terpisah (`/new`):** Sarankan pindah ke sesi `/new` saat berpindah fase besar (misalnya dari Fase 0 ke Fase 1, atau dari bring-up ke optimasi) dan ringkas status akhir di memori/catatan agar sesi berikutnya langsung nyambung.

## 5. Bahasa & Gaya Laporan
- Gunakan **Bahasa Indonesia** yang jelas, ringkas, dan langsung pada fakta teknis (path file, nama simbol/fungsi, error log, hasil build).
- Jujur jika sesuatu belum bisa diuji di lingkungan lokal (misalnya butuh tes langsung di Eden atau Switch V2 oleh pengguna), lalu berikan daftar langkah tes sesingkat mungkin untuk pengguna.
