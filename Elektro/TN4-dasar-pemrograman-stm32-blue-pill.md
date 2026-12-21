# Dasar Pemrograman STM32 Blue Pill

## 1. Pendahuluan

Catatan ini membahas alur kerja (*workflow*) dalam pembuatan *firmware* untuk mikrokontroler STM32, contohnya Blue Pill. Mulai dari konfigurasi perangkat keras hingga pengujian program. Contoh yang akan dibuat adalah pengendalian LED dan komunikasi serial UART, untuk mempelajari dua pendekatan dan framework pemrogramman periferal yang umum digunakan dalam STM32, yakni *Hardware Abstraction Layer* (HAL) yang menyediakan fungsi-fungsi untuk menjalankan operasi seperti mengirim satu blok data, dan *Low-Layer* (LL) memberi kendali lebih langsung atas register periferal.

Alur kerja dimulai dengan mengatur pin, sumber *clock*, dan periferal di STM32CubeMX. Konfigurasi disimpan dalam berkas `.ioc` dan digunakan untuk menghasilkan kode inisialisasi. Kode aplikasi kemudian dikembangkan dan dikompilasi menggunakan STM32CubeIDE atau Visual Studio Code dengan ekstensi STM32CubeIDE. Setelah *firmware* ditulis ke memori *flash*, fungsi program diperiksa melalui pengamatan kedipan LED dan penelusuran eksekusi dengan *debugger*. Penambahan UART pada proyek yang sama memperlihatkan cara memperbarui konfigurasi dan menghasilkan ulang kode inisialisasi tanpa kehilangan kode aplikasi.

Contoh yang digunakan mengasumsikan menggunakan Blue-Pill dengan kristal 8 MHz dan LED Active-Low pada PC13. Periksa penandaan komponen dan skema papan sebelum mengikuti konfigurasi ini.

```mermaid
flowchart LR
 A["CubeMX • .ioc"] --> B["Kode C, startup, linker script"]
 B --> C["CubeIDE • Eclipse"]
 B --> D["VS Code • CMake"]
 C --> E["Firmware .elf"]
 D --> E
 E --> F["ST-LINK → SWD → Blue Pill"]
 F --> G["Reset → uji LED PC13"]
```

## 2. CubeMX

### 2.1 Siapkan perangkat lunak dan probe

Metode paling mudah dan murah dalam menghubungkan STM32 dengan komputer untuk memprogram ataupun debugging adalah dengan menggunakan Clone ST-Link V2 yang banyak beredar murah di pasaran. 

