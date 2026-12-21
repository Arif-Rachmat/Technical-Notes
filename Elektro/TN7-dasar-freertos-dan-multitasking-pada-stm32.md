# Dasar FreeRTOS dan Multitasking pada STM32

## 1. Pendahuluan

Pada program *bare-metal*, satu loop utama biasanya menangani seluruh pekerjaan. Jika program menjalankan `HAL_Delay(1000)` setelah mengubah kondisi LED, pekerjaan berikutnya dalam loop itu juga harus menunggu satu detik. Dengan FreeRTOS, setiap pekerjaan dapat dijalankan dalam *task* yang memiliki jadwal sendiri. Ketika satu task menunggu, CPU dapat menjalankan task lain.

Technical-Notes ini membahas cara membuat tiga LED berkedip dengan interval berbeda pada STM32F103C8T6 Blue Pill. Alurnya dimulai dari konfigurasi GPIO, timebase dan FreeRTOS di STM32CubeMX, dilanjutkan dengan pemeriksaan kode hasil generate, penulisan task menggunakan CMSIS-RTOS2, serta pengukuran periode sinyal pada pin GPIO.

## 2. Dasar FreeRTOS dan CMSIS-RTOS2

### 2.1 Hubungan aplikasi, CMSIS dan kernel

FreeRTOS adalah kernel yang mengatur eksekusi task. CMSIS-RTOS2 menyediakan API standar dari Arm. Pada paket STM32CubeF1, file `cmsis_os2.c` menerjemahkan pemanggilan API ini ke fungsi FreeRTOS. Dalam contoh ini, istilah *thread* pada CMSIS dan *task* pada FreeRTOS merujuk ke pekerjaan yang sama. Akses GPIO tetap menggunakan HAL.

![Alur osDelay dari aplikasi hingga Cortex-M3](Resources/FreeRTOS/api.svg)

| CMSIS-RTOS2 | FreeRTOS pada paket F1 | Fungsi |
|---|---|---|
| `osThreadNew()` | `xTaskCreate()` untuk alokasi dinamis | Membuat task |
| `osKernelStart()` | `vTaskStartScheduler()` | Memulai scheduler |
| `osDelay()` | `vTaskDelay()` | Menunggu sejumlah tick |

### 2.2 Cara scheduler membagi waktu CPU

Cortex-M3 hanya menjalankan satu task pada satu waktu. Scheduler memilih task **Ready** dengan prioritas tertinggi untuk menjadi **Running**. Ketika task memanggil `osDelay()`, statusnya berubah menjadi **Blocked**. Setelah waktu tunggu habis, task kembali Ready. Jika tidak ada task aplikasi yang siap, CPU menjalankan Idle Task.

![Contoh pergantian task ketika A dan B menunggu](Resources/FreeRTOS/schedule.svg)

Saat *context switch*, posisi eksekusi dan register CPU disimpan agar task dapat dilanjutkan. Setiap task memiliki stack sendiri. Task berprioritas tinggi yang terus melakukan polling tanpa pernah menunggu dapat membuat task berprioritas rendah tidak memperoleh waktu CPU.

## 3. Konfigurasi FreeRTOS menggunakan STM32CubeMX

Gunakan proyek Blue Pill seperti pada [TN4](TN4-dasar-pemrograman-stm32-blue-pill.md). Contoh mengacu pada CubeMX 6.18.1 dan STM32CubeF1 v1.8.7. Kedua screenshot berikut berasal dari manual ST. Ikuti nilai pada tabel praktikum untuk konfigurasi proyek ini.

### 3.1 GPIO dan timebase

1. Atur PC13, PA0 dan PA1 sebagai **GPIO_Output**, Push Pull, Low Speed. Gunakan LED bawaan PC13 dan dua LED eksternal dari PA0 dan PA1 ke GND, masing-masing dengan resistor seri 1 kΩ.
2. Pilih **System Core → SYS → Debug → Serial Wire**. Ubah **Timebase Source** menjadi **TIM1**. Dengan konfigurasi ini, TIM1 menangani tick HAL dan SysTick menangani tick FreeRTOS. Biarkan CubeMX mengatur timer untuk timebase.

