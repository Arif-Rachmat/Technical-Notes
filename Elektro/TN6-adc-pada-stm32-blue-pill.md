# Konversi Analog ke Digital dan Akuisisi Data pada STM32 Blue Pill

## 1. Pendahuluan

Dalam pengukuran impedansi, informasi mengenai magnitudo dan fase diperoleh dari hubungan antara tegangan dan arus pada objek uji. Agar hubungan tersebut dapat dianalisis secara digital, sistem akuisisi perlu merekam nilai sinyal beserta waktu pengambilan setiap sampel. Kesalahan pada skala tegangan memengaruhi hasil pengukuran magnitudo, sedangkan selisih waktu pengambilan sampel antarkanal dapat terbaca sebagai pergeseran fase.

Catatan ini membahas cara kerja *analog-to-digital converter* (ADC) pada STM32F103C8T6, mulai dari pengaturan level dan filtering sinyal, pemilihan sampling time, dan kalibrasi hingga pemindahan data ke memori menggunakan *direct memory access* (DMA). Pembahasan dimulai dengan pengukuran tegangan DC pada satu kanal, dilanjutkan dengan sampling periodik menggunakan timer dan akuisisi menggunakan dua ADC. Data yang tersimpan di memori digunakan untuk memeriksa urutan sampel, laju akuisisi, noise, serta ketepatan pengukuran amplitudo dan fase.

### 1.1 Alur pembahasan

```mermaid
flowchart LR
 A["Sinyal analog"] --> B["Bias, penguatan dan filter"]
 B --> C["Sample and hold → SAR"]
 T["Clock dan trigger"] --> C
 C --> D["Register data"]
 D --> E["DMA → RAM"]
 E --> F["Karakterisasi ADC"]
 F --> G["Validasi amplitudo dan fase"]
```

### 1.2 Cara menggunakan catatan ini

Mulailah dari PA1 dengan sumber DC yang bisa diukur menggunakan multimeter. Setelah kode dan tegangan cocok, tambahkan timer dan DMA. Setelah sample rate terbukti benar, barulah hubungkan sumber AC dan aktifkan ADC2. Dengan urutan ini, penyebab kesalahan skala, kesalahan waktu, dan pertukaran kanal dapat ditelusuri secara terpisah.

