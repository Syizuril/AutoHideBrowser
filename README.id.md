<div align="center">

# AutoHideBrowser

**Utilitas Windows ultra-ringan + ekstensi pendamping untuk auto-hide address bar, tombol window, vertical tabs, garis tepi, sudut membulat, dan scrollbar di Microsoft Edge — tanpa mode `F11` Fullscreen.**

[![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011-0078D4?style=flat-square&logo=windows)](https://github.com/Syizuril/AutoHideBrowser)
[![Language](https://img.shields.io/badge/Written%20in-C%2B%2B17%20Win32-00599C?style=flat-square&logo=cplusplus)](src/native/)
[![Binary Size](https://img.shields.io/badge/Binary%20Size-~45.5%20KB-2EA44F?style=flat-square)](app/AutoHideBrowser.exe)
[![Memory](https://img.shields.io/badge/Private%20RAM-~2.5%E2%80%933.6%20MB-2EA44F?style=flat-square)](#jejak-resource)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow?style=flat-square)](LICENSE)

[English](README.md) | [Bahasa Indonesia](README.id.md)

</div>

---

## Kenapa AutoHideBrowser?

Berbeda dengan Safari di macOS atau browser berbasis Firefox dengan Compact Mode (seperti Zen Browser), **Microsoft Edge di Windows** tidak memiliki fitur bawaan untuk auto-hide *address bar* dan tombol kontrol jendela (`Minimize / Maximize / Close`). Mode `F11` fullscreen bawaan Edge di Windows pun ikut menyembunyikan Taskbar dan tidak memunculkan *address bar* interaktif saat kursor diarahkan ke atas.

**AutoHideBrowser** memberi tampilan browser yang bersih penuh satu layar pada mode jendela normal tanpa mengorbankan Windows Taskbar maupun alur kerja mouse/keyboard:

- **Tanpa Kedipan `F11` Fullscreen:** Bekerja di jendela normal yang diposisikan ulang secara halus.
- **Tanpa Runtime Eksternal:** Ditulis dengan native C++17 Win32 + COM `IUIAutomation` (`~45.5 KB` single `.exe`), hanya memakai DLL bawaan Windows.
- **Event-Driven & Senyap Saat Idle:** Memakai `SetWinEventHook` (`EVENT_SYSTEM_FOREGROUND` & `EVENT_OBJECT_FOCUS` dengan debounce) alih-alih polling DOM, sehingga CPU turun ke `0%` saat aplikasi lain aktif.

---

## Fitur Utama

- **Auto-Hide Top Bar:** Menggeser *address bar / search bar*, tab horizontal (jika dipakai), serta tombol **Minimize / Maximize / Close** keluar layar secara halus, lalu memunculkannya saat kursor menyentuh tepi atas (`Y = 0`) atau saat menekan `Ctrl+L`, `Alt+D`, `F6`, atau `Ctrl+T`.
- **Auto-Hide Vertical Tabs:** Menggeser *sidebar* Vertical Tabs ke kiri dan memunculkannya saat kursor menyentuh tepi kiri layar (`X = 0`), dengan zona *keep-open* lebar (`280px` default) agar tab tetap terbuka saat diarahkan mouse.
- **Sadar Fokus & Popup:** Tidak pernah menutup saat mengetik di *address bar*, membuka menu (`...`), atau berinteraksi dengan popup ekstensi/bookmark; animasi juga jeda saat tombol mouse ditekan (drag tab atau seleksi teks).
- **Perapian Border & Rounded Corner:**
  - Mematikan sudut membulat Windows 11 DWM (`DWMWCP_DONOTROUND`) saat jendela dikelola dan mengembalikannya saat keluar.
  - Memotong sudut membulat internal Edge secara simetris (`3.5 DIP` otomatis berbasis DPI) agar **tidak ada titik terang di 4 pojok pada tema gelap** dan **tidak memotong header atas website** (tersedia juga opsi **Trim Top Rounded Corners** jika ingin `0px` pemotongan di atas).
- **Kompatibel dengan Auto-Hide Taskbar:** Saat Windows Taskbar di-set *auto-hide*, tepi bawah Edge otomatis mundur sementara begitu kursor mendekati tepi bawah (`8px` default) agar Taskbar tetap muncul normal.
- **Aman di Multi-Monitor:** Memakai clipping `SetWindowRgn` saat multi-monitor aktif agar bagian browser yang digeser keluar layar tidak bocor ke monitor sebelah.
- **Auto-Hide Scrollbar:** Ekstensi Manifest V3 pendamping (`edge-scrollbar-extension/`) menyembunyikan scrollbar bawaan maupun custom CSS tanpa *layout shift*, dan memunculkannya saat scroll (`scroll` / `wheel`) atau hover di tepi kanan/bawah halaman dan kontainer.

---

## Jejak Resource

Perbandingan penggunaan resource di Windows 11 (x64) antara prototipe awal `.NET 8 + WinForms + WPF` dan versi native C++17 Win32:

| Metrik | Versi C# (.NET 8 + WPF) | Versi Native C++17 Win32 |
|---|---|---|
| **Private Memory** | `106,73 MB` | **`2,47 – 3,63 MB`** |
| **Working Set RAM** | `162,12 MB` | **`12,74 – 22,26 MB`** |
| **CPU (Idle / Background)** | Polling UIA tiap `140ms` | **`0,00%`** (timer mati saat Edge tidak aktif) |
| **Ukuran Binary** | `.exe` + `.dll` + runtime `.NET 8` | **`45,5 KB`** (`46.592 bytes`, single `.exe`) |

---

## Cara Penggunaan Cepat

1. Clone repo ini atau unduh folder proyek:
   ```cmd
   git clone https://github.com/Syizuril/AutoHideBrowser.git
   ```
2. Jalankan [`app\AutoHideBrowser.exe`](app/AutoHideBrowser.exe) (atau klik dua kali [`run.bat`](run.bat)).
3. Pastikan jendela **Microsoft Edge** dalam kondisi **Maximized** (atau mencakup $\ge 85\%$ area kerja layar).
4. Arahkan kursor ke halaman web — *top bar* dan *vertical tabs* (jika aktif) akan bergeser keluar layar secara halus.
5. **Memunculkan & Kontrol:**
   - **Top Bar:** Arahkan kursor ke **tepi paling atas layar** (`Y = 0`), atau tekan `Ctrl+L` / `Alt+D` / `Ctrl+T`.
   - **Vertical Tabs:** Arahkan kursor ke **tepi paling kiri layar** (`X = 0`).
   - **Pause / Resume Kapan Saja:** Tekan **`Ctrl + Alt + H`**.

---

## Pengaturan Microsoft Edge yang Direkomendasikan

Agar tampilannya paling rapi saat dipakai bersama **AutoHideBrowser**:

1. Aktifkan **Vertical Tabs** (`Ctrl + Shift + ,` atau klik ikon menu tab di pojok kiri atas → **Turn on vertical tabs**).
2. Klik ikon **Collapse pane** (`|<`) di atas *sidebar* Vertical Tabs agar menyusut menjadi strip ikon dan otomatis melebar saat di-hover.
3. Buka `edge://settings/appearance`, lalu aktifkan **"Hide title bar while in vertical tabs"** agar tombol `Minimize / Maximize / Close` menyatu rapi di satu baris dengan *address bar*.

---

## Cara Mengaktifkan Auto-Hide Scrollbar

Agar scrollbar standar maupun scrollbar dengan custom CSS pada website ikut auto-hide dan muncul hanya saat scroll atau hover:

### Lapisan 1: Native Windows & Edge Overlay Scrollbars
1. Buka **Windows Settings → Accessibility → Visual effects**, lalu matikan (**Off**) opsi **Always show scrollbars** *(atau klik kanan ikon tray `AutoHideBrowser` → **Open Windows Scrollbar Settings**)*.
2. Di Microsoft Edge, buka:
   ```text
   edge://flags/#edge-overlay-scrollbars-win-style
   ```
   Ubah **Windows style overlay scrollbars** menjadi **Enabled**, lalu klik **Restart**.

### Lapisan 2: Ekstensi `AutoHide Scrollbar` (Untuk Situs dengan Custom Scrollbar)
Banyak situs web menimpa scrollbar bawaan dengan aturan `::-webkit-scrollbar` atau `scrollbar-color`. Pasang ekstensi Manifest V3 yang sudah disertakan:

1. Buka `edge://extensions` di Microsoft Edge.
2. Aktifkan **Developer mode**.
3. Klik **Load unpacked**, lalu pilih folder [`edge-scrollbar-extension`](edge-scrollbar-extension/).
4. Scrollbar di halaman maupun kontainer (*sidebar/chat/list*) kini transparan secara default (tanpa menggeser layout) dan muncul halus selama `1,2` detik saat melakukan scroll (`wheel` / `scroll`) atau mengarahkan kursor dalam jarak `20px` dari tepi halaman (`18px` untuk kontainer).
5. Klik ikon **AutoHide Scrollbar** di toolbar kapan saja untuk menonaktifkan secara global atau per situs.

---

## Menu System Tray & Shortcut

Klik kanan ikon **AutoHideBrowser** di System Tray Windows:

| Menu | Fungsi |
|---|---|
| **Active (`Ctrl+Alt+H`)** | Mengaktifkan atau menjeda auto-hide (bisa juga klik dua kali ikon tray) |
| **Auto-Hide Top Bar (Address + Min/Max/Close)** | Aktif/nonaktifkan auto-hide bar atas |
| **Auto-Hide Left Bar (Vertical Tabs)** | Aktif/nonaktifkan auto-hide *vertical tabs* |
| **Hide Right & Bottom Edge Borders** | Mendorong garis tepi kanan & bawah Edge keluar layar |
| **Hide Rounded Corners** | Mematikan sudut membulat DWM & memotong sudut membulat viewport |
| **Trim Top Rounded Corners** | Aktif/nonaktifkan pemotongan sudut di sisi atas (matikan untuk `0px` crop atas) |
| **Smooth Slide Animation** | Aktif/nonaktifkan animasi geser halus |
| **Re-detect Bar Sizes** | Mengukur ulang tinggi/lebar toolbar dan sidebar Edge secara langsung |
| **Settings...** | Membuka jendela pengaturan dan melihat ukuran chrome yang terdeteksi langsung |
| **Restore Browser Windows** | Mengembalikan semua jendela browser ke kondisi normal |
| **Open Windows Scrollbar Settings** | Membuka langsung halaman Visual Effects Windows |
| **Start with Windows** | Menambah/menghapus autostart di `HKCU\Software\Microsoft\Windows\CurrentVersion\Run` |
| **Exit** | Mengembalikan semua jendela browser dengan bersih dan keluar |

---

## Konfigurasi (`settings.ini`)

Pengaturan disimpan otomatis di `%AppData%\AutoHideBrowser\settings.ini` (section `[Settings]`):

| Key | Default | Rentang / Tipe | Keterangan |
|---|---|---|---|
| `Enabled` | `1` | `0` / `1` | Status aktif utama (`Ctrl+Alt+H`) |
| `AutoHideTop` | `1` | `0` / `1` | Auto-hide bar atas (*address bar* + tombol window) |
| `AutoHideLeft` | `1` | `0` / `1` | Auto-hide *sidebar* Vertical Tabs |
| `HideEdgeBorders` | `1` | `0` / `1` | Dorong garis tepi kanan & bawah keluar layar |
| `HideRoundedCorners` | `1` | `0` / `1` | Matikan sudut membulat DWM & trim sudut viewport |
| `HideTopRoundedCorners` | `1` | `0` / `1` | Terapkan trim sudut pada tepi atas (`0` = tanpa crop atas) |
| `SmoothAnimation` | `1` | `0` / `1` | Animasi geser halus |
| `AutoDetectChromeSize` | `1` | `0` / `1` | Deteksi ukuran bar Edge otomatis via UI Automation |
| `AnimationDurationMs` | `140` | `40 – 600` | Durasi animasi geser (milidetik) |
| `ManualTopOffsetPx` | `0` | `0 – 300` | Tinggi bar atas manual dalam piksel (`0` = otomatis) |
| `ManualLeftOffsetPx` | `0` | `0 – 200` | Lebar *vertical tabs* manual dalam piksel (`0` = otomatis) |
| `RoundedCornerTrimPx` | `0` | `0 – 24` | Override trim sudut manual dalam piksel (`0` = `3.5 DIP` otomatis) |
| `MinRightBorderBleedPx` | `2` | `0 – 40` | Trim garis tepi kanan minimal dalam piksel |
| `MinBottomBorderBleedPx` | `2` | `0 – 40` | Trim garis tepi bawah minimal dalam piksel |
| `TaskbarHoverApproachPx` | `8` | `2 – 24` | Jarak dari tepi bawah untuk memundurkan Edge saat mendekati Taskbar |
| `HoverTriggerPx` | `3` | `1 – 24` | Sensitivitas tepi atas/kiri untuk memunculkan bar (piksel) |
| `HideDelayMs` | `350` | `50 – 3000` | Jeda sebelum bersembunyi setelah kursor meninggalkan bar |
| `TopKeepOpenExtraPx` | `28` | `0 – 150` | Buffer tambahan di bawah bar atas saat terbuka |
| `LeftExpandedKeepOpenPx` | `280` | `120 – 600` | Zona kiri *keep-open* saat *vertical tabs* melebar |
| `BottomTaskbarMarginPx` | `2` | `0 – 24` | Margin bawah yang ditarik mundur saat mendekati auto-hide Taskbar |
| `TargetProcesses` | `msedge` | Dipisah koma | Daftar proses browser target (mis. `msedge, chrome, brave`) |

---

## Cara Kerja Teknis

1. **Reposisi Borderless (`SWP_NOSENDCHANGING`):** Saat jendela browser dalam kondisi maximized (atau mencakup $\ge 85\%$ area kerja), `AutoHideBrowser` mengembalikannya dari status maximize lalu memanggil `SetWindowPos` dengan `SWP_NOSENDCHANGING` (serta kompensasi extended frame DWM) agar ukuran jendela bisa melewati batas `SM_CYMAXTRACK` dan mendorong toolbar keluar layar tanpa mengecilkan area halaman.
2. **Deteksi UIA Terpangkas Geometri:** Alih-alih memindai seluruh DOM halaman web, `UiaHelper` menjalankan DFS terpangkas geometri pada elemen kontainer (`Window`, `Pane`, `Group`, `Custom`) hingga kedalaman `24` (maks. `300` node, biasanya hanya `~22` node yang dikunjungi), dan langsung berhenti di `UIA_DocumentControlTypeId` untuk mengukur dimensi chrome atas, kiri, kanan, dan bawah.
3. **Geometri Sudut Simetris:** Sudut membulat internal viewport Edge memiliki radius $R \approx 8\text{ DIP}$. Karena lengkungan sudut hanya menonjol secara diagonal sebesar $R(1 - \frac{\sqrt{2}}{2}) \approx 2.34\text{ DIP}$, dorongan simetris `3.5 DIP` di keempat sisi menghilangkan seluruh piksel sudut terang keluar layar tanpa memotong header website maupun mengganggu scrollbar.

---

## Build dari Source

### Prasyarat
- [MSYS2](https://www.msys2.org/) dengan paket `mingw-w64-x86_64-gcc` (`C:\msys64\mingw64\bin\g++.exe`)

### Perintah Build
```cmd
src\native\build.bat
```
Output berupa binary standalone `app\AutoHideBrowser.exe` yang dikompilasi dengan `-std=c++17 -Os -s -Wall -Wextra -fno-exceptions -fno-rtti` dan hanya menautkan library bawaan Windows.

---

## Pemecahan Masalah & FAQ

- **Vertical tabs belum sembunyi setelah baru diaktifkan:** Klik kanan ikon tray → **Re-detect Bar Sizes**, lalu arahkan kursor ke area halaman web (`X > 280px`).
- **Header atas website tertentu terasa masih sedikit terpotong:** Klik kanan ikon tray dan matikan **Trim Top Rounded Corners**, atau atur `RoundedCornerTrimPx` di **Settings...**.
- **Edge tidak otomatis dikelola:** Pastikan jendela Edge **Maximized** (atau $\ge 85\%$ layar) dan tidak sedang dalam mode `F11` fullscreen.
- **Auto-hide berhenti setelah jendela Edge digeser/diubah ukuran manual:** Ini disengaja agar `AutoHideBrowser` tidak melawan penempatan manual. Maximize ulang Edge atau klik **Restore Browser Windows** di menu tray untuk menempelkannya lagi.

---

## Kontribusi

Kontribusi, laporan bug, dan ide fitur sangat diterima! Silakan baca [`CONTRIBUTING.md`](CONTRIBUTING.md) sebelum mengirim pull request.

## Lisensi

Dirilis di bawah [Lisensi MIT](LICENSE).