![Pilihan Timebase Source di menu SYS, UM1718 Gambar 99](Resources/FreeRTOS/sys.png)

### 3.2 Kernel dan task

Buka **Middleware and Software Packs → FREERTOS** lalu pilih **Interface → CMSIS_V2**. Di *Config parameters*, gunakan preemption aktif, tick rate 1.000 Hz, alokasi dinamis dan `heap_4`. Gunakan total heap 6.144 byte sebagai nilai awal. Periksa pemakaian SRAM setelah build karena Blue Pill C8 hanya memiliki 20 KiB RAM.

![Menu Tasks and Queues dan tombol Add, UM1718 Gambar 95](Resources/FreeRTOS/tasks.png)

Di **Tasks and Queues**, edit task bawaan menjadi `ledSlow`, lalu gunakan **Add** dua kali. Pilih `osPriorityNormal`, alokasi Dynamic dan parameter NULL untuk ketiganya. Bagian Queues pada screenshot tidak perlu diisi.

| Task | Entry Function | Stack (words) | GPIO | Interval toggle |
|---|---|---:|---|---:|
| ledSlow | StartSlow | 128 | PC13 | 1.000 ms |
| ledMedium | StartMedium | 128 | PA0 | 500 ms |
| ledFast | StartFast | 128 | PA1 | 100 ms |

Pada Cortex-M3, 128 word = 512 byte. Ketiga stack memakai 1.536 byte, di luar struktur kontrol dan task internal kernel. Jika kolom CubeMX memakai byte, masukkan 512. Simpan file `.ioc`, pilih toolchain seperti pada TN4 dan klik **Generate Code**.

## 4. Workflow dan struktur program

### 4.1 Membaca kode hasil generate

Buka `Core/Src/main.c`. Cari `osKernelInitialize()`, lalu ikuti pemanggilan hingga `osKernelStart()`. Bergantung pada opsi generator, pembuatan task berada langsung di `main.c` atau di `MX_FREERTOS_Init()` dalam `freertos.c`. Parameter kernel tersimpan di `Core/Inc/FreeRTOSConfig.h`.

Urutan berikut menyederhanakan kode yang dibuat CubeMX. Jika fungsi tersebut sudah tersedia, jangan menambahkannya untuk kedua kali.

```c
HAL_Init();
SystemClock_Config();
MX_GPIO_Init();
osKernelInitialize();
MX_FREERTOS_Init();  /* jika dibuat terpisah */
osKernelStart();
```

Sebelum scheduler berjalan, CubeMX membuat setiap thread menggunakan atribut seperti contoh berikut. `stack_size` pada CMSIS-RTOS2 menggunakan satuan **byte**.

```c
const osThreadAttr_t ledFast_attributes = {
    .name = "ledFast",
    .stack_size = 128U * 4U,
    .priority = osPriorityNormal
};
ledFastHandle = osThreadNew(StartFast, NULL, &ledFast_attributes);
```

Pasang breakpoint sebelum `osKernelStart()`. Pastikan ketiga handle tidak bernilai NULL. Jika pembuatan task gagal, periksa heap dan ukuran stack. Setelah scheduler berhasil dimulai, program biasanya tidak mencapai `while (1)` di akhir `main()`. Pekerjaan berulang diletakkan di masing-masing entry function.

### 4.2 Menulis dan memperbarui aplikasi

Cari definisi `StartSlow`, `StartMedium` dan `StartFast`. Ganti loop bawaan di dalam blok **USER CODE** masing-masing. Pertahankan penanda yang dibuat CubeMX. Untuk mengubah nama, stack atau prioritas task, edit file `.ioc`, generate ulang, lalu periksa perubahan sebelum build dan flashing.