| Keperluan | Bagian |
|---|---|
| Memahami apa yang diukur ADC | [Prinsip konversi](#2-prinsip-konversi-analog-ke-digital), [arsitektur](#3-arsitektur-adc-stm32f103c8t6), [input analog](#4-perancangan-input-analog) |
| Mengambil sampel pertama | [Clock](#5-clock-waktu-konversi-dan-sample-rate), [CubeMX dan kode](#6-konfigurasi-cubemx-dan-pembacaan-pertama) |
| Merekam gelombang | [Trigger](#7-mode-konversi-dan-trigger), [DMA](#8-pemindahan-data-dengan-polling-interrupt-dan-dma), [dua ADC](#9-operasi-dua-adc) |
| Menilai hasil | [Karakterisasi](#10-karakterisasi-dan-validasi-adc), [impedansi](#11-penerapan-pada-pengukuran-impedansi-dan-tomografi), [diagnosis](#12-diagnosis-dan-referensi) |

Contoh mengacu pada **STM32F103C8T6 kemasan LQFP48**, HCLK 72 MHz, PCLK2 72 MHz, PCLK1 36 MHz, ADCCLK 12 MHz, dan VDDA nominal 3,30 V. Ukur VDDA aktual. Semua angka percobaan yang diberikan merupakan perhitungan atau data sintetis. Nama register dan aturan trigger di bawah spesifik untuk STM32F1.

Gambar dengan nomor asli ST bersumber dari [DS5319 Rev. 20](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf) dan [RM0008 Rev. 21](https://www.st.com/resource/en/reference_manual/rm0008-stm32f101xx-stm32f102xx-stm32f103xx-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf), © STMicroelectronics. Diagram berwarna merupakan ilustrasi untuk catatan ini.

## 2. Prinsip konversi analog ke digital

### 2.1 Sampling, kuantisasi dan encoding

Satu hasil ADC memiliki dua atribut penting, yaitu **kapan tegangan diamati** dan **berapa kode yang mewakilinya**. Sampling mengubah sinyal yang kontinu terhadap waktu menjadi deret nilai. Kuantisasi mengelompokkan setiap nilai ke dalam salah satu rentang tegangan. Pengodean menyatakan nomor rentang tersebut sebagai bilangan biner.

Untuk interval sampling tetap $T_s$, sampel ke-$n$ mewakili $x(nT_s)$ dengan $f_s=1/T_s$. Pada 100 kS/s, waktu antarsampel 10 µs. Bilangan 2048 dalam RAM bisa mewakili 1,65 V pada VDDA 3,30 V atau sekitar 1,50 V pada VDDA 3,00 V. Karena itu simpan nilai referensi dan sample rate bersama setiap rekaman.

### 2.2 Sample and hold dan SAR

Selama fase *sampling*, sakelar internal menghubungkan pin terpilih ke kapasitor kecil. Selama *hold*, sakelar terbuka dan tegangan yang tersimpan menjadi input komparator. Waktu yang paling relevan terhadap fase sinyal adalah saat kapasitor beralih ke kondisi hold. EOC (*end of conversion*) muncul sesudah keputusan bit selesai.

SAR (*successive approximation register*) menguji bit dari MSB menuju LSB. DAC internal menghasilkan tegangan percobaan. Jika tegangan percobaan melebihi input, bit tersebut dibatalkan. Proses berulang hingga bit terendah.

**Contoh SAR 4 bit** — untuk memudahkan perhitungan, gunakan referensi 3,2 V dan input 2,10 V. Satu langkah bernilai 0,2 V.

| Percobaan | Kode uji | Tegangan DAC | Keputusan | Kode tersimpan |
|---|---|---:|---|---|
| Bit 3 | 1000 | 1,6 V | Pertahankan | 1000 |
| Bit 2 | 1100 | 2,4 V | Hapus bit 2 | 1000 |
| Bit 1 | 1010 | 2,0 V | Pertahankan | 1010 |
| Bit 0 | 1011 | 2,2 V | Hapus bit 0 | 1010 |

Model sederhana ini memakai batas bawah setiap interval. Hasilnya 10 desimal. Pada STM32F103, ADC menyelesaikan 12 bit dengan fase konversi 12,5 siklus sesudah waktu sampling yang dapat diatur.

### 2.3 Resolusi, skala dan saturasi

$$
q=\frac{V_{REF+}-V_{REF-}}{2^{12}}=\frac{3{,}30}{4096}=805{,}66\ \mu V
$$

Terdapat 4.096 kode, dari 0 sampai 4.095. Gunakan 4096 untuk lebar ideal satu LSB. Untuk tampilan yang memetakan kedua ujung skala tepat ke 0 V dan 3,30 V, gunakan $V_{estimasi}=D\,V_{DDA}/4095$. Kedua konvensi berbeda sedikit. Nyatakan pilihan saat membandingkan galat kecil. Untuk analisis transisi kode, ikuti definisi karakteristik ADC pada DS5319.

| Tegangan | Kode perkiraan dengan pembulatan skala ujung | Heksadesimal |
|---|---:|---|
| 0 V | 0 | 0x000 |
| 0,825 V | 1024 | 0x400 |
| 1,650 V | 2048 | 0x800 |
| 2,475 V | 3071 | 0xBFF |
| 3,300 V | 4095 | 0xFFF |

Satu kode maksimum tidak memberi tahu seberapa jauh sinyal melampaui rentang. Deretan nilai 0 atau 4095 di puncak sinus menunjukkan kemungkinan *clipping*. Kurangi gain dan periksa tegangan langsung pada pin sebelum meneruskan pengujian. Resolusi 12 bit juga tidak menjamin akurasi absolut satu LSB.

### 2.4 Aliasing dan batas frekuensi

Untuk sinyal baseband yang dibatasi sampai $B$, pilih $f_s>2B$. Sisakan daerah transisi untuk filter analog. Pada $f_s=10$ kS/s, sinus 1 kHz dan 11 kHz dengan fase awal sama memberikan deret yang identik karena setiap sampel kedua sinyal berbeda fase sebesar kelipatan penuh $2\pi$.

![Titik hitam mewakili nilai yang benar-benar tersedia bagi software.](Resources/ADC/alias.svg)

*Titik hitam mewakili nilai yang benar-benar tersedia bagi software.*

Frekuensi yang terlihat dapat dihitung dengan $f_a=|f_{in}-m f_s|$, dengan $m$ dipilih agar $0\le f_a\le f_s/2$. Gangguan 97 kHz pada 100 kS/s muncul di 3 kHz. Filter digital sesudah sampling tidak dapat memisahkannya dari sinyal asli 3 kHz. Pasang filter sebelum ADC dan periksa juga harmonisa sumber.

## 3. Arsitektur ADC STM32F103C8T6

### 3.1 Kanal dan pemetaan fisik

![RM0008, Gambar 22, hlm. 217. Ikuti jalur dari multiplexer input menuju kelompok konversi dan register data.](Resources/ADC/single.png)

*RM0008, Gambar 22, hlm. 217. Ikuti jalur dari multiplexer input menuju kelompok konversi dan register data.*

ADC1 dan ADC2 masing-masing mempunyai rangkaian konversi. Dalam satu ADC, beberapa input berbagi multiplexer sehingga kanal yang berada di urutan berbeda diambil sampelnya secara bergantian. Gambar manual mencakup beberapa kemasan. Ketersediaan pin ditentukan oleh kemasan perangkat.

![DS5319, Gambar 8, hlm. 26. LQFP48 tampak atas. PA1 berada pada kaki IC nomor 11.](Resources/ADC/pin.png)

*DS5319, Gambar 8, hlm. 26. LQFP48 tampak atas. PA1 berada pada kaki IC nomor 11.*

| Kanal eksternal | Pin Blue Pill | Fungsi lain yang perlu diperiksa |
|---|---|---|
| IN0, IN1, IN2, IN3 | PA0, PA1, PA2, PA3 | Wakeup, timer, USART2 |
| IN4, IN5, IN6, IN7 | PA4, PA5, PA6, PA7 | SPI1 dan timer |
| IN8, IN9 | PB0, PB1 | Timer dan fungsi alternatif lainnya |
| IN10–IN15 | PC0–PC5 | Tidak tersedia pada LQFP48 ini |
| IN16 dan IN17 | Internal ADC1 | Sensor suhu dan VREFINT |

Pilih PA1 untuk uji pertama dan PA2 untuk kanal kedua. Jika PA2 dipakai USART2_TX, pindahkan komunikasi atau pilih input ADC lain. Pin yang dipakai SPI untuk mengendalikan generator tidak bisa sekaligus menjadi input analog independen.

### 3.2 Referensi analog

Pada LQFP48, VREF+ terhubung secara internal ke VDDA dan VREF− ke VSSA. Ukur beda potensial VDDA terhadap VSSA sedekat mungkin dengan kaki 9 dan 8. Tegangan pada konektor catu dapat berbeda akibat jatuh tegangan di jalur PCB.

![DS5319, Gambar 40, hlm. 78. Perhatikan hubungan internal antara catu dan referensi.](Resources/ADC/vref.png)

*DS5319, Gambar 40, hlm. 78. Perhatikan hubungan internal antara catu dan referensi.*

Contoh input tetap 1,650 V menghasilkan sekitar 2048 pada VDDA 3,30 V dan sekitar 2092 pada 3,23 V. Jika software tetap memakai 3,30 V, pembacaan kedua tampak sekitar 1,686 V. Pembagi yang bersumber dari VDDA sendiri dapat menyembunyikan perubahan ini karena rasio input terhadap referensi tetap.

### 3.3 Kelompok regular, injected dan rank

**Kanal** memilih sumber sinyal. **Rank** menentukan urutan. Urutan regular dapat terdiri dari 1–16 konversi. Misalnya rank 1 = IN2, rank 2 = IN1, rank 3 = IN2 menghasilkan urutan PA2, PA1, PA2. Waktu sampling melekat pada nomor kanal sehingga kedua kemunculan IN2 menggunakan waktu sampling yang sama.

Kelompok injected menampung hingga empat rank dengan penyimpanan tersendiri. Contohnya, satu pengukuran arus perlu mengikuti posisi tertentu pada PWM sementara kelompok regular memantau tegangan DC. Trigger injected dapat menyela regular. Konversi regular yang terpotong diulang setelah rangkaian injected selesai. Hal ini dapat mengubah interval aktual rekaman.

### 3.4 Peta register untuk debugger

| Tahap | Register atau bit | Apa yang dibuktikan |
|---|---|---|
| Clock | RCC_APB2ENR, RCC_CFGR.ADCPRE | GPIOA dan ADC aktif, pembagi benar |
| Masukan | GPIOA_CRL.MODE1 dan CNF1 | Keduanya 00 untuk PA1 analog |
| Mode | ADC_CR1.SCAN, DISCEN, DUALMOD | Pengurutan dan kerja sama kedua ADC |
| Eksekusi | ADC_CR2.ADON, CONT, EXTSEL, EXTTRIG, SWSTART | Daya, pengulangan dan sumber trigger |
| Sampling | SMPR2 untuk IN0–9, SMPR1 untuk IN10–17 | Durasi pengisian kanal terpilih |
| Urutan regular | SQR1.L, SQR3, SQR2, SQR1 | L = jumlah rank − 1. Rank 1–6 di SQR3, 7–12 di SQR2, sisanya di SQR1 |
| Urutan injected | JSQR.JL dan JSQx | Untuk satu rank, periksa JSQ4 pada F1 |
| Status | SR.AWD, EOC, JEOC, STRT, JSTRT | Kejadian watchdog dan status konversi |
| Hasil | DR, JDR1–JDR4 | Data regular dan injected |
| Transfer | CR2.DMA, DMA1_CNDTR1, DMA1_ISR | Permintaan DMA, sisa transfer dan kejadian kanal |

Untuk 12 bit rata kanan, baca `DR & 0x0FFF`. Pada rata kiri, ambil `(DR >> 4) & 0x0FFF` untuk satu ADC. Membaca DR dapat menghapus EOC. Hindari tampilan register yang membaca DR berulang secara otomatis ketika menelusuri polling atau DMA.

### 3.5 Sensor suhu, VREFINT dan analog watchdog

![RM0008, Gambar 39, hlm. 235. Kedua sumber internal berbagi rangkaian pengaktifan TSVREFE.](Resources/ADC/temp.png)

*RM0008, Gambar 39, hlm. 235. Kedua sumber internal berbagi rangkaian pengaktifan TSVREFE.*

Aktifkan TSVREFE, tunggu stabilisasi sumber internal dan gunakan waktu sampling memadai. Pada 12 MHz, 239,5 siklus memberi 19,96 µs, mencukupi persyaratan sampling sensor suhu 17,1 µs. Ambil pembacaan terpisah dari kanal eksternal cepat. Penambahan kanal internal yang lambat ke urutan mengurangi laju seluruh urutan.

Untuk pendekatan awal, $V_{DDA}\approx 1{,}20\times4095/D_{17}$. Kode 1500 memberi 3,276 V. Karakterisasi VREFINT perangkat dengan multimeter untuk hasil lebih baik. Jangan menyalin alamat konstanta kalibrasi dari keluarga STM32 lain. Sensor suhu mengukur die MCU. Dengan nilai tipikal $V_{25}=1{,}43$ V dan kemiringan 4,3 mV/°C, $T\approx25+(1{,}43-V_{sense})/0{,}0043$. Untuk 1,387 V diperoleh sekitar 35 °C. Sebaran antarperangkat membatasi akurasi absolut.

![RM0008, Gambar 24, hlm. 220. AWD mendeteksi hasil di luar rentang yang ditentukan.](Resources/ADC/watch.png)

*RM0008, Gambar 24, hlm. 220. AWD mendeteksi hasil di luar rentang yang ditentukan.*

Untuk memantau 0,5–2,8 V pada referensi 3,30 V, pilih LTR sekitar 620 dan HTR sekitar 3475. Atur kanal serta kelompok yang diawasi, aktifkan AWDIE dan IRQ jika diperlukan. Watchdog bekerja sesudah konversi. Proteksi tegangan input tetap memerlukan rangkaian fisik.

## 4. Perancangan input analog

### 4.1 Skala, bias dan proteksi

Jaga tegangan input antara VSSA dan VDDA dalam operasi normal. Periksa juga keadaan saat modul sumber sudah menyala tetapi MCU belum mendapat catu. Label toleransi digital 5 V tidak dapat digunakan sebagai batas ukur ADC. Rancang pembagi, pembatas arus dan penjepit dengan memperhatikan arus injeksi, kebocoran dan urutan catu pada datasheet.

**Pembagi tegangan** — untuk 0–5 V gunakan 10 kΩ di sisi atas dan 15 kΩ ke ground. Hasil maksimum $5\times15/(10+15)=3$ V. Resistansi sumber Thévenin sebesar $10\parallel15=6$ kΩ. Jika ADC membaca 1,8 V, tegangan sebelum pembagi sekitar 3,0 V. Periksa toleransi resistor dan tegangan maksimum aktual.

**Sinyal bipolar** — untuk sinus ±0,5 V, pengondisi dengan $V_{ADC}=1{,}65+2{,}4V_{in}$ memberikan 0,45–2,85 V. Pulihkan sinyal dengan $(V_{ADC}-1{,}65)/2{,}4$. Gunakan nilai bias dan gain terukur. Periksa rentang common-mode, output swing, bandwidth dan slew rate penguat.

```mermaid
flowchart LR
 S["Sumber ±0,5 V"] --> P["Proteksi dan penskalaan"]
 P --> A["Penguat dan penjumlah"]
 B["Bias 1,65 V terbuffer"] --> A
 A --> F["Filter antialias"]
 F --> R["R seri"]
 R --> X["PA1"]
 X --> C["C ke VSSA"]
```

### 4.2 Settling time kapasitor sampling

![DS5319, Gambar 38, hlm. 77. Sakelar dan kapasitor internal membebani sumber selama sampling.](Resources/ADC/input.png)

*DS5319, Gambar 38, hlm. 77. Sakelar dan kapasitor internal membebani sumber selama sampling.*

Untuk langkah tegangan penuh, pendekatan orde satu memberi sisa galat relatif $e^{-t/\tau}$ dengan $\tau=(R_{sumber}+R_{ADC})C_{ADC}$. Agar sisa kurang dari setengah LSB 12 bit, dibutuhkan $t>\ln(8192)\tau\approx9{,}01\tau$. Ini model awal. Gunakan batas datasheet untuk memilih nilai produksi.

![Respons pengisian ideal. Setelah tiga konstanta waktu, galat sekitar 5% masih jauh lebih besar daripada satu LSB.](Resources/ADC/settle.svg)

*Respons pengisian ideal. Setelah tiga konstanta waktu, galat sekitar 5% masih jauh lebih besar daripada satu LSB.*

Contoh dengan 6 kΩ, resistansi sakelar 1 kΩ dan kapasitor 8 pF menghasilkan $\tau=56$ ns. Estimasi minimum sekitar 505 ns. Pada 12 MHz, 1,5 siklus hanya 125 ns. Memilih 13,5 siklus memberi 1,125 µs dan margin tambahan.

| Siklus sampling | Batas R eksternal pada 14 MHz menurut DS5319 Tabel 48 |
|---:|---:|
| 1,5 | 0,4 kΩ |
| 7,5 | 5,9 kΩ |
| 13,5 | 11,4 kΩ |
| 28,5 | 25,2 kΩ |
| 41,5 | 37,2 kΩ |
| 55,5 | 50 kΩ |

Batas di tabel adalah kondisi 14 MHz. Pada pergantian kanal dari tegangan tinggi ke rendah, sisa muatan memperbesar kesalahan awal. Coba perpanjang sampling atau ulangi kanal yang sama dua kali dan bandingkan hasil pertama dengan kedua. Hitung ulang periode urutan bila menambahkan rank.

### 4.3 Pemilihan buffer dan filter RC

Untuk R = 330 Ω dan C = 22 nF, $f_c=1/(2\pi RC)\approx21{,}9$ kHz. Pada 10 kHz, $|H|=1/\sqrt{1+(f/f_c)^2}\approx0{,}910$ dan fase $-\arctan(f/f_c)\approx-24{,}5°$. Pada 50 kHz redaman baru sekitar 7,9 dB. Jika gangguan besar berada di sekitar Nyquist, evaluasi filter bertingkat atau tingkatkan sample rate.

Kapasitor eksternal dapat memasok muatan sesaat ke ADC, tetapi penguat harus stabil saat menggerakkan beban kapasitif. Periksa respons langkah dengan osiloskop di sisi keluaran penguat dan di pin ADC. Untuk dua jalur impedansi, ukur selisih fase antarkedua filter pada setiap frekuensi kerja.

### 4.4 Catu dan percobaan impedansi sumber

![DS5319, Gambar 14, hlm. 36. Cocokkan jaringan bypass dengan kemasan yang digunakan.](Resources/ADC/power.png)

*DS5319, Gambar 14, hlm. 36. Cocokkan jaringan bypass dengan kemasan yang digunakan.*

Perpendek jalur kapasitor bypass dan lintasan arus balik. Jauhkan input analog dari tepi clock digital. Bandingkan noise saat CPU diam dan saat pin digital sering berpindah. Gunakan titik ground pengukuran yang sama untuk mengurangi kesalahan pembandingan.

**Percobaan** — berikan 1,65 V melalui 100 Ω, lalu 10 kΩ. Sisipkan kanal lain yang mendekati ground sebelum PA1 agar terjadi langkah tegangan. Rekam 1.024 hasil PA1 untuk 1,5, 13,5 dan 55,5 siklus. Pertahankan frekuensi trigger yang muat untuk semua konfigurasi. Bandingkan rata-rata, simpangan baku dan selisih terhadap multimeter. Bias yang mengecil saat waktu sampling diperpanjang mengarah ke masalah pemantapan.


## 5. Clock, waktu konversi dan sample rate

### 5.1 Dari clock sistem ke ADCCLK

```mermaid
flowchart LR
 H["HSE 8 MHz"] --> P["PLL ×9"]
 P --> C["HCLK 72 MHz"]
 C --> A["APB2 /1 = 72 MHz"]
 A --> D["ADC /6 = 12 MHz"]
 C --> B["APB1 /2 = 36 MHz"]
 B --> T["TIM3 ×2 = 72 MHz"]
 T --> U["Update → TRGO"]
 U --> X["ADC1"]
 D --> X
```

Pada STM32F103, prescaler ADC membagi PCLK2 dengan 2, 4, 6 atau 8. Batas ADCCLK menurut DS5319 Tabel 47 adalah 14 MHz. Untuk PCLK2 72 MHz, pembagi 2 dan 4 menghasilkan 36 dan 18 MHz sehingga keduanya melampaui batas. Pilih /6 untuk 12 MHz atau /8 untuk 9 MHz. Mengubah PLL dapat mengubah frekuensi timer sekaligus ADC. Periksa kedua cabang di Clock Configuration.

### 5.2 Sampling time dan conversion time

![RM0008, Gambar 23, hlm. 220. SWSTART memulai proses. EOC menandai hasil tersedia setelah sampling dan konversi.](Resources/ADC/timing.png)

*RM0008, Gambar 23, hlm. 220. SWSTART memulai proses. EOC menandai hasil tersedia setelah sampling dan konversi.*

Untuk satu rank dengan sampling time $S$ dalam siklus ADC, hitung

$$
t_{sample}=\frac{S}{f_{ADC}},\qquad
t_{conv}=\frac{S+12{,}5}{f_{ADC}},\qquad
f_{continuous}=\frac{1}{t_{conv}}.
$$

Di sini $t_{conv}$ sudah mencakup sampling. Penambahan waktu sampling untuk kedua kalinya akan membuat perkiraan terlalu lambat.

| S (siklus) | Sampling pada 12 MHz (µs) | Total siklus | Total (µs) | Kontinu satu kanal (kS/s) |
|---:|---:|---:|---:|---:|
| 1,5 | 0,125 | 14 | 1,167 | 857,14 |
| 7,5 | 0,625 | 20 | 1,667 | 600,00 |
| 13,5 | 1,125 | 26 | 2,167 | 461,54 |
| 28,5 | 2,375 | 41 | 3,417 | 292,68 |
| 41,5 | 3,458 | 54 | 4,500 | 222,22 |
| 55,5 | 4,625 | 68 | 5,667 | 176,47 |
| 71,5 | 5,958 | 84 | 7,000 | 142,86 |
| 239,5 | 19,958 | 252 | 21,000 | 47,62 |

**Batas external trigger** — DS5319 Tabel 47 juga memberi interval minimum 17 siklus ADC untuk trigger eksternal. Pada 12 MHz, batas tersebut setara sekitar 705,88 ktrigger/s. Pada 14 MHz nilainya sekitar 823 ktrigger/s. Untuk sampling time panjang atau scan, seluruh sequence berikut latensi trigger harus selesai. Gunakan batas yang lebih ketat dan sisakan margin.

### 5.3 Sample rate per kanal dan gabungan

Satu sequence dengan $M$ rank memerlukan $T_{seq}=\sum_{i=1}^{M}(S_i+12{,}5)/f_{ADC}$. Bila setiap kanal muncul sekali dan satu trigger menjalankan satu sequence, sample rate per kanal sama dengan frekuensi trigger yang berhasil diterima. DMA menerima $M$ hasil setiap sequence.

**Contoh scan** — PA1 dan PA2 masing-masing 55,5 siklus membutuhkan 136 siklus atau 11,333 µs. Trigger 100 kHz hanya menyediakan 10 µs. Turunkan menjadi 50 kHz agar tersedia 20 µs per sequence. Hasilnya 50 kS/s per kanal, 100 ribu transfer halfword per detik. Jarak waktu antara PA1 dan PA2 tetap sekitar 5,667 µs.

**Contoh fast interleaved** — dua ADC dengan sampling time 1,5 siklus memulai konversi bergantian setiap tujuh siklus. Pada 12 MHz, satu hasil baru mewakili interval 583,33 ns. Sample rate gabungan ideal sekitar 1,714 MS/s untuk satu sinyal. DMA menerima sekitar 857.143 kata 32 bit per detik karena satu kata memuat dua hasil.

### 5.4 Panjang rekaman dan resolusi spektrum

$$
T_{blok}=\frac{N}{f_s},\qquad
N_{per\ periode}=\frac{f_s}{f_{in}},\qquad
\Delta f=\frac{f_s}{N}.
$$

Untuk $N=1024$ dan $f_s=100$ kS/s, satu blok memerlukan 10,24 ms. Sampel terakhir berada pada 10,23 ms relatif terhadap sampel pertama. Jarak bin FFT sebesar 97,65625 Hz. Sinus 1 kHz memiliki 100 sampel per periode dan 10,24 periode per blok. Pilih 1.000 sampel untuk tepat 10 periode jika clock sumber dan ADC sesuai nilai nominal.

Pada fast interleaved 12 MHz, 1.024 sampel memerlukan sekitar 597,33 µs dan jarak bin menjadi 1.674,11 Hz. Rekaman ini bahkan belum mencakup satu periode sinus 1 kHz. Menaikkan sample rate dengan kapasitas RAM tetap membuat durasi pengamatan lebih pendek. Untuk membedakan dua nada yang berdekatan, perpanjang rekaman dan pilih window sesuai kebutuhan.

## 6. Konfigurasi CubeMX dan pembacaan pertama

### 6.1 Menyiapkan proyek

Ikuti [TN4 tentang STM32 Blue Pill](TN4-dasar-pemrograman-stm32-blue-pill.md) untuk membuat proyek, mengaktifkan SWD dan melakukan flashing. Simpan satu konfigurasi yang sudah teruji sebelum mengubah mode. Contoh program tersedia dalam [adc_hal.c](Resources/ADC/adc_hal.c), [adc_ll.c](Resources/ADC/adc_ll.c) dan [adc_math.h](Resources/ADC/adc_math.h).

| Menu CubeMX | Konfigurasi awal | Tujuan |
|---|---|---|
| MCU Selector | STM32F103C8Tx | Memilih peripheral sesuai kemasan |
| System Core → SYS | Serial Wire | Menjaga akses debugger |
| Clock Configuration | ADCCLK 12 MHz | Memakai waktu pada Bab 5 |
| Analog → ADC1 | IN1, Independent | PA1 menjadi input analog |
| Parameter Settings | Scan, Continuous dan Discontinuous disabled | Satu hasil setiap permintaan |
| Regular Conversion | Enabled, 1 conversion, rank 1 channel 1 | Memilih PA1 |
| Sampling Time | 55,5 cycles | Memberi waktu pengisian pada percobaan DC |
| External Trigger | Software Start | Trigger melalui program |
| Data Alignment | Right | Hasil langsung 0–4095 |
| DMA dan NVIC | Belum diperlukan | Mulai dengan polling |

Di Project Manager → Advanced Settings pilih HAL atau LL untuk ADC. Untuk latihan LL DMA pilih juga LL untuk DMA dan TIM3. Nama menu dapat berubah antarversi. Setelah Generate Code, periksa isi `MX_ADC1_Init()` dan fungsi GPIO/MSP. Untuk PA1, GPIOA harus mendapat clock dan tidak ada pull-up atau pull-down.

**Cara menyertakan kode** — salin hanya fungsi untuk skenario yang sedang diuji ke modul aplikasi, atau gunakan berkas lengkap dengan opsi linker penghapusan fungsi yang tidak digunakan. Pada proyek tanpa ADC2 atau TIM3, keluarkan fungsi yang merujuk handle tersebut jika linker melaporkan simbol hilang. Tambahkan deklarasi fungsi yang dipanggil ke header aplikasi. Pertahankan satu implementasi setiap callback dan handler IRQ. Contoh blok pemanggilan berikut ditempatkan di USER CODE setelah semua fungsi init selesai.

### 6.2 Power-up dan kalibrasi

Setelah power-up, aktifkan clock ADC, atur kanal, lalu lakukan kalibrasi saat tidak ada konversi berjalan. Pada F1, ADC harus berada dalam kondisi nonaktif sedikitnya dua siklus ADC sebelum proses aktivasi untuk kalibrasi. Setelah ADON aktif tunggu stabilisasi, jalankan RSTCAL, tunggu bit kembali nol, lalu mulai CAL dan tunggu selesai. Ulangi untuk ADC2 jika digunakan.

```mermaid
flowchart LR
 A["ADC OFF"] --> B["Tunggu ≥ 2 siklus"]
 B --> C["ADON dan stabilisasi"]
 C --> D["RSTCAL → 0"]
 D --> E["CAL → 0"]
 E --> F["Siap menerima trigger"]
```

HAL menyediakan `HAL_ADCEx_Calibration_Start(&hadc1)`. Di LL, urutan ini terlihat langsung di `calibrate_ll()`. Potongan berikut memperlihatkan bagian setelah ADC aktif dan stabil.

```c
SET_BIT(a->CR2, ADC_CR2_RSTCAL);
if (!wait_clear(&a->CR2, ADC_CR2_RSTCAL)) return false;
LL_ADC_StartCalibration(a);
return wait_clear(&a->CR2, ADC_CR2_CAL);
```

Fungsi `settle()` di contoh LL memakai loop konservatif untuk konfigurasi HCLK yang disebutkan. `wait_clear()` membatasi jumlah iterasi agar program bisa melaporkan kegagalan. Untuk timeout yang harus dinyatakan dalam µs, gunakan timer bebas berjalan yang sudah diverifikasi. Kalibrasi internal ADC tidak mengoreksi kesalahan resistor pembagi, offset penguat atau tegangan referensi.

### 6.3 Pembacaan dengan HAL dan LL

**HAL** — panggilan berikut menggunakan satu ADC, satu rank, tanpa DMA. Variabel volatile memudahkan pengamatan di debugger.

```c
uint16_t raw;
static volatile uint16_t observed;
if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK) Error_Handler();
if (dc_hal(&raw) != HAL_OK) Error_Handler();
observed = raw;
```

Fungsi `dc_hal()` memeriksa setiap tahap. Timeout polling dinyatakan dalam milidetik dan memerlukan tick HAL yang berjalan.

```c
HAL_StatusTypeDef dc_hal(uint16_t *out)
{
    if (!out) return HAL_ERROR;
    HAL_StatusTypeDef rc = HAL_ADC_Start(&hadc1);
    if (rc != HAL_OK) return rc;
    rc = HAL_ADC_PollForConversion(&hadc1, 10);
    if (rc == HAL_OK) *out = (uint16_t)HAL_ADC_GetValue(&hadc1);
    HAL_StatusTypeDef stop = HAL_ADC_Stop(&hadc1);
    return rc == HAL_OK ? stop : rc;
}
```

**LL** — sebagai alternatif, pastikan konfigurasi yang dihasilkan memilih software trigger. Contoh berikut memperlihatkan pengaturan rank dan sampling sebelum ADC diaktifkan. Abaikan baris konfigurasi yang sudah dibuat CubeMX.

```c
LL_ADC_REG_SetTriggerSource(ADC1, LL_ADC_REG_TRIG_SOFTWARE);
LL_ADC_REG_SetSequencerRanks(ADC1, LL_ADC_REG_RANK_1, LL_ADC_CHANNEL_1);
LL_ADC_SetChannelSamplingTime(ADC1, LL_ADC_CHANNEL_1,
                              LL_ADC_SAMPLINGTIME_55CYCLES_5);
if (!calibrate_ll(ADC1)) Error_Handler();
uint16_t raw;
if (!dc_ll(&raw)) Error_Handler();
```

```c
bool dc_ll(uint16_t *out)
{
    if (!out || !LL_ADC_IsEnabled(ADC1)) return false;
    LL_ADC_ClearFlag_EOS(ADC1);
    LL_ADC_REG_StartConversionSWStart(ADC1);
    for (uint32_t n = 100000U; n; --n) {
        if (LL_ADC_IsActiveFlag_EOS(ADC1)) {
            *out = LL_ADC_REG_ReadConversionData12(ADC1);
            return true;
        }
    }
    return false;
}
```

LL pada F1 menggunakan nama EOS untuk akses flag EOC regular. Pada percobaan satu rank ini, akhir konversi juga merupakan akhir sequence. Hindari menggabungkan fungsi polling tersebut dengan DMA pada ADC yang sama karena keduanya mengakses DR.

### 6.4 Verifikasi DC

Hubungkan dua resistor 4,7 kΩ secara seri antara VDDA dan ground. Sambungkan titik tengah ke PA1. Resistansi Thévenin sekitar 2,35 kΩ. Ukur VDDA dan titik tengah menggunakan multimeter. Ambil beberapa hasil setelah rangkaian stabil.

```c
uint32_t mv = ((uint32_t)raw * 3300U + 2047U) / 4095U;
```

Ganti 3300 dengan VDDA terukur dalam mV. Penambahan 2047 membulatkan hasil bagi ke bilangan terdekat. Untuk raw = 2030 dan VDDA = 3280 mV, hasil sekitar 1626 mV. Jika multimeter menunjukkan 1631 mV, selisihnya −5 mV. Periksa ketidakpastian instrumen sebelum menyimpulkan kesalahan ADC.

## 7. Mode konversi dan trigger

### 7.1 Memilih mode

| Scan | Continuous | Discontinuous | Perilaku regular |
|---|---|---|---|
| Off | Off | Off | Satu konversi per trigger |
| Off | On | Off | Satu trigger memulai pengulangan kanal yang sama |
| On | Off | Off | Satu sequence per trigger |
| On | On | Off | Urutan berulang sampai dihentikan |
| On | Off | On | Setiap trigger memproses sebagian urutan |

Untuk enam rank dan ukuran kelompok dua, trigger pertama menjalankan rank 1–2, kedua 3–4, ketiga 5–6. DISCNUM mengodekan jumlah konversi per kelompok dikurangi satu, maksimal delapan. Hindari kombinasi continuous dan discontinuous. Jika setiap update timer harus menentukan satu waktu sampling, nonaktifkan continuous. Jika dibiarkan aktif, trigger pertama dapat memulai konversi bebas yang mengabaikan periode timer berikutnya.

### 7.2 Trigger regular dan injected

![RM0008, Tabel 67, hlm. 225. Sumber trigger regular ADC1/ADC2 pada F1.](Resources/ADC/trigger.png)

*RM0008, Tabel 67, hlm. 225. Sumber trigger regular ADC1/ADC2 pada F1.*

Pilih event yang terhubung ke multiplexer ADC. TIM3 TRGO dan TIM2 CC2 merupakan dua contoh. Setelan update timer hanya sampai ke ADC bila master output timer dan EXTSEL ADC cocok serta EXTTRIG aktif. Untuk injected, periksa JEXTSEL dan JEXTTRIG secara terpisah.

![RM0008, Gambar 25, hlm. 222. Trigger injected dapat mengganggu urutan regular yang sedang berlangsung.](Resources/ADC/injected.png)

*RM0008, Gambar 25, hlm. 222. Trigger injected dapat mengganggu urutan regular yang sedang berlangsung.*

Contoh penggunaan injected adalah mengukur arus pada bagian tenang periode PWM. Pilih event compare yang sesuai tabel injected, tentukan JSQR dan periksa JEOC. Jika JAUTO aktif, injected mengikuti akhir kelompok regular. Periksa pembatasan JAUTO terhadap discontinuous dan trigger eksternal. Untuk eksperimen fast interleaved, nonaktifkan trigger injected.

### 7.3 TIM3 TRGO untuk 100 kS/s

Pada APB1 /2, TIM3 menerima dua kali PCLK1 sehingga $f_{TIM3}=72$ MHz. Untuk counter naik dan update saat overflow,

$$
f_{TRGO}=\frac{f_{TIM3}}{(PSC+1)(ARR+1)}.
$$

Gunakan PSC = 71 dan ARR = 9. Counter berjalan pada 1 MHz dan update terjadi setiap 10 hitungan. Untuk 50 kHz gunakan ARR = 19. Mengisi ARR = 10 pada contoh pertama menghasilkan sekitar 90,91 kHz.

1. Aktifkan TIM3 → Internal Clock, Counter Mode Up dan Master Output Trigger = Update Event. Interrupt TIM3 tidak diperlukan untuk jalur hardware ini.
2. Ubah ADC1 ke TIM3 Trigger Out, CONT off. Gunakan satu rank dan 55,5 siklus untuk 100 kS/s.
3. Konfigurasikan DMA sesuai Bab 8. Selesaikan inisialisasi timer, termasuk update untuk memuat prescaler, sebelum mengaktifkan jalur trigger ADC. Event UG juga dapat memunculkan update.
4. Kalibrasikan ADC, siapkan alamat dan panjang DMA, aktifkan DMA dan ADC, lalu mulai timer paling akhir. Saat berhenti, hentikan sumber trigger terlebih dahulu.

Untuk HAL, periksa `hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T3_TRGO`. Di LL, periksa `LL_ADC_REG_SetTriggerSource(ADC1, LL_ADC_REG_TRIG_EXT_TIM3_TRGO)` sebelum mengaktifkan trigger eksternal.

### 7.4 Jitter dan pergeseran waktu

Lakukan dua pengujian dengan input sinus yang sama. Pertama mulai konversi dari loop dan ukur interval saat menambah beban CPU. Kemudian gunakan TIM3 dan DMA. Amati keluaran timer yang disinkronkan ke update melalui kanal output compare atau ukur periode callback blok menggunakan GPIO. GPIO yang diubah di ISR mencakup latensi interrupt. Pembacaan ini belum mengukur jitter aperture ADC secara langsung.

Perbedaan waktu tetap $\Delta t$ menimbulkan selisih fase $360° f\Delta t$. Jitter acak memperlebar sebaran fase. Untuk sinus dan jitter RMS $\sigma_t$ kecil, batas SNR akibat jitter adalah $-20\log_{10}(2\pi f\sigma_t)$. Contoh 100 kHz dengan jitter RMS 1 ns memberikan sekitar 64 dB. Angka tersebut merupakan ilustrasi, bukan hasil pengukuran clock Blue Pill.


## 8. Pemindahan data dengan polling, interrupt dan DMA

### 8.1 Memilih cara membaca hasil

| Metode | Alur kerja CPU | Cocok untuk | Risiko utama |
|---|---|---|---|
| Polling | Mulai, tunggu EOC, baca DR | Tegangan DC dan diagnosis | CPU tertahan saat menunggu |
| Interrupt | CPU mengerjakan tugas lain sampai ISR membaca hasil | Kejadian jarang dan satu rank | ISR terlalu sering atau terlambat |
| DMA | Hardware memindahkan hasil DR ke RAM | Gelombang kontinu atau banyak rank | Buffer tertimpa sebelum diproses |

Pada 72 MHz dan 100 kS/s tersedia rata-rata 720 siklus CPU per hasil. Pada 857 kS/s tersisa sekitar 84 siklus. Angka ini mencakup semua pekerjaan termasuk masuk dan keluar ISR. Karena DR regular hanya menyimpan hasil terakhir, konversi berikutnya dapat mengganti nilai yang belum dibaca. F103 tidak memiliki flag overrun ADC seperti beberapa seri yang lebih baru.

**Contoh HAL interrupt** — gunakan konfigurasi satu rank dari Bab 6, aktifkan ADC1 and ADC2 global interrupt di NVIC dan pastikan `ADC1_2_IRQHandler` memanggil `HAL_ADC_IRQHandler(&hadc1)`. Sesudah kalibrasi, panggil `HAL_ADC_Start_IT(&hadc1)`. Di bawah ini versi callback khusus interrupt. Berkas contoh sudah menyediakan callback gabungan, jadi pilih salah satu.

```c
volatile uint16_t last_code;
volatile uint32_t irq_count;

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *h)
{
    if (h != &hadc1) return;
    last_code = (uint16_t)HAL_ADC_GetValue(h);
    ++irq_count;
}
```

Untuk pengukuran berikutnya, mulai lagi dari loop utama setelah nilai diambil. Untuk LL, aktifkan `LL_ADC_EnableIT_EOS(ADC1)`, lalu di handler bersama periksa sumber aktif dan flag sebelum membaca DR. Tangani juga ADC2 bila interrupt-nya diaktifkan.

```c
if (LL_ADC_IsEnabledIT_EOS(ADC1) && LL_ADC_IsActiveFlag_EOS(ADC1)) {
    last_code = LL_ADC_REG_ReadConversionData12(ADC1);
    ++irq_count;
}
```

Jangan memasukkan printf, FFT atau delay ke ISR. Pindahkan ke loop utama. Untuk mempertahankan setiap sampel, gunakan antrean atau DMA karena satu variabel last_code hanya menyimpan nilai terakhir.

### 8.2 Konfigurasi DMA1 Channel 1

Pada F103C8, permintaan regular ADC1 dipetakan ke DMA1 Channel 1. Untuk dua ADC dalam multimode, transfer gabungan tetap melalui DR milik ADC1. ADC2 pada perangkat ini tidak menyediakan jalur DMA independen.

| Parameter CubeMX | Satu ADC | Dual ADC |
|---|---|---|
| Direction | Peripheral to Memory | Peripheral to Memory |
| Peripheral Increment | Disabled | Disabled |
| Memory Increment | Enabled | Enabled |
| Data Width peripheral / memory | Half Word / Half Word | Word / Word |
| Buffer | `uint16_t samples[512]` | `uint32_t pairs[256]` |
| Length awal | 512 transfer | 256 transfer |
| Kapasitas contoh | 1.024 byte | 1.024 byte |
| Jumlah hasil ADC | 512 | 512 dalam 256 pasangan |

Pilih priority tinggi bila berkompetisi dengan kanal DMA lain. Priority DMA mengatur arbitrase transfer. Prioritas NVIC mengatur layanan CPU untuk interrupt. Periksa bahwa clock DMA aktif sebelum fungsi yang mengakses register DMA. Pada HAL, pastikan handle DMA terhubung ke `hadc1.DMA_Handle` melalui kode MSP.

**Contoh scan** — untuk urutan IN1 lalu IN2 dengan buffer halfword, hasil pasangan ke-$k$ berada di `samples[2*k]` dan `samples[2*k+1]`. Pilih panjang buffer dan setengah buffer yang habis dibagi jumlah rank agar satu sequence utuh berada dalam satu bagian.

### 8.3 Normal, circular dan contoh program

Normal berhenti memindahkan data setelah penghitung transfer mencapai nol. ADC dan timer dapat tetap berjalan. Hentikan keduanya secara eksplisit. Circular memuat ulang panjang transfer secara otomatis dan kembali ke indeks awal. HT berarti setengah transfer telah selesai, TC berarti satu putaran selesai, TE berarti terjadi kesalahan transfer.

**HAL, circular dengan TIM3** — gunakan 512 halfword, aktifkan DMA1 Channel 1 interrupt dan panggil `HAL_DMA_IRQHandler` untuk handle DMA ADC1 di handler yang dihasilkan. Kalibrasi sekali setelah inisialisasi, kemudian jalankan fungsi berikut.

```c
uint16_t samples[512] __attribute__((aligned(4)));
HAL_StatusTypeDef periodic_hal(void)
{
    HAL_StatusTypeDef rc = HAL_ADC_Start_DMA(&hadc1, (uint32_t *)samples, 512);
    if (rc != HAL_OK) return rc;
    rc = HAL_TIM_Base_Start(&htim3);
    if (rc != HAL_OK) HAL_ADC_Stop_DMA(&hadc1);
    return rc;
}
```

Parameter API HAL bertipe pointer 32 bit. Lebar transfer nyata mengikuti konfigurasi DMA. Mengirim `sizeof(samples)` sebagai Length pada contoh ini akan meminta 1.024 transfer dan dapat menulis melewati akhir array. Gunakan `sizeof samples / sizeof samples[0]`. Untuk berhenti gunakan `stop_periodic_hal()`.

**LL, circular dengan TIM3** — konfigurasi arah, lebar, mode, MINC dan NVIC dibuat CubeMX. Kalibrasi dengan `calibrate_ll(ADC1)` dan biarkan ADC aktif. Bagian penting dari `periodic_ll()` adalah memastikan alamat dan panjang sudah valid sebelum trigger pertama.

```c
LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_1);
LL_DMA_ClearFlag_GI1(DMA1);
LL_DMA_ConfigAddresses(DMA1, LL_DMA_CHANNEL_1,
    LL_ADC_DMA_GetRegAddr(ADC1, LL_ADC_DMA_REG_REGULAR_DATA),
    (uint32_t)ll_buffer, LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
LL_DMA_SetDataLength(DMA1, LL_DMA_CHANNEL_1, 512);
LL_DMA_EnableIT_HT(DMA1, LL_DMA_CHANNEL_1);
LL_DMA_EnableIT_TC(DMA1, LL_DMA_CHANNEL_1);
LL_DMA_EnableIT_TE(DMA1, LL_DMA_CHANNEL_1);
LL_DMA_EnableChannel(DMA1, LL_DMA_CHANNEL_1);
LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_UNLIMITED);
LL_ADC_REG_StartConversionExtTrig(ADC1, LL_ADC_REG_TRIG_EXT_RISING);
LL_TIM_EnableCounter(TIM3);
```

Pada proyek LL, panggil `dma_irq_ll()` dari `DMA1_Channel1_IRQHandler`. Fungsi di [adc_ll.c](Resources/ADC/adc_ll.c) menghapus flag yang sesuai dan mencatat jumlah HT/TC. Bila TE terjadi, fungsi menghentikan akuisisi. Hindari dua handler yang sama-sama menghapus flag kanal tersebut.

### 8.4 Waktu pemrosesan dan kepemilikan buffer

![Setelah HT, CPU mendapat akses ke A selama DMA mengisi B. Setelah TC, DMA kembali menulis A.](Resources/ADC/buffer.svg)

*Setelah HT, CPU mendapat akses ke A selama DMA mengisi B. Setelah TC, DMA kembali menulis A.*

Pada 100 kS/s, setiap 256 sampel tersedia waktu 2,56 ms. Rekaman penuh selesai setiap 5,12 ms. Dalam satu detik, HT dan TC masing-masing terjadi sekitar 195 kali. Untuk pulsa GPIO pada setiap HT dan TC, jarak antarpulsa sekitar 2,56 ms. Jika GPIO di-toggle pada kedua callback, satu periode lengkap menjadi 5,12 ms.

Gunakan penghitung kejadian atau nomor blok. Flag boolean yang sudah bernilai satu tidak akan menunjukkan adanya kejadian kedua. Perhatikan pula bahwa flag hardware dapat bergabung bila interrupt ditunda terlalu lama. Penghitung ISR saja tidak membuktikan semua hasil tersimpan.

1. Callback menandai bagian yang telah selesai dan mencatat nomor blok.
2. Loop utama membaca nomor tersebut dan memeriksa bagian yang sedang ditulis melalui CNDTR. Jika kesempatan sebelumnya sudah lewat, catat blok hilang.
3. Salin bagian stabil ke buffer kerja bila analisis memerlukan waktu panjang. Pastikan DMA tidak kembali menulis bagian itu selama penyalinan. Jika ragu, buang salinan dan tandai kegagalan.
4. Ukur durasi terburuk dengan GPIO. Jika penyalinan ditambah interupsi lain memerlukan 3 ms, batas 2,56 ms sudah terlampaui. Turunkan sample rate, tambah buffer atau kurangi pekerjaan.

`volatile` diperlukan untuk variabel status yang dibagikan dengan ISR tetapi tidak mencegah penimpaan RAM oleh DMA. Jangan menjeda CPU dengan breakpoint lalu menganggap isi buffer circular tetap konsisten.

## 9. Operasi dua ADC

### 9.1 Membandingkan mode

![RM0008, Gambar 29, hlm. 229. ADC1 menjadi master dalam mode ganda.](Resources/ADC/dual.png)

*RM0008, Gambar 29, hlm. 229. ADC1 menjadi master dalam mode ganda.*

![Perbandingan waktu sampling dan tata letak hasil. A dan B menunjukkan dua pin berbeda. Pada fast interleaved, A₁ dan A₂ menunjukkan urutan waktu pada satu pin.](Resources/ADC/modes.svg)

*Perbandingan waktu sampling dan tata letak hasil. A dan B menunjukkan dua pin berbeda. Pada fast interleaved, A₁ dan A₂ menunjukkan urutan waktu pada satu pin.*

| Mode | Masukan | Waktu sampling | Penggunaan |
|---|---|---|---|
| Independent | Satu atau lebih per ADC | Masing-masing dikonfigurasi sendiri | Tugas terpisah |
| Scan satu ADC | Beberapa pin | Berurutan | Sinyal lambat atau toleran terhadap selisih waktu |
| Dual regular simultaneous | Dua kanal berbeda | Bersamaan pada setiap pasangan rank | Tegangan dan arus |
| Fast interleaved | Satu kanal yang sama | ADC2 lebih dahulu, ADC1 menyusul 7 siklus | Meningkatkan sample rate satu input |
| Slow interleaved | Satu kanal yang sama | Bergantian setiap 14 siklus | Memberi waktu sampling lebih panjang |

![RM0008, Gambar 31, hlm. 230. Pasangan rank regular pada ADC1 dan ADC2 berjalan serentak.](Resources/ADC/sim.png)

*RM0008, Gambar 31, hlm. 230. Pasangan rank regular pada ADC1 dan ADC2 berjalan serentak.*

Untuk simultaneous, gunakan dua pin berbeda, sampling time sama dan jumlah rank sama agar setiap pasangan mudah dipetakan. Jangan menghubungkan kedua ADC ke nomor kanal fisik yang sama saat fase sampling tumpang tindih. Jika menguji respons kedua jalur memakai satu generator, bagi sinyal ke dua input fisik dengan driver yang mampu mengisi kedua kapasitor.

![RM0008, Gambar 32, hlm. 231. ADC2 mendahului ADC1 pada fast interleaved.](Resources/ADC/fast.png)

*RM0008, Gambar 32, hlm. 231. ADC2 mendahului ADC1 pada fast interleaved.*

Fast interleaved membatasi sampling time kurang dari tujuh siklus. Dari pilihan F103, gunakan **1,5 siklus**. Untuk operasi kontinu set CONT kedua ADC. Pada 12 MHz, jarak sampling hanya 583,33 ns. Pastikan sumber mampu mengisi kapasitor dalam 125 ns.

![RM0008, Gambar 33, hlm. 232. Slow interleaved memakai selang 14 siklus.](Resources/ADC/slow.png)

*RM0008, Gambar 33, hlm. 232. Slow interleaved memakai selang 14 siklus.*

Slow interleaved mengatur pengulangan internal setiap 28 siklus untuk masing-masing ADC. Biarkan CONT nonaktif sebagaimana dijelaskan RM0008 §11.9.4. Pilih sampling time kurang dari 14 siklus, misalnya 13,5. Sample rate gabungan pada 12 MHz sekitar 857,14 kS/s.

### 9.2 Inisialisasi, start dan stop

**HAL untuk pengukuran dua kanal** — di CubeMX pilih ADC1_IN1 pada PA1, ADC2_IN2 pada PA2, regular simultaneous, satu rank per ADC, right alignment dan 55,5 siklus. Gunakan external trigger TIM3 TRGO pada master, software start pada slave, CONT off dan DMA circular word/word. Atur TIM3 100 kHz. Kedua ADC menyelesaikan konversi secara paralel dalam sekitar 5,667 µs setelah sampling dimulai.

```c
ADC_MultiModeTypeDef cfg = { .Mode = ADC_DUALMODE_REGSIMULT };
if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK ||
    HAL_ADCEx_Calibration_Start(&hadc2) != HAL_OK ||
    HAL_ADCEx_MultiModeConfigChannel(&hadc1, &cfg) != HAL_OK)
    Error_Handler();

if (HAL_ADCEx_MultiModeStart_DMA(&hadc1, pairs, 256) != HAL_OK)
    Error_Handler();
if (HAL_TIM_Base_Start(&htim3) != HAL_OK) {
    HAL_ADCEx_MultiModeStop_DMA(&hadc1);
    Error_Handler();
}
```

Buffer `uint32_t pairs[256]` harus tetap hidup selama DMA aktif. Fungsi siap pakai `simultaneous_hal()` sudah mencakup langkah tersebut. Implementasi HAL F1 mengaktifkan kedua ADC melalui handle master. Untuk berhenti, panggil `HAL_TIM_Base_Stop(&htim3)` kemudian `HAL_ADCEx_MultiModeStop_DMA(&hadc1)` dan periksa hasil keduanya.

**LL untuk satu blok fast interleaved** — buat konfigurasi terpisah dengan kedua kanal IN1, mode `LL_ADC_MULTI_DUAL_REG_INTERL_FAST`, software trigger, CONT aktif pada keduanya, sampling 1,5 siklus, DMA normal word/word dan MINC. Untuk contoh polling TC ini, nonaktifkan IRQ DMA supaya flag tidak dihapus sebelum dibaca.

```c
if (!calibrate_ll(ADC1)) Error_Handler();
LL_ADC_Disable(ADC1);
if (!calibrate_ll(ADC2)) Error_Handler();
LL_ADC_Disable(ADC2);
fast_ll();
if (!finish_fast_ll()) Error_Handler();
```

Di [adc_ll.c](Resources/ADC/adc_ll.c), `fast_ll()` menyiapkan 512 transfer dari ADC1_DR, mengaktifkan kedua ADC, menunggu stabilisasi dan menjalankan master. `finish_fast_ll()` menunggu TC atau TE dengan batas iterasi, lalu menghentikan kedua ADC. Gunakan data hanya jika fungsi mengembalikan true. Normal DMA memastikan buffer tidak ditulis ulang setelah 512 transfer. Jeda sebelum start berikutnya membuat blok terpisah dalam waktu.

### 9.3 Membaca data gabungan

![Format satu kata 32 bit untuk right alignment. Setiap hasil efektif memiliki 12 bit.](Resources/ADC/pack.svg)

*Format satu kata 32 bit untuk right alignment. Setiap hasil efektif memiliki 12 bit.*

```c
uint32_t w = pairs[k];
uint16_t adc1 = (uint16_t)(w & 0x0FFFU);
uint16_t adc2 = (uint16_t)((w >> 16) & 0x0FFFU);
```

Untuk `w = 0x01230ABC`, ADC1 menghasilkan 0xABC = 2748 dan ADC2 menghasilkan 0x123 = 291. Pada simultaneous, keduanya memiliki indeks waktu yang sama. Pada fast interleaved, urutan kronologis dimulai dari **291 lalu 2748**. Urutan byte little-endian di memori tidak menentukan urutan waktu.

```c
uint16_t x[1024];
for (unsigned k = 0; k < 512; ++k)
    unpack_fast(ll_pairs[k], &x[2*k]);
```

Gunakan fungsi di [adc_math.h](Resources/ADC/adc_math.h). Letakkan buffer besar sebagai static atau global bila stack kecil. Untuk pengujian, masukkan ramp lambat atau sinus dengan kemiringan jelas dan periksa apakah urutan naik memiliki pola maju-mundur setiap dua sampel.

### 9.4 Mismatch antar-ADC

| Ketidakcocokan | Gejala | Percobaan |
|---|---|---|
| Offset | Kode ganjil dan genap memiliki rata-rata berbeda, spur dekat $f_s/2$ | Beri DC dan bandingkan mean masing-masing ADC |
| Gain | Selisih meningkat seiring amplitudo, muncul citra di $f_s/2-f_{in}$ | Ukur sedikitnya dua tegangan |
| Timing skew | Galat meningkat dengan frekuensi dan kemiringan sinyal | Ulangi pada beberapa frekuensi dengan amplitudo tetap |
| Bandwidth | Respons amplitudo dan fase dua jalur berubah berbeda | Sweep dan ukur rasio kompleks |

Misalkan pada dua tegangan yang sama ADC1 membaca 500 dan 3500, ADC2 membaca 514 dan 3484. Koreksi linear ADC2 ke skala ADC1 adalah $D'_2=500+(D_2-514)\times3000/2970$. Untuk kode 1999 hasilnya 2000. Hitung menggunakan tipe bertanda agar pengurangan tidak mengalami unsigned wrap. Uji kembali pada titik ketiga dan periksa sisa galat.

### 9.5 Memilih mode berdasarkan tujuan

Untuk 10 kHz dan target 10 sampel per periode pada dua jalur, dual simultaneous 100 kS/s per kanal adalah titik awal yang mudah dianalisis. Untuk satu gelombang 200 kHz, fast interleaved 1,714 MS/s memberikan sekitar 8,57 sampel per periode. Sebelum memilihnya, periksa impedansi sumber, aliasing dan mismatch. Jika tujuan utamanya resolusi frekuensi pada sinyal lambat, gunakan trigger lebih rendah dan rekaman lebih panjang.


## 10. Karakterisasi dan validasi ADC

### 10.1 Uji DC, histogram dan linearitas

Tujuan uji DC adalah memisahkan tiga pertanyaan. Apakah rata-rata hasil mendekati nilai referensi? Seberapa besar variasi hasil jika input dijaga konstan? Apakah hubungan kode dengan tegangan tetap linear di seluruh rentang?

![DS5319, Gambar 37, hlm. 76. Definisi error offset, gain dan linearitas pada kurva transfer.](Resources/ADC/error.png)

*DS5319, Gambar 37, hlm. 76. Definisi error offset, gain dan linearitas pada kurva transfer.*

1. Ukur VDDA dan suhu sekitar. Pilih satu konfigurasi clock, sampling time dan trigger. Rekam revisi firmware agar pengujian bisa diulang.
2. Hubungkan sumber DC berimpedansi rendah. Uji titik sekitar 10%, 50% dan 90% skala. Tambahkan titik dekat kedua ujung untuk memeriksa saturasi. Gunakan multimeter untuk memperoleh tegangan aktual pada pin.
3. Setelah stabil, ambil sedikitnya 1.024 sampel per titik sebagai awal. Hitung mean, simpangan baku, minimum, maksimum dan histogram. Ulangi dengan beban digital berbeda.
4. Bandingkan rata-rata terhadap referensi. Gunakan dua titik untuk kalibrasi gain dan offset, lalu nilai residu pada titik yang tidak dipakai saat fitting.

Untuk deret kode $D_i$, hitung rata-rata dan noise RMS setelah komponen DC dihilangkan.

$$
\bar D=\frac{1}{N}\sum_i D_i,\qquad
D_{noise,rms}=\sqrt{\frac{1}{N}\sum_i(D_i-\bar D)^2}.
$$

Contoh histogram sintetis berisi 100 hasil.

| Kode | 2046 | 2047 | 2048 | 2049 | 2050 |
|---|---:|---:|---:|---:|---:|
| Jumlah | 2 | 18 | 60 | 18 | 2 |

Mean = 2048. Varians = $(2\times4+18+18+2\times4)/100=0{,}52$ kode². Noise RMS sekitar 0,721 LSB atau 0,581 mV pada VDDA 3,30 V. Rentang peak-to-peak adalah empat LSB. Jika sampel berkorelasi, menambah jumlah sampel tidak selalu menurunkan noise rata-rata sesuai $1/\sqrt N$.

**Contoh C untuk statistik satu blok** — gunakan algoritma Welford agar tidak perlu menyimpan jumlah kuadrat kode mentah. Hitung sesudah buffer stabil.

```c
double mean = 0.0, m2 = 0.0;
for (unsigned i = 0; i < n; ++i) {
    double delta = x[i] - mean;
    mean += delta / (i + 1U);
    m2 += delta * (x[i] - mean);
}
double rms_code = n ? sqrt(m2 / n) : 0.0;
```

Untuk estimasi simpangan baku sampel, gunakan pembagi $N-1$ bila $N>1$. Histogram lengkap 4.096 bin dengan penghitung 32 bit memerlukan 16 KiB. SRAM C8 hanya 20 KiB. Untuk uji DC, simpan rentang sempit di sekitar mean dan penghitung di luar rentang, atau lakukan analisis setelah akuisisi.

**DNL dan INL** — misalkan $T_k$ adalah tegangan transisi memasuki kode $k$. Lebar kode $W_k=T_{k+1}-T_k$. DNL dalam LSB dihitung sebagai $W_k/q-1$. Lebar 1,2 LSB memberi DNL +0,2 LSB. Kode dengan lebar nol memiliki DNL −1 LSB dan tidak muncul sebagai rentang tegangan.

INL mengukur selisih antara posisi transisi aktual dan garis acuan setelah koreksi yang disepakati. Nyatakan apakah menggunakan *endpoint* atau *best fit*. Untuk uji *code density*, gunakan ramp linear yang mencakup rentang ADC, banyak sampel per kode dan abaikan bin ujung yang terpotong. Jika ekspektasi 200 hit per kode dan sebuah bin berisi 230, estimasi DNL sekitar +0,15 LSB. Histogram sinus memerlukan distribusi acuan sinus. Histogram DC saja tidak bisa menentukan DNL seluruh ADC.

### 10.2 Uji sinus dan FFT

Gunakan sinus dengan distorsi sumber lebih kecil daripada distorsi yang ingin diukur. Pertahankan bias DC agar kedua puncak tidak terpotong. Untuk uji awal, atur rentang sekitar 0,3 hingga 3,0 V dan bandingkan amplitudo pada pin dengan osiloskop.

Sampling koheren terjadi bila $f_{in}=k f_s/N$ dengan $k$ bilangan bulat. Untuk $N=1024$, $f_s=100000$ dan $k=103$, pilih 10.058,59375 Hz. Karena 103 dan 1024 relatif prima, titik fase tersebar baik. Cek frekuensi aktual sumber. Perbedaan kecil antara clock DDS dan ADC dapat menghasilkan kebocoran spektrum.

1. Periksa timestamp atau laju timer, urutan data, saturasi dan blok yang hilang.
2. Kurangi mean sinyal. Gunakan rectangular window untuk rekaman koheren. Jika tidak koheren, mulai dengan Hann.
3. Hitung FFT dan ambil spektrum satu sisi untuk input real. Untuk bin selain DC dan Nyquist, amplitudo puncak satu sinus tepat di pusat bin adalah $2|X[k]|/\sum_n w[n]$ untuk FFT tanpa normalisasi.
4. Bagi amplitudo puncak sinus dengan $\sqrt2$ untuk RMS. Untuk perkiraan daya noise, gunakan normalisasi energi window berbasis $\sum w[n]^2$. Koreksi amplitudo dan koreksi noise berbeda.
5. Kelompokkan seluruh main lobe fundamental serta harmonisa. Hindari memasukkan leakage fundamental ke noise. Lipat harmonisa di atas Nyquist menggunakan rumus aliasing Bab 2.

![Ilustrasi spektrum relatif. Tinggi setiap komponen menunjukkan level terhadap fundamental.](Resources/ADC/spectrum.svg)

*Ilustrasi spektrum relatif. Tinggi setiap komponen menunjukkan level terhadap fundamental.*

Sebagai contoh, harmonisa ketiga input 21 kHz pada 100 kS/s secara fisik berada di 63 kHz dan muncul di 37 kHz. Jika garis 37 kHz dianggap noise acak, hasil THD dan SNR sama-sama keliru. Zero padding memperhalus tampilan grafik, sedangkan kemampuan memisahkan dua frekuensi tetap bergantung pada panjang rekaman dan window.

### 10.3 SNR, THD, SINAD, ENOB dan SFDR

Gunakan besaran RMS yang sudah dinormalisasi secara konsisten. Misalkan $S$ adalah fundamental, $H$ akar jumlah kuadrat harmonisa yang dipilih, $N_r$ noise tanpa DC, fundamental dan harmonisa tersebut, serta $P$ amplitudo spur terbesar selain DC dan fundamental.

| Parameter | Rumus | Interpretasi |
|---|---|---|
| SNR | $20\log_{10}(S/N_r)$ | Rasio fundamental terhadap noise |
| THD | $20\log_{10}(H/S)$ | Total harmonisa relatif terhadap fundamental |
| SINAD | $20\log_{10}(S/\sqrt{N_r^2+H^2})$ | Pengaruh gabungan noise dan distorsi |
| ENOB | $(SINAD-1{,}76)/6{,}02$ | Perkiraan bit efektif untuk sinus mendekati full scale |
| SFDR | $20\log_{10}(S/P)$ | Jarak ke komponen pengganggu terbesar dalam dBc |

**Contoh numerik** — gunakan fundamental 1,000 V RMS, noise 0,8 mV RMS, harmonisa kedua 0,3 mV RMS dan ketiga 0,4 mV RMS. Misalkan tidak ada spur individual lain yang lebih besar dari 0,4 mV.

- $H=\sqrt{0{,}3^2+0{,}4^2}=0{,}5$ mV RMS.
- SNR = 61,94 dB dan THD = −66,02 dB.
- Noise dan distorsi gabungan = 0,9434 mV RMS. SINAD = 60,51 dB.
- ENOB dari SINAD langsung sekitar 9,76 bit. SFDR = 67,96 dBc.

Untuk 3,30 V full scale, sinus maksimum ideal sekitar 1,167 V RMS. Input 1 V RMS berada sekitar −1,34 dBFS. Laporkan level ini bersama ENOB. Jika melaporkan ENOB yang dinormalisasi terhadap full scale dengan asumsi daya error tetap, tambahkan 1,34 dB ke SINAD sebelum menghitung. Cantumkan metode, bandwidth dan jumlah harmonisa. Lihat [Analog Devices MT-003](https://www.analog.com/media/en/training-seminars/tutorials/MT-003.pdf).

### 10.4 Perbandingan konfigurasi dan kalibrasi sistem

Uji satu variabel setiap kali. Pertahankan amplitudo dan frekuensi sumber, beban, penguatan, filter, titik ground dan bandwidth analisis. Saat membandingkan dua sample rate, gunakan durasi pengamatan yang sama atau jelaskan perbedaan jarak bin. Bandingkan noise dalam bandwidth yang sama.

| Pengujian | Variabel yang diubah | Hasil yang diperiksa |
|---|---|---|
| DC tetap | Sampling time 1,5 sampai 239,5 siklus | Bias dan sebaran kode |
| Sinus tetap | Satu ADC vs fast interleaved | Citra spektrum, SINAD dan urutan data |
| Dua jalur | Frekuensi sumber | Gain relatif dan perbedaan fase |
| Stabilitas | Waktu setelah power-up | Drift VDDA dan offset |

Kalibrasi dua titik untuk seluruh jalur menggunakan tegangan terukur $V_a,V_b$ dan mean kode $D_a,D_b$.

$$
V(D)=V_a+(D-D_a)\frac{V_b-V_a}{D_b-D_a}.
$$

Contoh $V_a=0{,}300$ V, $D_a=382$, $V_b=2{,}900$ V dan $D_b=3592$. Untuk $D=1987$, hasilnya 1,600 V. Uji di 1,0 dan 2,2 V untuk melihat residu. Simpan koefisien per jalur dan per gain. Ulangi bila referensi atau rangkaian berubah.

### 10.5 Format pencatatan hasil

| Parameter | Kondisi atau nilai target | Hasil pengukuran |
|---|---|---|
| Papan, firmware dan suhu | Revisi dan commit | — |
| VDDA dan sumber referensi | 3,30 V nominal | — |
| ADCCLK, mode, rank dan sampling time | 12 MHz, satu rank, 55,5 siklus | — |
| Timer dan jumlah sampel | 100 kS/s, 1.024 sampel | — |
| Frekuensi, Vpp dan bias pada pin | Catat dari sumber | — |
| Mean, noise RMS, minimum dan maksimum | Kode dan mV | — |
| Window, bandwidth dan harmonisa | Nyatakan metode | — |
| SINAD, ENOB dan SFDR | dB, bit, dBc | — |
| Blok hilang dan error DMA | Target nol | — |

Bedakan variasi pengulangan dari ketidakpastian referensi. Jika dua komponen ketidakpastian standar independen masing-masing 0,4 mV dan 0,7 mV, gabungannya $\sqrt{0{,}4^2+0{,}7^2}=0{,}806$ mV. Jangan langsung memasukkan batas maksimum datasheet sebagai simpangan baku. Tentukan model distribusinya dan periksa korelasi, terutama saat dua kanal memakai VDDA yang sama.

## 11. Penerapan pada pengukuran impedansi dan tomografi

### 11.1 Sinkronisasi sumber dan ADC

```mermaid
flowchart LR
 S["AD9833"] --> A["Pengondisi eksitasi"]
 A --> D["Beban uji"]
 D --> V["Penguat tegangan"]
 D --> I["Shunt dan penguat arus"]
 V --> X["ADC1 • PA1"]
 I --> Y["ADC2 • PA2"]
 T["TIM3 TRGO"] --> X
 T --> Y
 X --> M["Pasangan data DMA"]
 Y --> M
 M --> Q["I/Q → V kompleks, I kompleks → Z"]
```

Diagram memperlihatkan jalur pengukuran konseptual untuk beban pasif di meja kerja. Pada F103, trigger hardware masuk melalui ADC1 sebagai master dual regular simultaneous. Perhatikan batas common-mode penguat dan tegangan maksimum di kedua pin.

Clock MCLK pada [AD9833](TN5-ad9833-dan-komunikasi-spi-pada-mikrokontroler.md) menentukan frekuensi eksitasi. TIM3 menentukan sample rate. Mengirim perintah SPI dan memulai TIM3 pada waktu berdekatan belum menjamin kedua clock koheren. Jika beda frekuensi terhadap referensi digital sebesar 0,2 Hz, fase relatif bergeser $360\times0{,}2\times0{,}1=7{,}2°$ dalam 100 ms.

Gunakan satu referensi clock bila desain memungkinkan, ukur frekuensi aktual atau rekam jalur referensi bersamaan. Untuk rasio tegangan dan arus, fase awal bersama dapat saling menghilangkan jika kedua jalur memakai blok serta referensi demodulasi yang sama. Ketidakcocokan filter dan perbedaan waktu sampling tetap perlu dikalibrasi.

### 11.2 Dari kode ADC ke tegangan dan arus

Untuk penguat tegangan dengan gain $G_V$, jalur arus dengan gain $G_I$ serta resistor shunt $R_s$,

$$
v[n]=\frac{V_{ADC1}[n]-B_V}{G_V},\qquad
i[n]=\frac{V_{ADC2}[n]-B_I}{G_I R_s}.
$$

Jika tegangan setelah pengurangan bias pada ADC1 adalah 0,8 V dan gain 2, tegangan beban 0,4 V. Untuk ADC2 sebesar 0,2 V, gain 10 dan shunt 10 Ω, arus 2 mA. Pada beban resistif ideal, bila keduanya merupakan amplitudo sejenis, magnitudo impedansi 200 Ω. Pembagian sampel sesaat di sekitar arus nol sangat sensitif terhadap noise. Gunakan rasio fasor untuk kasus umum.

![Satu periode 10 kHz berlangsung 100 µs. Pergeseran 8,33 µs setara sekitar 30°.](Resources/ADC/phase.svg)

*Satu periode 10 kHz berlangsung 100 µs. Pergeseran 8,33 µs setara sekitar 30°.*

Jika ADC arus mengambil sampel $\Delta t$ lebih lambat tetapi diperlakukan seolah bersamaan, komponen arus untuk konvensi $e^{j\omega t}$ mendapat tambahan fase $+\omega\Delta t$. Fase $V/I$ terukur menjadi terlalu kecil sebesar $\omega\Delta t$. Pada 10 kHz, selisih 1 µs memberi 3,6°, dan selisih 5,667 µs pada contoh scan memberi 20,4°. Arah koreksi berbalik jika urutan kanal ditukar.

### 11.3 Demodulasi I/Q dan validasi beban

Gunakan konvensi yang konsisten dengan [TN3 tentang pengukuran impedansi](TN3-pengukuran-impedansi-dengan-demodulasi-iq.md). Untuk satu bin koheren $k$ dan $N$ sampel, fasor dengan skala amplitudo puncak adalah

$$
X=\frac{2}{N}\sum_{n=0}^{N-1}x[n]\left[\cos(2\pi kn/N)-j\sin(2\pi kn/N)\right].
$$

Contoh berikut menggunakan [adc_math.h](Resources/ADC/adc_math.h). Ambil 1.000 pasangan simultan pada 100 kS/s dan sumber koheren 1 kHz sehingga $k=10$. Siapkan buffer 1.000 kata dan ubah panjang DMA bila menggunakan fungsi pada Bab 9. Salin hanya pasangan yang berasal dari blok lengkap dan stabil.

```c
#include "adc_math.h"
#include <stdbool.h>

bool impedance_1k(const uint32_t *data, double *zr, double *zi)
{
    static uint16_t v[1000], i[1000];
    for (unsigned n = 0; n < 1000; ++n) {
        v[n] = data[n] & 0xFFFU;
        i[n] = (data[n] >> 16) & 0xFFFU;
    }
    iq_t V = adc_bin(v, 1000, 10);
    iq_t I = adc_bin(i, 1000, 10);
    double den = I.re * I.re + I.im * I.im;
    if (den < 25.0) return false;
    double scale = 10.0 * 10.0 / 2.0; /* GI × Rs / GV */
    *zr = scale * (V.re * I.re + V.im * I.im) / den;
    *zi = scale * (V.im * I.re - V.re * I.im) / den;
    return true;
}
```

Hasil berada dalam ohm jika skala volt per kode kedua ADC sama. Pada bin koheren non-DC, bias konstan hilang dalam penjumlahan. Untuk rekaman tidak koheren, estimasikan bias, gunakan frekuensi aktual, dan evaluasi leakage. Ambang lima kode puncak di atas hanya contoh. Tentukan batas arus minimum dari noise aktual, cek clipping, dan tolak rekaman bermasalah.

Fungsi `adc_bin` memanggil sin dan cos untuk memudahkan pembacaan rumus. Cortex-M3 tidak memiliki FPU. Lakukan perhitungan sesudah akuisisi untuk latihan, sertakan `libm`, lalu ukur waktu eksekusi. Untuk proses kontinu gunakan tabel referensi yang sudah dihitung, accumulator dengan rentang memadai dan pemeriksaan overflow. Buffer input 4.000 byte dan dua array tambahan 4.000 byte perlu diperhitungkan dalam anggaran SRAM.

**Uji resistor** — gunakan resistor terukur 1 kΩ. Bila hasil 980 Ω ∠−2°, faktor koreksi kompleks untuk konfigurasi tersebut sekitar 1,0204 ∠+2°. Uji dengan resistor kedua. Satu faktor per frekuensi hanya mengompensasi error multiplikatif yang stabil.

**Uji RC seri** — untuk $R=1$ kΩ, $C=100$ nF dan $f=1$ kHz, $Z=R-j/(2\pi fC)=1000-j1591{,}55$ Ω. Magnitudo sekitar 1.879,64 Ω dan fase −57,86°. Jika tanda fase terbalik, periksa polaritas penguat arus, urutan kanal dan tanda komponen kuadratur.

### 11.4 Perpindahan kanal tomografi

Saat multiplexer berpindah, muatan parasitik, impedansi objek dan respons penguat dapat menimbulkan transien lebih panjang daripada sampling time ADC. Ukur respons langkah pada pasangan kanal dengan perubahan terbesar. Tetapkan batas galat, misalnya 0,1% dari nilai stabil, lalu tentukan waktu tunggu yang memenuhi batas tersebut.

```mermaid
flowchart LR
 A["Pilih jalur"] --> B["Tunggu settling"]
 B --> C["Buang sampel transien"]
 C --> D["Rekam N pasangan"]
 D --> E["Periksa clipping dan arus"]
 E --> F["Hitung Z dan simpan indeks"]
 F --> A
```

Jika settling terukur 120 µs pada 100 kS/s, buang sedikitnya 12 pasangan bila ADC terus berjalan sejak perpindahan. Bila timer baru dimulai setelah menunggu 120 µs, hindari menghitung waktu yang sama dua kali. Tambahkan margin berdasarkan pengukuran. Dengan 1.000 pasangan valid, durasi minimum satu konfigurasi sekitar 10,12 ms. Untuk 16 konfigurasi, satu putaran membutuhkan sedikitnya 161,92 ms atau sekitar 6,18 putaran/s sebelum overhead switching dan pemrosesan.

## 12. Diagnosis dan referensi

### 12.1 Gejala, pemeriksaan dan tindakan

| Gejala | Pemeriksaan pertama | Tindakan lanjutan |
|---|---|---|
| Selalu nol | Ukur PA1 terhadap VSSA | Periksa GPIO analog, kanal, ADON dan EOC |
| Selalu 4095 | Periksa tegangan pin dan VDDA | Kurangi gain atau bias dan periksa alignment |
| Nilai mengikuti kanal sebelumnya | Ubah urutan rank | Perpanjang sampling atau gunakan buffer penguat |
| Polling timeout | Periksa SWSTART atau EXTTRIG dan timer | Pastikan tick HAL berjalan dan DR tidak dibaca debugger |
| Hanya satu blok masuk | Periksa CNDTR dan mode normal | Siapkan ulang transfer atau pilih circular |
| DMA tidak bergerak | Periksa clock, kanal, EN dan CR2.DMA | Cocokkan CPAR dengan ADC1_DR dan CMAR dengan array |
| Callback tidak dipanggil | Periksa HTIF, TCIF, TEIF dan NVIC | Telusuri handler DMA, handle HAL dan callback |
| Data bergeser satu kanal | Periksa panjang sequence dan buffer | Mulai ulang pada batas rank dan cek lebar transfer |
| Sampel ganjil-genap terbalik | Periksa urutan ADC2 lalu ADC1 | Uji dengan ramp dan periksa ekstraksi 32 bit |
| Frekuensi tepat dua kali target | Periksa pengali clock timer APB | Hitung kembali PSC dan ARR |
| Amplitudo turun pada frekuensi tinggi | Ukur sinyal sebelum dan sesudah filter | Periksa bandwidth, settling dan respons sumber |
| Fase berubah antarblok | Periksa koherensi clock dan sampel hilang | Gunakan referensi simultan dan validasi urutan blok |
| Spur dekat setengah sample rate | Bandingkan mean ADC1 dan ADC2 | Kalibrasi offset per ADC dan ulangi uji |

### 12.2 Urutan pemeriksaan di meja kerja

1. **Pin dan catu** — ukur VDDA, VSSA, bias, Vpp dan rentang input dengan multimeter dan osiloskop.
2. **Satu konversi** — baca satu tegangan DC melalui polling. Periksa register konfigurasi tanpa membaca DR terus-menerus.
3. **Waktu** — ukur periode timer. Periksa apakah jumlah hasil sesuai frekuensi trigger dikalikan jumlah rank.
4. **RAM** — pakai DMA normal untuk satu blok. Jangan mulai dari circular jika susunan sampel masih diragukan.
5. **Dua ADC** — beri level yang berbeda pada dua pin untuk simultaneous atau satu sinus pada fast interleaved. Periksa kedua halfword.
6. **Validasi sistem** — gunakan resistor lalu RC, ulangi pada beberapa frekuensi dan catat variasi antarpengulangan.

### 12.3 Ringkasan fungsi dan persamaan

| Operasi | HAL STM32F1 | LL STM32F1 |
|---|---|---|
| Kalibrasi | `HAL_ADCEx_Calibration_Start` | `LL_ADC_Enable`, RSTCAL, `LL_ADC_StartCalibration` |
| Start software | `HAL_ADC_Start` | `LL_ADC_REG_StartConversionSWStart` |
| Tunggu dan baca | `HAL_ADC_PollForConversion`, `HAL_ADC_GetValue` | `LL_ADC_IsActiveFlag_EOS`, `LL_ADC_REG_ReadConversionData12` |
| Interrupt | `HAL_ADC_Start_IT`, `HAL_ADC_IRQHandler` | `LL_ADC_EnableIT_EOS` dan handler aplikasi |
| DMA | `HAL_ADC_Start_DMA` | `LL_DMA_ConfigAddresses`, `LL_DMA_SetDataLength`, `LL_ADC_REG_SetDMATransfer` |
| Start timer | `HAL_TIM_Base_Start` | `LL_TIM_EnableCounter` |
| Dual DMA | `HAL_ADCEx_MultiModeStart_DMA` | DUALMOD, DMA word dan start melalui ADC1 |
| Stop | `HAL_ADC_Stop_DMA` atau `HAL_ADCEx_MultiModeStop_DMA` | Hentikan trigger, nonaktifkan ADC dan DMA, bersihkan flag |

| Besaran | Persamaan | Unit |
|---|---|---|
| Lebar satu kode | $V_{DDA}/4096$ | V/LSB |
| Waktu satu rank | $(S+12{,}5)/f_{ADC}$ | s |
| Update timer | $f_{TIM}/[(PSC+1)(ARR+1)]$ | Hz |
| Durasi blok | $N/f_s$ | s |
| Jarak bin | $f_s/N$ | Hz |
| Besar selisih fase | $360 f\Delta t$ | derajat |
| Impedansi kompleks | $Z=V/I$ | Ω |

### 12.4 Berkas latihan

| Berkas | Isi |
|---|---|
| [adc_hal.c](Resources/ADC/adc_hal.c) | Polling, interrupt, DMA periodik dan dual simultaneous |
| [adc_ll.c](Resources/ADC/adc_ll.c) | Kalibrasi, polling, DMA circular, handler dan fast interleaved |
| [adc_math.h](Resources/ADC/adc_math.h) | Konversi mV, pengurutan sampel dan perhitungan satu bin I/Q |
| [adc_test.c](Resources/ADC/adc_test.c) | Uji fungsi matematika menggunakan data sintetis |

Untuk menjalankan uji matematika dari direktori repositori pada komputer dengan GCC, gunakan perintah berikut. Program selesai dengan status nol jika semua assertion terpenuhi. Jangan tambahkan `adc_test.c` ke target firmware karena berkas ini memiliki fungsi `main` sendiri.

```sh
cd Elektro/Resources/ADC
gcc -std=c11 -Wall -Wextra -Werror adc_test.c -lm -o /tmp/adc_test
/tmp/adc_test
```

Modul HAL dan LL merupakan contoh integrasi untuk proyek CubeMX. Konfigurasi clock, GPIO, timer, DMA, NVIC serta startup mengikuti skenario yang dipilih. Uji kompilasi modul dan uji matematika tidak membuktikan koneksi fisik atau performa analog. Gunakan langkah pada Bab 12.2 untuk validasi perangkat.

### Acuan teknis

- [DS5319 — STM32F103x8/xB](https://www.st.com/resource/en/datasheet/stm32f103c8.pdf), khususnya pinout LQFP48, Tabel 47–51 dan diagram input analog.
- [RM0008 — Reference manual](https://www.st.com/resource/en/reference_manual/rm0008-stm32f101xx-stm32f102xx-stm32f103xx-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf), khususnya Bab 11, register DMA, RCC dan timer.
- [AN2834 — How to optimize the ADC accuracy in the STM32 MCUs](https://www.st.com/resource/en/application_note/an2834-how-to-optimize-the-adc-accuracy-in-the-stm32-mcus-stmicroelectronics.pdf) untuk desain analog dan sumber error.
- [Driver STM32CubeF1](https://github.com/STMicroelectronics/stm32f1xx-hal-driver) untuk implementasi HAL dan LL. Contoh mengacu pada STM32CubeF1 v1.8.7.
- [MT-003 — SINAD, ENOB, SNR, THD dan SFDR](https://www.analog.com/media/en/training-seminars/tutorials/MT-003.pdf) untuk definisi pengukuran dinamis.
- [TN2 — Osiloskop Hantek](TN2-otomatisasi-osiloskop-hantek-6022bl-dengan-python.md) untuk pengukuran pembanding.