Pasang [STM32CubeMX](https://www.st.com/en/development-tools/stm32cubemx.html) dan paket **STM32Cube MCU Package for STM32F1** melalui Help → Manage embedded software packages atau saat diminta generator. Pilih salah satu IDE di bawah. Gunakan [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) untuk menguji koneksi secara terpisah.

Matikan catu dan hubungkan berdasarkan nama sinyal (SWCLK, SWDIO, 3v3, dan GND antara ST-Link dengan STM32). Contoh untuk Blue-Pill:

![](/Elektro/Resources/STM32/71-000.png)


### 2.2 Buat proyek dari MCU

1. File → New Project → MCU/MPU Selector. Cari **STM32F103C8T6**, pilih LQFP48, lalu Start Project. Pemilihan MCU menghindari asumsi rangkaian papan evaluasi ST.
2. System Core → SYS → Debug → **Serial Wire**. Periksa alokasi PA13 dan PA14.
3. Klik PC13 → GPIO_Output. Beri User Label **LED**. Di System Core → GPIO pilih Output Push Pull, Low speed, No pull, level awal High. Pada papan aktif rendah, LED menyala saat pin ditarik ke 0.

![Periksa part number dan kemasan di MCU Selector.](Resources/STM32/72-000.png)

*Periksa part number dan kemasan di MCU Selector.*

![Panel kiri memilih periferal. Gambar IC menunjukkan pemakaian pin.](Resources/STM32/79-000.png)

*Panel kiri memilih periferal. Gambar IC menunjukkan pemakaian pin.*

![Periksa konflik pin setiap kali menambahkan fungsi.](Resources/STM32/90-001.png)

*Periksa konflik pin setiap kali menambahkan fungsi.*

![Label LED pada GPIO menghasilkan LED_Pin dan LED_GPIO_Port.](Resources/STM32/106-000.png)

*Label LED pada GPIO menghasilkan LED_Pin dan LED_GPIO_Port.*

> Tangkapan layar © STMicroelectronics. Nomor berkas menunjukkan halaman [UM1718, STM32CubeMX](https://www.st.com/resource/en/user_manual/um1718-stm32cubemx-for-stm32-configuration-and-initialization-c-code-generation-stmicroelectronics.pdf) atau, dengan awalan i, [UM2609, STM32CubeIDE](https://www.st.com/resource/en/user_manual/um2609-stm32cubeide-user-guide-stmicroelectronics.pdf). Beberapa gambar memakai keluarga lain. Ikuti gambar untuk navigasi dan tabel di sini untuk F103.

### 2.3 Atur clock

Untuk uji awal tanpa kristal terverifikasi, pertahankan HSI 8 MHz. Untuk perhitungan selanjutnya pilih RCC → High Speed Clock → Crystal/Ceramic Resonator, masukkan 8 MHz di Clock Configuration dan pilih PLLCLK sebagai sumber sistem.

| Jalur | Pengaturan | Hasil |
|---|---|---|
| HSE → PLL | 8 MHz × 9 | SYSCLK 72 MHz |
| AHB | /1 | HCLK 72 MHz |
| APB1 | /2 | PCLK1 36 MHz, TIM3 72 MHz |
| APB2 | /1 | PCLK2 72 MHz untuk SPI1 |
| ADC | PCLK2 /6 | 12 MHz, di bawah batas 14 MHz |

Pada F103, timer menerima dua kali PCLK bila pembagi APB lebih dari satu. Menghitung periode TIM3 langsung dari 36 MHz akan memberi kesalahan faktor dua. Lihat [datasheet F103x8](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf) dan [RM0008, bagian RCC](https://www.st.com/resource/en/reference_manual/cd00171190.pdf).

![Telusuri jalur sumber clock sampai bus periferal.](Resources/STM32/179-000.png)

*Telusuri jalur sumber clock sampai bus periferal.*

![Periksa kotak merah dan baca kembali frekuensi akhir setelah resolusi otomatis.](Resources/STM32/180-000.png)

*Periksa kotak merah dan baca kembali frekuensi akhir setelah resolusi otomatis.*

### 2.4 Simpan dan hasilkan proyek

Di Project Manager → Project, beri nama **BluePillZ**, tentukan lokasi dan periksa jalur akhir. Pilih **STM32CubeIDE** untuk Eclipse atau **CMake** untuk VS Code. Gunakan satu format utama per direktori kerja.

![Nama proyek, lokasi dan pilihan toolchain.](Resources/STM32/189-000.png)

*Nama proyek, lokasi dan pilihan toolchain.*

Di Code Generator aktifkan **Keep User Code when re-generating** dan pembuatan pasangan .c/.h per periferal. Salin pustaka yang diperlukan ke proyek agar build tidak bergantung pada lokasi paket di komputer pembuat.

![Opsi penyimpanan kode dan pengelompokan berkas.](Resources/STM32/195-000.png)

*Opsi penyimpanan kode dan pengelompokan berkas.*

Di Advanced Settings gunakan HAL dahulu. Periksa urutan inisialisasi. Simpan .ioc, klik **Generate Code** dan tunggu sampai berhasil.

![Pemilihan driver dan urutan pemanggilan fungsi.](Resources/STM32/199-000.png)

*Pemilihan driver dan urutan pemanggilan fungsi.*

| Berkas | Yang perlu diperiksa |
|---|---|
| BluePillZ.ioc | Pin, clock, middleware, driver dan generator |
| Core/Src/main.c | HAL_Init, SystemClock_Config, MX_*_Init dan loop utama |
| Core/Inc/main.h | Nama pin dan deklarasi umum |
| Core/Src/gpio.c, spi.c | Konfigurasi, handle dan fungsi init bila dipisah |
| stm32f1xx_hal_msp.c atau fungsi MSP di modul periferal | Clock periferal, alternate function, DMA dan NVIC |
| stm32f1xx_it.c | Handler interupsi |
| Drivers/CMSIS | Definisi register dan inti Cortex-M3 |
| Drivers/STM32F1xx_HAL_Driver | Implementasi HAL dan header LL |
| startup_*.s dan *.ld | Vektor, reset dan peta memori. Periksa 64 KiB flash serta 20 KiB RAM untuk C8 |

## 3. CubeIDE

Pasang [STM32CubeIDE](https://www.st.com/en/development-tools/stm32cubeide.html). Sejak [versi 2.0](https://community.st.com/stm32-mpus-software-development-tools-138/stm32cubeide-2-0-0-released-159562), jalankan CubeMX terpisah. Pada 1.x editor .ioc dapat tersedia langsung di IDE.

1. Pilih workspace. Gunakan Open Project dari CubeMX atau File → Import → General → Existing Projects into Workspace. Pilih direktori yang memuat .project. Hindari menyalin proyek ke workspace agar CubeMX dan IDE menyunting sumber yang sama.
2. Pilih konfigurasi Debug, lalu Project → Build Project. Baca kesalahan pertama di Console. Pastikan ELF terbentuk.
3. Tambahkan contoh LED di bagian HAL dan build ulang. Klik kanan proyek → Debug As → STM32 C/C++ Application. Periksa ELF, ST-LINK dan SWD. Mulai debug.

![Pastikan proyek yang dicentang sesuai folder hasil generasi.](Resources/STM32/i53-000.png)

*Pastikan proyek yang dicentang sesuai folder hasil generasi.*

![Tab debugger untuk koneksi target.](Resources/STM32/i148-000.png)

*Tab debugger untuk koneksi target.*

Saat berhenti di main, pasang breakpoint pada baris toggle. Resume (F8), lalu Step Over (F6). Amati perubahan bit 13 GPIOC_ODR. Hapus breakpoint dan lanjutkan agar LED berkedip bebas. Akhiri sesi lalu tekan reset untuk menguji boot mandiri.

![Perspektif debug dan inspeksi variabel.](Resources/STM32/i10-000.png)

*Perspektif debug dan inspeksi variabel.*

## 4. VS Code

Pasang VS Code dan ekstensi resmi **STM32CubeIDE for Visual Studio Code** dari STMicroelectronics. Ikuti [panduan instalasi ST](https://dev.st.com/stm32cube-docs/stm32cubeide-vscode/latest/en/docs/markup/getting_started/installation.html). Pastikan CMake Tools, Ninja, Arm GNU Toolchain dan ST-LINK GDB server tersedia dalam lingkungan ekstensi.

1. File → Open Folder pada folder yang berisi CMakeLists.txt dan CMakePresets.json. Jika hanya ada .project dan .cproject, buat keluaran CMake dari salinan proyek terlebih dahulu.
2. Terima permintaan setup ekstensi. Jika terlewat, buka panel STM32 dan jalankan **Set Up STM32Cube project(s)**. Pilih STM32F103C8, GCC dan proyek utama bila diminta. Simpan.
3. Jalankan **CMake: Select Configure Preset** → Debug, lalu **CMake: Configure** dan **CMake: Build**. Configure menyiapkan aturan build. Build mengompilasi dan menautkan ELF.
4. Pilih target ELF BluePillZ, buka Run and Debug, pilih konfigurasi STM32 dengan ST-LINK/SWD, lalu F5. Gunakan F9 untuk breakpoint dan F10 untuk Step Over. Periksa log GDB server jika target tidak berhenti di main.

[Galeri resmi langkah demi langkah](https://dev.st.com/stm32cube-docs/stm32cubeide-vscode/latest/en/docs/markup/getting_started/first_project_creation.html) memperlihatkan preset, notifikasi setup, pemilihan perangkat dan log konfigurasi.

Uji dari terminal yang memiliki toolchain pada PATH. Sesuaikan nama preset dan direktori dengan keluaran lokal.

```sh
cmake --list-presets
cmake --preset Debug
cmake --build build/Debug
arm-none-eabi-size build/Debug/BluePillZ.elf
```

Untuk menambahkan Core/Src/app.c sendiri, masukkan ke blok sumber pengguna di CMakeLists.txt utama setelah target dibuat. Hindari mengubah daftar hasil generator di cmake/stm32cubemx. Pada Eclipse, refresh proyek dan pastikan berkas ikut dikompilasi.

```cmake
target_sources(${CMAKE_PROJECT_NAME} PRIVATE Core/Src/app.c)
```

## 5. Flashing

Flashing adalah proses menulis firmware ke memori nonvolatil MCU. **Untuk pengembangan sehari-hari, gunakan ST-LINK melalui SWD** agar satu kabel probe dapat digunakan untuk pemrograman dan debugging. Jika hanya tersedia adaptor USB–UART, gunakan bootloader bawaan ROM.

| Alat | Peran | Kapan dipakai |
|---|---|---|
| ST-LINK/V2 atau STLINK-V3 | Probe USB ke SWD | Flash, breakpoint, inspeksi RAM dan register |
| USB–UART 3,3 V, misalnya CP2102 atau CH340 | Penghubung komputer ke USART1 | Flash lewat bootloader ROM tanpa probe debug |
| STM32CubeProgrammer | Aplikasi grafis dan CLI untuk membaca, menulis dan memverifikasi flash | Pengujian koneksi, pemrograman berkas jadi atau otomatisasi |
| CubeIDE atau VS Code dengan ekstensi STM32 | Menjalankan build dan sesi debugger | Siklus edit → build → flash → uji |

### 5.1 Pilih firmware yang tepat

Setelah build sukses, cari BluePillZ.elf di Debug/ untuk proyek Eclipse atau build/Debug/ untuk contoh CMake. Periksa waktu modifikasi agar tidak memprogram hasil build lama. **Penulisan dapat mengganti firmware lama.** Cadangkan isi flash yang masih diperlukan sebelum melanjutkan.

| Format | Alamat tujuan |
|---|---|
| .elf | Segmen sudah memuat alamat. Simbol juga dapat digunakan debugger |
| .hex | Alamat tercantum dalam rekaman Intel HEX |
| .bin | Data mentah. Masukkan alamat awal sesuai bagian FLASH pada linker script |

Untuk proyek standar F103C8 tanpa bootloader tambahan, FLASH biasanya dimulai di **0x08000000**. Jika linker memakai offset, ikuti alamat sebenarnya. Bila diperlukan, buat BIN dari ELF dengan GNU Arm Toolchain.

```sh
arm-none-eabi-objcopy -O binary build/Debug/BluePillZ.elf BluePillZ.bin
```

### 5.2 ST-LINK melalui SWD

1. Pasang CubeProgrammer. Di Windows pasang [driver ST-LINK](https://www.st.com/en/development-tools/stsw-link009.html) bila probe belum dikenali. Di Linux pasang aturan udev ST-LINK dari paket ST sesuai petunjuk instalasi, muat ulang aturan lalu cabut dan sambungkan kembali probe. Gunakan kabel USB data.
2. Ikuti [tabel sambungan SWD](#2-cubemx). Pertahankan BOOT0 = 0. Nyalakan papan dan hentikan sesi debug IDE yang masih memakai probe.
3. Di CubeProgrammer pilih **ST-LINK**, refresh daftar probe, pilih nomor seri yang sesuai, Port **SWD**, Mode **Normal** dan frekuensi sekitar 1 MHz jika tersedia. Klik **Connect**. Cocokkan identitas target dan kapasitas flash sebelum menulis.

![Panel ST-LINK dengan pilihan probe dan antarmuka SWD](Resources/STM32/p26-000.png)

4. Buka **Erasing & Programming**, pilih berkas, lalu aktifkan **Verify programming**. Untuk BIN isi alamat awal. Biarkan penghapusan halaman yang diperlukan berjalan otomatis. Hindari Full chip erase untuk pembaruan biasa.
5. Klik **Start Programming**. Tunggu sampai log menyatakan pemrograman dan verifikasi berhasil. Disconnect, lalu tekan reset. Dengan contoh LED 250 ms, satu siklus nyala–padam berlangsung 500 ms.
6. Matikan dan nyalakan kembali papan tanpa sesi debug. Verifikasi memeriksa isi memori, sedangkan uji setelah daya diputus memeriksa apakah program dapat mulai sendiri.

![Pemilihan firmware dan opsi verifikasi pada Erasing & Programming](Resources/STM32/p37-000.png)

**Dari IDE** — setelah koneksi SWD terbukti bekerja, tutup koneksi CubeProgrammer. Di CubeIDE pilih Debug As → STM32 C/C++ Application. Di VS Code pilih konfigurasi launch STM32 dan F5. Pastikan konfigurasi memuat ELF terbaru ke flash dan opsi download aktif. Mode attach hanya menyambungkan debugger ke program yang sudah berjalan. Jika berhenti di main, tekan Resume untuk menjalankan loop.

**Dari terminal** — tambahkan direktori bin CubeProgrammer ke PATH. Perintah kedua menulis ELF, memverifikasi hasil dan mereset MCU. Gunakan ketika hanya probe tujuan yang terhubung.

```sh
STM32_Programmer_CLI -l stlink
STM32_Programmer_CLI -c port=SWD -w build/Debug/BluePillZ.elf -v -rst
```

### 5.3 USB–UART melalui bootloader bawaan

Pada STM32F103C8, bootloader pabrik menggunakan USART1. Konektor USB Blue Pill tidak langsung menyediakan DFU bawaan. Papan yang sudah dipasangi bootloader USB khusus dapat memiliki tata letak flash berbeda. Lihat [AN2606, bagian STM32F10xxx](https://www.st.com/resource/en/application_note/an2606-introduction-to-system-memory-boot-mode-stmicroelectronics.pdf).

1. Pastikan adaptor menggunakan **level logika 3,3 V**. Pasang driver sesuai chip jika port serial belum muncul. Dengan daya mati, sambungkan TX adaptor → PA10 (RX), RX adaptor → PA9 (TX) dan GND → GND. Biarkan VCC adaptor terlepas bila papan mendapat daya dari USB.
2. Atur **BOOT0 = 1 dan BOOT1/PB2 = 0**, lalu nyalakan papan atau tekan reset. MCU membaca pin boot saat reset. Konfigurasi USART dari aplikasi tidak diperlukan untuk masuk ke ROM.
3. Tutup serial monitor. Di CubeProgrammer pilih **UART**, refresh port lalu pilih COM yang sesuai di Windows atau perangkat seperti /dev/ttyUSB0 di Linux. Mulai dengan 115200 baud, 8 data bit, parity Even, 1 stop bit, tanpa flow control. Klik Connect.
4. Ikuti langkah Erasing & Programming dan Verify di atas. Setelah sukses, Disconnect, **kembalikan BOOT0 ke 0** lalu tekan reset. Jika BOOT0 tetap tinggi, MCU akan kembali menunggu perintah bootloader.
5. Untuk latihan UART aplikasi di bagian HAL, buka terminal dengan **8N1** setelah reset. Bootloader menggunakan **8E1**.

![Panel UART untuk memilih port, baud rate dan parity](Resources/STM32/p29-000.png)

Ketiga gambar CubeProgrammer © STMicroelectronics, [UM2237, hlm. 26, 37 dan 29](https://www.st.com/resource/en/user_manual/dm00403500-stm32cubeprogrammer-software-description-stmicroelectronics.pdf). Gunakan parameter F103 di atas jika contoh gambar menampilkan target lain.

### 5.4 Diagnosis koneksi

| Gejala | Langkah pemeriksaan |
|---|---|
| Probe tidak muncul | Periksa kabel data, driver atau izin udev dan aplikasi lain yang memakai probe |
| Probe terbaca tetapi target tidak terdeteksi | Periksa catu, GND, SWDIO dan SWCLK. Turunkan frekuensi SWD. Jika firmware mengubah pin debug, hubungkan NRST dan coba Under Reset dengan hardware reset |
| Bootloader UART tidak merespons | Periksa TX/RX silang, port, parity dan kedua pin boot. Reset sebelum Connect |
| Verify berhasil tetapi LED diam | Periksa BOOT0, alamat BIN, polaritas LED dan apakah debugger berhenti di main. Pasang breakpoint pada Error_Handler untuk memeriksa kegagalan clock |

## 6. Regenerasi

**Latihan** — tambahkan USART1 setelah LED berhasil. Pastikan LED tetap bekerja setelah konfigurasi berubah.

1. Hentikan debug, simpan editor, build dan catat versi CubeMX serta paket F1. Periksa git status dan buat commit awal. Sertakan .ioc, sumber, startup, linker dan konfigurasi build. Abaikan hasil build dan metadata workspace.
2. Buka **.ioc yang sudah ada** melalui File → Open Project. Periksa lokasi output dan toolchain. Jika muncul migrasi, gunakan versi semula untuk mereproduksi eksperimen atau uji migrasi di branch terpisah. Tanpa .ioc, pulihkan dari Git atau susun ulang konfigurasi di direktori baru dan bandingkan sumber secara manual.
3. Aktifkan USART1 Asynchronous pada PA9 dan PA10 sesuai contoh UART polling di bagian HAL. Tinjau SWD, pin LED, clock, DMA, NVIC dan driver. Simpan lalu Generate Code kembali.
4. Muat ulang berkas dari disk. Di Eclipse gunakan Refresh, di VS Code jalankan Configure lagi. Periksa git diff dan git status. Cari perubahan tak terduga pada SystemClock_Config, urutan init, IRQ dan daftar sumber.
5. Clean build, flash, periksa LED dan periksa pesan UART. Simpan perubahan konfigurasi bersama hasil generasinya. Jika kode hilang, pulihkan potongan dari commit awal ke modul sendiri atau blok yang sesuai.

### 6.1 Batas penyuntingan

Pada berkas hasil generator, tulis hanya **di antara pasangan penanda yang sudah ada**. Jangan mengganti nama, memindahkan atau menggandakan penanda. Komentar serupa buatan sendiri tidak menjamin kode dipertahankan. Hindari formatter yang mengubah penanda dan modifikasi langsung pada Drivers.

| Blok di main.c | Isi |
|---|---|
| Includes | Header aplikasi |
| PV / PFP | Variabel privat / prototipe fungsi |
| 0 | Definisi fungsi sebelum main |
| 2 | Mulai aplikasi setelah semua MX_*_Init |
| 3 | Pekerjaan berulang di dalam while |
| 4 | Callback atau fungsi setelah main |

```c
/* USER CODE BEGIN Includes */
#include "app.h"
/* USER CODE END Includes */

/* USER CODE BEGIN 2 */
App_Init();
/* USER CODE END 2 */

/* USER CODE BEGIN 3 */
App_Process();
/* USER CODE END 3 */
```

Ketiga potongan berada di lokasi berbeda. Terapkan pola ini setelah membuat app.h dan app.c serta memasukkannya ke build. Untuk latihan singkat berikut, masukkan isi contoh langsung pada blok yang disebutkan.

## 7. HAL

**Hardware Abstraction Layer** menyediakan operasi seperti mengirim satu buffer atau memulai konversi. Pada STM32CubeF1, handle seperti hspi1 menyimpan alamat register di Instance, parameter di Init, serta status, penghitung transfer dan hubungan dengan DMA. GPIO lebih sederhana dan langsung memakai port serta mask pin.

Saat reset, startup menyiapkan lingkungan C dan memanggil main. HAL_Init menyiapkan layanan dasar termasuk tick, SystemClock_Config mengatur sumber clock, lalu MX_GPIO_Init dan MX_SPI1_Init mengonfigurasi periferal. HAL_SPI_Init dapat memanggil HAL_SPI_MspInit untuk menyiapkan sumber daya perangkat keras. **Init belum tentu memulai operasi**. Timer, misalnya, biasanya masih memerlukan fungsi Start.

### 7.1 LED dengan Delay *Blocking* dan *Non-Blocking*

Masukkan dua baris ini di blok 3. Satu periode lengkap memerlukan dua perubahan, sehingga interval 250 ms menghasilkan 2 Hz.

```c
HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
HAL_Delay(250); // Fungsi delay melakukan blocking dengan membuang-buang siklus clock sebagai delay
```

Saat menambahkan komunikasi, ganti kedua baris dengan contoh berikut. Selisih unsigned tetap bekerja saat tick 32 bit kembali ke nol. Loop dapat melayani pekerjaan lain di antara dua perubahan LED.

```c
static uint32_t last_ms;
uint32_t now = HAL_GetTick();
if ((uint32_t)(now - last_ms) >= 250U) { 
    // Cara ini disebut polling atau sampling. Disebut Non-Blocking karena bila belum waktunya maka CPU bebas memproses instruksi atau blok program lainnya
    last_ms = now;
    HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
}
```

### 7.2 Polling, interupsi dan DMA

| Mode | Yang terjadi setelah pemanggilan | Contoh penggunaan |
|---|---|---|
| Polling | CPU menunggu selesai atau timeout | Pesan awal UART |
| Interrupt, akhiran _IT | ISR melayani periferal dan memanggil callback | Perintah UART pendek |
| DMA, akhiran _DMA | Pengendali DMA memindahkan data, CPU menangani batas blok | Pengiriman buffer UART |

Periksa hasil fungsi yang mengembalikan HAL_StatusTypeDef. HAL_OK pada operasi asinkron berarti permintaan diterima. HAL_BUSY berarti operasi sebelumnya perlu diperiksa. HAL_TIMEOUT berarti batas tunggu tercapai. Untuk HAL_ERROR, baca kode spesifik seperti HAL_SPI_GetError(&hspi1). Timeout berbasis tick memerlukan tick yang terus berjalan. Hindari HAL_Delay dan operasi blocking di ISR.

![Menambahkan permintaan DMA pada periferal](Resources/STM32/108-000.png)

![Pilihan arah transfer dan mode DMA](Resources/STM32/109-000.png)

*Untuk UART TX, pilih permintaan USART1_TX, arah Memory to Peripheral, mode Normal dan lebar Byte. Aktifkan increment memori agar setiap transfer mengambil byte berikutnya. Alamat register periferal tetap. Untuk HAL UART DMA TX, aktifkan IRQ kanal DMA dan USART1 agar penyelesaian transmisi dapat diproses.*

**Contoh UART polling** — aktifkan USART1 Asynchronous, PA9 TX dan PA10 RX, 115200 baud, 8N1. Sambungkan TX ke RX adaptor USB-UART berlogika 3,3 V dan samakan GND. Setelah regenerasi, masukkan di blok 2.

```c
static uint8_t msg[] = "BluePillZ ready\r\n";
if (HAL_UART_Transmit(&huart1, msg, sizeof msg - 1U, 50U) != HAL_OK)
    Error_Handler();
```

**Contoh UART interrupt** — aktifkan USART1 global interrupt di NVIC. Letakkan rx dan ready di PV, panggilan Receive_IT di blok 2, callback di blok 4 dan bagian if di blok 3.

```c
/* PV */
static uint8_t rx;
static volatile uint8_t ready;

/* 2 */
if (HAL_UART_Receive_IT(&huart1, &rx, 1) != HAL_OK) Error_Handler();

/* 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *h)
{
    if (h->Instance == USART1) ready = 1;
}

/* 3 */
if (ready) {
    uint8_t command = rx;
    ready = 0;
    if (HAL_UART_Receive_IT(&huart1, &rx, 1) != HAL_OK) Error_Handler();
    if (command == 'L') HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
}
```

Kirim satu huruf L tanpa newline. USART1_IRQHandler harus meneruskan kejadian ke HAL_UART_IRQHandler. Implementasi callback aplikasi menggantikan fungsi weak bawaan. Buffer harus tetap hidup sampai transfer selesai. Contoh ini dapat kehilangan byte sebelum penerimaan diaktifkan lagi. Untuk aliran kontinu gunakan buffer cincin dan tangani overrun.

![Tab konfigurasi GPIO, DMA dan NVIC berada di panel periferal.](Resources/STM32/99-000.png)

*Tab konfigurasi GPIO, DMA dan NVIC berada di panel periferal.*

![Periksa sumber interupsi yang aktif dan prioritasnya.](Resources/STM32/113-000.png)

*Periksa sumber interupsi yang aktif dan prioritasnya.*

## 8. LL

**Low-Layer** menyediakan fungsi yang dekat dengan operasi register. Banyak fungsi berupa static inline di header. Kompiler dapat menghilangkan biaya pemanggilan fungsi. Aplikasi bertanggung jawab atas urutan operasi, flag, timeout dan status transaksi. Periksa [UM1850](https://www.st.com/content/ccc/resource/technical/document/user_manual/72/52/cc/53/05/e3/4c/98/DM00154093.pdf/files/DM00154093.pdf/jcr%3Acontent/translations/en.DM00154093.pdf) dan [sumber driver STM32F1](https://github.com/STMicroelectronics/stm32f1xx-hal-driver) sesuai versi paket.

Di Project Manager → Advanced Settings pilih LL pada periferal yang mendukungnya, lalu regenerasi. Periksa header stm32f1xx_ll_*.h. Fungsi inisialisasi berbasis struktur seperti LL_GPIO_Init umumnya memerlukan USE_FULL_LL_DRIVER dan berkas .c terkait. Akses inline sederhana hanya memerlukan definisi perangkat dan header yang sesuai.

| Tugas | HAL | LL |
|---|---|---|
| Mengubah pin | HAL_GPIO_WritePin | LL_GPIO_SetOutputPin / ResetOutputPin |
| Mengirim buffer | HAL_SPI_Transmit | Tunggu TXE, tulis data, urus RX dan BSY |
| Interupsi | Handler HAL memanggil callback | Aplikasi memeriksa sumber dan menghapus flag |
| Status | Handle dan kode hasil | Register dan status yang disimpan aplikasi |
| Pemilihan | Prototipe dan transaksi kompleks | Kontrol urutan dan pengukuran waktu yang ketat |

### 8.1 Contoh 1 — GPIO yang sudah dikonfigurasi

Tambahkan header stm32f1xx_ll_gpio.h di Includes. Coba satu operasi setiap kali melalui debugger. Dua baris pertama yang dieksekusi berurutan terlalu cepat untuk terlihat oleh mata.

```c
LL_GPIO_ResetOutputPin(GPIOC, LL_GPIO_PIN_13);  // menyala
LL_GPIO_SetOutputPin(GPIOC, LL_GPIO_PIN_13);    // padam
LL_GPIO_TogglePin(GPIOC, LL_GPIO_PIN_13);
```

Set dan reset menulis mask pin secara langsung. Toggle perlu membaca keadaan sebelumnya. Hindari dua konteks yang bersamaan mengubah pin yang sama. Untuk menginisialisasi sendiri pada eksperimen terpisah tanpa MX_GPIO_Init untuk PC13, tambahkan juga stm32f1xx_ll_bus.h.

```c
LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_GPIOC);
LL_GPIO_SetOutputPin(GPIOC, LL_GPIO_PIN_13);
LL_GPIO_SetPinMode(GPIOC, LL_GPIO_PIN_13, LL_GPIO_MODE_OUTPUT);
LL_GPIO_SetPinOutputType(GPIOC, LL_GPIO_PIN_13, LL_GPIO_OUTPUT_PUSHPULL);
LL_GPIO_SetPinSpeed(GPIOC, LL_GPIO_PIN_13, LL_GPIO_SPEED_FREQ_LOW);
```

### 8.2 Contoh 2 — TIM3 sebagai penanda waktu

Pilih LL untuk TIM3, Internal Clock, prescaler 7199 dan Counter Period 2499. Dengan clock timer 72 MHz, frekuensi update adalah 72 000 000 / (7200 × 2500) = 4 Hz. Tambahkan stm32f1xx_ll_tim.h. Untuk demonstrasi polling ini biarkan IRQ timer nonaktif.

```c
/* 2, setelah MX_TIM3_Init */
LL_TIM_ClearFlag_UPDATE(TIM3);
LL_TIM_EnableCounter(TIM3);

/* 3 */
if (LL_TIM_IsActiveFlag_UPDATE(TIM3)) {
    LL_TIM_ClearFlag_UPDATE(TIM3);
    LL_GPIO_TogglePin(GPIOC, LL_GPIO_PIN_13);
}
```

Jika loop tertahan 750 ms, beberapa update dapat bergabung menjadi satu flag. Untuk latihan IRQ aktifkan TIM3 global interrupt, bersihkan flag, panggil LL_TIM_EnableIT_UPDATE sebelum counter berjalan dan pindahkan pemeriksaan ke blok pengguna TIM3_IRQHandler. Periksa juga LL_TIM_IsEnabledIT_UPDATE. Hapus polling dari loop agar hanya satu pihak mengonsumsi kejadian.

**Mencampur HAL dan LL** dapat dilakukan dengan batas tanggung jawab jelas, misalnya SPI1 oleh HAL dan TIM3 oleh LL. Jangan menulis register data SPI saat HAL sedang mengirim lewat DMA. Handle dapat tetap menunjukkan busy atau callback kehilangan kejadian. Bila seluruh proyek memakai LL, periksa ketersediaan timebase sebelum menggunakan HAL_GetTick. Ukur latensi dengan pulsa GPIO dan osiloskop pada tingkat optimasi yang sama sebelum mengganti driver.