## 5. Contoh implementasi multitasking

### 5.1 Tiga LED dengan interval berbeda

Ganti loop bawaan beserta `osDelay(1)` di blok USER CODE setiap entry function. Berikut isi ketiga fungsi setelah diedit. Pertahankan deklarasi dan penanda yang dibuat CubeMX.

```c
void StartSlow(void *argument) {
    for (;;) {
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
        osDelay(1000U);
    }
}
void StartMedium(void *argument) {
    for (;;) {
        HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);
        osDelay(500U);
    }
}
void StartFast(void *argument) {
    for (;;) {
        HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_1);
        osDelay(100U);
    }
}
```

Pada tick rate 1.000 Hz, satu tick setara 1 ms. Jika tick rate diubah menjadi 100 Hz, `osDelay(100U)` berarti 1 detik. Periksa frekuensi tick melalui `osKernelGetTickFreq()`.

![Timing GPIO ideal selama dua detik dengan perbedaan interval toggle](Resources/FreeRTOS/gpio.svg)

Hubungkan logic analyzer ke ketiga pin dan GND. Ukur jarak antara dua rising edge berurutan. Satu periode membutuhkan dua toggle, sehingga target PC13, PA0 dan PA1 berturut-turut **2 s, 1 s dan 200 ms**. Diagram memperlihatkan interval ideal. Level awal bergantung pada konfigurasi GPIO. LED PC13 umumnya menyala saat pin rendah.

### 5.2 Menjaga periode task

`osDelay(100)` menghitung waktu tunggu sejak fungsi dipanggil. Jika pekerjaan sebelum delay memakan 5 ms, interval antariterasi mendekati 105 ms pada tick 1 kHz. Agar jadwal tetap mengacu pada waktu mulai, ganti isi fungsi `StartFast` dengan kode berikut.

```c
uint32_t next = osKernelGetTickCount();
for (;;) {
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_1);
    next += 100U;
    if (osDelayUntil(next) != osOK) {
        next = osKernelGetTickCount();
        osDelay(1U);
    }
}
```

Target waktunya mengikuti tick awal +100, +200, +300 dan seterusnya. Jika target sudah terlewat, contoh ini menyusun ulang jadwal dan memberi task lain kesempatan berjalan. Bandingkan kedua cara dengan menambahkan `osDelay(5U)` setelah toggle sebagai simulasi waktu tunggu tambahan. Ukur kembali periode PA1. Hasil idealnya sekitar 210 ms untuk delay relatif dan 200 ms untuk jadwal absolut.

## 6. Referensi

- STMicroelectronics, [UM1718 — STM32CubeMX](https://www.st.com/resource/en/user_manual/um1718-stm32cubemx-for-stm32-configuration-and-initialization-c-code-generation-stmicroelectronics.pdf), Rev. 51, hlm. 117–123. Screenshot © STMicroelectronics.
- STMicroelectronics, [UM1722 — Developing applications on STM32Cube with RTOS](https://www.st.com/resource/en/user_manual/dm00105262-developing-applications-on-stm32cube-with-rtos-stmicroelectronics.pdf) dan [implementasi wrapper CMSIS-RTOS2](https://github.com/STMicroelectronics/stm32-mw-freertos/blob/master/Source/CMSIS_RTOS_V2/cmsis_os2.c).
- Arm, [Thread Management](https://arm-software.github.io/CMSIS_6/main/RTOS2/group__CMSIS__RTOS__ThreadMgmt.html) dan [Generic Wait Functions](https://arm-software.github.io/CMSIS_6/main/RTOS2/group__CMSIS__RTOS__Wait.html). FreeRTOS, [Task Scheduling](https://developer.freertos.org/Documentation/02-Kernel/02-Kernel-features/01-Tasks-and-co-routines/04-Task-scheduling).
