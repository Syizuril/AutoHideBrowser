# AutoHideBrowser

Utilitas Windows ultra-ringan (**~45.5 KB** single `.exe`, **~2.5 MB** private RAM, **0% CPU saat idle**) + ekstensi pendamping untuk **Microsoft Edge** agar antarmuka browser bisa **auto-hide tanpa menggunakan mode `F11` Fullscreen**:

- **Top Bar**: *Address bar / search bar* dan tombol **Minimize / Maximize / Close** otomatis sembunyi ke atas dan muncul saat kursor menyentuh tepi paling atas layar (atau saat menekan `Ctrl+L`, `Alt+D`, `Ctrl+T`).
- **Vertical Tabs**: *Sidebar* tab vertikal otomatis sembunyi ke kiri dan muncul saat kursor menyentuh tepi kiri layar.
- **Border & Rounded Corners**: Mendorong garis tepi tipis kanan/bawah dan sisa warna *rounded corner* Edge/DWM keluar layar tanpa memotong scrollbar.
- **Auto-Hide Taskbar Tetap Aktif**: Saat Windows Taskbar di-set *auto-hide*, jendela Edge otomatis mundur sementara ketika kursor mendekati tepi bawah layar.
- **Auto-Hide Scrollbar**: Scrollbar halaman maupun kontainer (*sidebar/chat/list*) disembunyikan tanpa *layout shift* dan hanya muncul saat melakukan scroll atau mengarahkan kursor (*hover*) ke tepi scrollbar.

---

## 1. Cara Penggunaan Cepat

1. Clone repo ini atau unduh folder proyek (termasuk file siap pakai `app\AutoHideBrowser.exe`).
2. Jalankan `app\AutoHideBrowser.exe` (atau klik dua kali `run.bat`).
3. Pastikan jendela **Microsoft Edge** dalam kondisi **Maximized** (atau mencakup ≥ 85% area kerja layar).
4. Arahkan kursor ke area halaman web — bagian atas dan *vertical tabs* (jika aktif) akan bergeser keluar layar secara halus.
5. **Memunculkan kembali:**
   - **Top Bar**: Arahkan kursor ke **tepi paling atas layar** (`Y = 0`), atau tekan `Ctrl+L` / `Alt+D` / `Ctrl+T` (bar tetap terbuka selama fokus mengetik atau saat popup/menu terbuka).
   - **Vertical Tabs**: Arahkan kursor ke **tepi paling kiri layar** (`X = 0`).
6. **Shortcut Global**: Tekan **`Ctrl + Alt + H`** kapan saja untuk *Pause / Resume* `AutoHideBrowser`.

---

## 2. Pengaturan Microsoft Edge yang Direkomendasikan

Agar tampilannya paling rapi saat dipakai bersama `AutoHideBrowser`:
1. Aktifkan **Vertical Tabs** (`Ctrl + Shift + ,` atau klik ikon menu tab di pojok kiri atas → *Turn on vertical tabs*).
2. Klik ikon **Collapse pane** (`|<`) di atas sidebar *Vertical Tabs* agar strip tab mengecil menjadi ikon saja dan otomatis melebar (*expand*) saat di-hover.
3. Buka `edge://settings/appearance`, lalu aktifkan **"Hide title bar while in vertical tabs"** agar tombol *Minimize/Maximize/Close* menyatu rapi di satu baris dengan *address bar*.

---

## 3. Cara Mengaktifkan Auto-Hide Scrollbar (Muncul Hanya Saat Scroll / Hover)

Ada **2 lapisan** agar scrollbar standar maupun scrollbar custom website ikut auto-hide:

### Lapisan 1: Native Windows & Edge Overlay Scrollbars
1. Buka **Windows Settings → Accessibility → Visual effects**, lalu matikan (**Off**) opsi **"Always show scrollbars"** (bisa dibuka langsung dari klik kanan ikon tray `AutoHideBrowser` → **Open Windows Scrollbar Settings**).
2. Di Microsoft Edge, buka alamat:
   ```text
   edge://flags/#edge-overlay-scrollbars-win-style
   ```
   Ubah menjadi **Enabled**, lalu klik **Restart**.

### Lapisan 2: Ekstensi `AutoHide Scrollbar` (Untuk Situs dengan Custom Scrollbar)
Beberapa situs memakai CSS scrollbar sendiri (`::-webkit-scrollbar` / `scrollbar-color`) yang mengabaikan pengaturan Windows. Gunakan ekstensi pendamping di folder `edge-scrollbar-extension`:
1. Di Microsoft Edge, buka `edge://extensions`.
2. Aktifkan **Developer mode**.
3. Klik **Load unpacked**, lalu pilih folder `edge-scrollbar-extension` di dalam proyek ini.
4. Selesai! Scrollbar di halaman maupun kontainer akan transparan dan otomatis muncul saat melakukan **scroll (`wheel`)** atau mengarahkan kursor ke **tepi kanan/bawah scrollbar**, tanpa menggeser layout halaman.
5. Klik ikon ekstensi **AutoHide Scrollbar** di toolbar jika ingin menonaktifkan fitur ini sementara secara global atau per situs.

---

## 4. Menu System Tray & Pengaturan

Klik kanan ikon **AutoHideBrowser** di System Tray (pojok kanan bawah dekat jam):
- **Active (`Ctrl+Alt+H`)**: Mengaktifkan / menjeda auto-hide.
- **Auto-Hide Top Bar**: Aktif/nonaktifkan auto-hide *address bar* & tombol *Min/Max/Close*.
- **Auto-Hide Left Bar (Vertical Tabs)**: Aktif/nonaktifkan auto-hide *vertical tabs*.
- **Hide Right & Bottom Edge Borders**: Mendorong garis tepi tipis kanan & bawah keluar layar (dengan deteksi otomatis pendekatan Windows Taskbar di bawah).
- **Hide Rounded Corners**: Menghilangkan sisa warna *rounded corner* Edge & DWM di sudut layar.
- **Smooth Slide Animation**: Animasi geser halus saat muncul/sembunyi.
- **Re-detect Bar Sizes**: Mengukur ulang tinggi/lebar bar Edge secara langsung.
- **Settings...**: Mengatur sensitivitas *hover*, jeda sembunyi (`HideDelayMs`), trim *rounded corner*/border, margin taskbar bawah, proses browser target (bisa ditambah `chrome`, `brave`, dll.), serta melihat ukuran bar yang terdeteksi otomatis. Pengaturan disimpan di `%AppData%\AutoHideBrowser\settings.ini`.
- **Restore Browser Windows**: Mengembalikan semua jendela browser ke posisi normal.
- **Start with Windows**: Menjalankan `AutoHideBrowser` otomatis saat login Windows.

---

## 5. Struktur Proyek & Build Ulang

- `app\AutoHideBrowser.exe` — Binary standalone siap pakai (`~45.5 KB`, hanya memakai DLL bawaan Windows).
- `run.bat` — Shortcut launcher untuk menjalankan `app\AutoHideBrowser.exe`.
- `edge-scrollbar-extension\` — Ekstensi Microsoft Edge (Manifest V3) untuk auto-hide scrollbar.
- `src\native\` — Source code native C++ Win32 murni + COM `IUIAutomation` event-driven (`SetWinEventHook`), zero runtime eksternal.
- `src\AutoHideBrowser\` — Source code versi C#/.NET 8 sebelumnya (arsip).

Untuk membuild ulang versi native C++ dari source (membutuhkan MSYS2 MinGW64 `g++`):
```cmd
src\native\build.bat
```
