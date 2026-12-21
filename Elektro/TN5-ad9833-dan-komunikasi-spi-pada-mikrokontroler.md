# AD9833 dan komunikasi SPI pada mikrokontroler

## 1. Pendahuluan

AD9833 menghasilkan sinus, segitiga atau gelombang kotak dari clock referensi. Mikrokontroler cukup mengirim parameter melalui tiga kabel digital. Setelah konfigurasi selesai, keluaran tetap berjalan selama catu dan clock referensi tersedia. CPU dapat mengerjakan tugas lain tanpa mengirim setiap sampel gelombang.

**Target praktikum** adalah menghasilkan sinus 1 kHz, membuktikan kelima perintahnya dengan logic analyzer, lalu berpindah ke 10 kHz tanpa mengulang reset. Contoh memakai modul dengan osilator **25 MHz**. Periksa tulisan pada osilator atau skema modul sebelum memakai angka ini.

Semua gambar di bawah adalah ilustrasi teknis yang dibuat untuk catatan ini. Bentuk sinyal ideal membantu membaca pengukuran di meja kerja. Tautan ke gambar dan spesifikasi pabrikan mengacu pada [datasheet AD9833 Rev. G](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9833.pdf).

## 2. DDS

### 2.1 Mengapa ada dua clock?

| Sinyal | Sumber | Fungsi | Jika berhenti |
|---|---|---|---|
| MCLK | Osilator modul atau sumber clock eksternal | Menentukan laju perhitungan sampel DDS | Fase tidak lagi maju |
| SCLK | SPI mikrokontroler | Menggeser perintah ke IC | Konfigurasi terakhir tetap berlaku |

Misalnya, MCLK 25 MHz berarti satu langkah setiap 40 ns. SCLK 1 MHz berarti satu bit per µs selama transaksi. Menurunkan SCLK menjadi 500 kHz menggandakan waktu pengiriman perintah. Frekuensi sinus tetap sama.

![Jalur akumulator fase, penambahan offset dan DAC](Resources/AD9833/dds.svg)

*Gambar 1. Jalur sinus yang disederhanakan dari [diagram blok pabrikan, hlm. 1](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9833.pdf#page=1).*

### 2.2 Akumulator fase

Bayangkan satu putaran dibagi menjadi 2²⁸ posisi. Setiap tepi naik MCLK, akumulator menambahkan bilangan bulat N dari register frekuensi aktif. Saat melewati posisi terakhir, hitungan kembali ke awal dengan mempertahankan sisanya. Prinsip ini disebut *direct digital synthesis* (DDS).

$$
A_{k+1}=(A_k+N)\bmod 2^{28}
$$

Untuk jalur sinus, 12 bit atas fase digunakan bersama offset P. Pemetaan sinus menghasilkan nilai untuk DAC 10 bit. Model matematis relatifnya adalah

$$
y_k \approx \sin\left(2\pi\left[\frac{A_k}{2^{28}}+\frac{P}{4096}\right]\right).
$$

N mengatur seberapa jauh fase maju pada setiap langkah. P menggeser posisi gelombang tanpa mengubah laju tersebut. Perubahan P secara tiba-tiba dapat membuat tegangan sesaat meloncat.

$$
f_{out}=\frac{N f_{MCLK}}{2^{28}},\qquad
N=\operatorname{round}\left(\frac{f_{target}2^{28}}{f_{MCLK}}\right)
$$

Pada 25 MHz, satu langkah frekuensi bernilai **0,09313226 Hz**. Pembulatan ideal memberi galat paling besar setengah langkah. Akurasi osilator ikut menentukan hasil. Bila MCLK sebenarnya 20 ppm lebih tinggi, frekuensi keluaran juga naik sekitar 20 ppm untuk N yang sama.

![Perbandingan tangga DAC pada 20 dan 5 sampel per periode](Resources/AD9833/samples.svg)

*Gambar 2. Garis tipis menunjukkan sinus ideal. Tangga menunjukkan nilai yang dipertahankan antarsampel.*

Pada 25 MHz, sinus 1 MHz memperoleh 25 sampel per periode, sedangkan 5 MHz hanya memperoleh lima. Batas Nyquist 12,5 MHz bukan jaminan kemurnian sinus. Pilih frekuensi di bawah setengah MCLK dan evaluasi citra spektrum, harmonisa serta filter rekonstruksi. Bandingkan dengan [grafik karakteristik tipikal, hlm. 7–10](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9833.pdf#page=7).

## 3. Sambungan

![Pinout IC AD9833 tampak atas](Resources/AD9833/pinout.svg)

*Gambar 3. Titik menandai pin 1 pada IC MSOP-10. Urutan header modul dapat berbeda. [Fungsi pin, hlm. 6](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9833.pdf#page=6).*

![Hubungan pin SPI umum ke modul AD9833](Resources/AD9833/wiring.svg)

*Gambar 4. Tiga jalur kendali dan ground bersama. Tambahkan catu sesuai spesifikasi modul.*

| Mikrokontroler / alat | Modul | Pin IC | Keterangan |
|---|---|---|---|
| GPIO output atau CS manual | FSYNC / SYNC | 8 | Aktif rendah, awal tinggi |
| SPI SCK | SCLK / CLK | 7 | Clock serial dari MCU |
| SPI MOSI / COPI | SDATA / DAT | 6 | Data menuju AD9833 |
| Ground | GND | 4 dan 9 | DGND dan AGND pada IC |
| Catu yang sesuai | VCC / VDD | 2 | Periksa juga tegangan osilator modul |
| Osiloskop | OUT / VOUT | 10 | Keluaran sinyal |
| Osilator | MCLK | 5 | Biasanya sudah terpasang pada modul |

- IC menerima VDD 2,3–5,5 V. Modul dapat memiliki batas berbeda karena osilator, regulator atau penguat. Periksa ambang logika terhadap tegangan GPIO. Gunakan penerjemah level bila diperlukan.
- Untuk IC lepas, ikuti rangkaian COMP, CAP/2.5V, bypass VDD dan tata ground pada [deskripsi pin dan aplikasi pabrikan](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9833.pdf#page=6). Jangan menghubungkan dua sumber MCLK ke jalur yang sama.
- AD9833 tidak memiliki MISO. Pada bus bersama, gunakan FSYNC terpisah untuk setiap perangkat dan pastikan semua perangkat lain tidak terpilih. Atur mode SPI sebelum menurunkan FSYNC.
- Untuk pengamatan pertama, gunakan input osiloskop berimpedansi tinggi dengan kopling DC. Catat amplitudo dan offset. Keluaran DAC memiliki bias DC dan impedansi keluaran terbatas. Beban 50 Ω dapat mengubah amplitudo secara nyata.

## 4. SPI

### 4.1 Pengaturan awal yang mudah diperiksa

| Parameter | Pilihan |
|---|---|
| Peran MCU | Controller / master |
| Mode | **2**, CPOL = 1 dan CPHA = 0 |
| Clock awal | 1 MHz, idle tinggi |
| Urutan | MSB dahulu, D15 sampai D0 |
| Ukuran | 16 bit atau dua transfer 8 bit dalam satu frame |
| Chip select | GPIO manual, aktif rendah, tanpa pulsa di antara byte |

AD9833 membaca SDATA pada **tepi turun SCLK**. Dalam mode 2, bit pertama harus sudah stabil sebelum tepi pertama. Untuk bit berikutnya, pengirim biasanya mengubah data pada tepi naik. Jika API memakai istilah *first edge*, pilih tepi pertama dengan polaritas idle tinggi.

![Diagram waktu SPI untuk kata kontrol 2100](Resources/AD9833/spi-2100.svg)

*Gambar 5. Baca SDATA pada setiap garis jingga dari kiri ke kanan. Delapan bit pertama adalah 00100001, lalu 00000000.*

1. Siapkan SCLK tinggi dan FSYNC tinggi. Turunkan FSYNC.
2. Kirim byte atas 0x21. Pertahankan FSYNC rendah walaupun periferal berhenti sebentar sebelum byte berikutnya.
3. Kirim byte bawah 0x00. Tunggu sampai bit terakhir benar-benar keluar dari shift register. Flag buffer kosong saja belum tentu cukup.
4. Naikkan FSYNC sesudah tepi turun ke-16 dan waktu hold terpenuhi. Untuk awal praktikum, pisahkan setiap kata dengan satu periode FSYNC tinggi.

![Diagram waktu SPI untuk kata frekuensi 69F1](Resources/AD9833/spi-69f1.svg)

*Gambar 6. Kata kedua memiliki lebih banyak transisi. Gunakan pola ini untuk memeriksa posisi pengambilan sampel.*

### 4.2 Batas waktu

Ringkasan untuk membaca [Tabel 2 dan diagram timing, hlm. 4](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9833.pdf#page=4). Gunakan tabel asli untuk memeriksa seluruh batas saat menaikkan kecepatan.

| Parameter | Batas | Arti |
|---|---|---|
| t4 | ≥ 25 ns | Periode SCLK, maksimum 40 MHz |
| t5, t6 | masing-masing ≥ 10 ns | Lebar bagian tinggi dan rendah |
| t7 | ≥ 5 ns | FSYNC turun sebelum tepi turun SCLK pertama |
| t8 | 10 ns hingga t4 − 5 ns | Posisi kenaikan FSYNC setelah tepi turun terakhir pada diagram clock kontinu |
| t9, t10 | ≥ 5 ns dan ≥ 3 ns | SDATA stabil sebelum dan sesudah tepi sampling |
| t11 | ≥ 5 ns | SCLK sudah tinggi sebelum FSYNC turun |

FSYNC juga dapat tetap rendah untuk beberapa kata bila jumlah pulsa tepat kelipatan 16. Jika SCLK terus berdenyut, lepaskan FSYNC dalam jendela t8 sebelum memasuki kata berikutnya. Saat memakai GPIO manual, cara sederhana adalah menghentikan SCLK pada idle tinggi sesudah satu kata. Periksa timing fisik pada pin, terutama bila ada isolator atau penerjemah level.

## 5. Register

AD9833 memiliki satu register kontrol, dua register frekuensi dan dua register fase. **Alamat tujuan menyatu dengan data dalam setiap kata 16 bit.** Tidak ada byte alamat tambahan, perintah baca register atau balasan ACK. Simpan salinan konfigurasi di MCU.

| D15…D14 | Tujuan | Format |
|---|---|---|
| 00 | Kontrol | Bit kendali D13…D0 |
| 01 | FREQ0 | 0x4000 OR payload 14 bit |
| 10 | FREQ1 | 0x8000 OR payload 14 bit |
| 11 | PHASE0 atau PHASE1 | D13 memilih bank, D12 diisi 0, D11…D0 berisi fase |

![Posisi bit register kontrol](Resources/AD9833/control.svg)

*Gambar 7. F dan P mewakili FSELECT dan PSELECT. Isi bit cadangan dengan nol.*

| Bit | Nama | Jika bernilai 1 |
|---|---|---|
| D13 | B28 | Frekuensi ditulis lengkap dalam dua kata berurutan |
| D12 | HLB | Saat B28 = 0, pilih bagian atas. Nilai 0 memilih bagian bawah |
| D11 | FSELECT | Gunakan FREQ1 |
| D10 | PSELECT | Gunakan PHASE1 |
| D8 | RESET | Tahan pembangkitan pada kondisi reset, DAC sinus di tengah rentang |
| D7 | SLEEP1 | Hentikan clock internal untuk bagian DDS |
| D6 | SLEEP12 | Matikan DAC |
| D5 | OPBITEN | Pilih jalur keluaran digital |
| D3 | DIV2 | Pada jalur digital, keluarkan MSB langsung. Nilai 0 membagi frekuensi dua |
| D1 | MODE | Pilih segitiga saat OPBITEN = 0 |

RESET tidak menghapus isi register frekuensi, fase atau kontrol. Tulis nilai yang akan digunakan sebelum melepas reset. Setiap penulisan kontrol mengganti seluruh kata. Misalnya, mengirim 0x2000 ketika FREQ1 aktif akan memilih FREQ0 kembali. Rincian tersedia pada [hlm. 13–16](https://www.analog.com/media/en/technical-documentation/data-sheets/AD9833.pdf#page=13).

![Empat pilihan bentuk gelombang](Resources/AD9833/waves.svg)

*Gambar 8. Skala relatif, tanpa offset DC. Semua contoh memakai B28 = 1, FREQ0 dan PHASE0.*

| Kontrol | Keluaran |
|---|---|
| 0x2000 | Sinus |
| 0x2002 | Segitiga |
| 0x2028 | Kotak pada frekuensi DDS |
| 0x2020 | Kotak pada setengah frekuensi DDS |

Jaga MODE = 0 ketika OPBITEN = 1. AD9833 tidak menyediakan register pengatur amplitudo sinus. Untuk meter impedansi, tentukan amplitudo eksitasi melalui rangkaian pengondisi eksternal dan ukur kembali pada beban.

## 6. Contoh 1 kHz

Dengan MCLK 25 MHz, hitung N = round(1000 × 268435456 / 25000000) = **10737 = 0x29F1**. Hasil ideal setelah pembulatan adalah 999,961048 Hz. Untuk B28 = 1, tulis 14 bit rendah lebih dahulu, lalu 14 bit tinggi ke bank yang sama.

```text
N rendah  = N & 0x3FFF         = 0x29F1
N tinggi  = (N >> 14) & 0x3FFF = 0x0000
Kata 1    = 0x4000 | 0x29F1    = 0x69F1
Kata 2    = 0x4000 | 0x0000    = 0x4000
```

![Dua bit alamat dan 14 bit bawah FREQ0](Resources/AD9833/freq.svg)

*Gambar 9. Dua bit gelap memilih FREQ0. Empat belas bit berikutnya membawa bagian bawah N.*

**Dua aturan urutan berlaku sekaligus.** Bagian rendah N dikirim lebih dahulu, tetapi di dalam setiap kata, byte atas dikirim lebih dahulu. Mengirim alamat memori uint16_t sebagai dua byte pada CPU little-endian dapat membalik urutan.

![Urutan lima transaksi startup](Resources/AD9833/startup.svg)

*Gambar 10. Pola inisialisasi mengikuti [AN-1070 dari Analog Devices](https://www.analog.com/en/resources/app-notes/an-1070.html) dengan nilai yang dihitung untuk 1 kHz.*

| Frame | Byte MOSI | Efek |
|---|---|---|
| 1 | 21 00 | B28 = 1, RESET = 1 |
| 2 | 69 F1 | Isi bagian rendah FREQ0 |
| 3 | 40 00 | Lengkapi bagian tinggi FREQ0 |
| 4 | C0 00 | PHASE0 = 0° |
| 5 | 20 00 | Lepas RESET dan pilih sinus |

Pada SCLK 1 MHz, 80 bit memerlukan 80 µs ditambah jeda antarframe. Setelah RESET dilepas, keluaran DAC muncul setelah 7–8 siklus MCLK, sekitar 280–320 ns pada 25 MHz. Filter dan penguat eksternal memiliki waktu stabilisasi tambahan.

### 6.1 Nilai pembanding untuk logic analyzer

| Target | N | FREQ0 rendah | FREQ0 tinggi | Prediksi Hz |
|---|---:|---|---|---:|
| 1 Hz | 11 | 0x400B | 0x4000 | 1,024455 |
| 1 kHz | 10737 | 0x69F1 | 0x4000 | 999,961048 |
| 10 kHz | 107374 | 0x636E | 0x4006 | 9999,983013 |
| 100 kHz | 1073742 | 0x624E | 0x4041 | 100000,016391 |
| 1 MHz | 10737418 | 0x570A | 0x428F | 999999,977648 |

### 6.2 Fase dan perpindahan frekuensi

Satu langkah fase adalah 360° / 4096 = 0,087890625°. Untuk 90°, P = 1024 = 0x400. Tulis 0xE400 ke PHASE1, lalu 0x2400 untuk memilih PHASE1 dan FREQ0. Tulis 0x2000 untuk kembali ke PHASE0. Pergeseran 90° setara seperempat periode, sekitar 250 µs pada 1 kHz.

![Format PHASE1 pada 90 derajat](Resources/AD9833/phase.svg)

*Gambar 11. Awalan 1110 memilih PHASE1 dan menyetel bit yang tidak digunakan ke nol.*

Untuk menyiapkan 10 kHz tanpa langsung mengubah keluaran 1 kHz, gunakan FREQ1. Ganti awalan 0x4000 dengan 0x8000 pada kedua kata. Kirim **A3 6E**, lalu **80 06**. Saat siap, kirim **28 00** untuk memilih FREQ1 dan PHASE0. Kembali ke 1 kHz cukup dengan **20 00**.

![Perpindahan frekuensi dengan akumulator yang tetap berjalan](Resources/AD9833/switch.svg)

*Gambar 12. Ilustrasi perubahan laju fase tanpa reset. Rasio frekuensi gambar diperkecil agar siklus terlihat.*

Dengan P yang sama dan tanpa RESET, akumulator mempertahankan fase saat laju berubah. Kedua bank berbagi satu jalur keluaran. Untuk mengamati pergeseran fase dengan osiloskop, gunakan referensi kedua yang koheren atau tangkap transisi dengan trigger FSYNC. Trigger otomatis pada sinus itu sendiri dapat menyamarkan perubahan fase.

## 7. Pemrograman

### 7.1 Driver C99 dengan satu fungsi pengiriman

Salin [ad9833.h](Resources/AD9833/ad9833.h) ke direktori include proyek. Header menangani pembulatan 64 bit, pemisahan kata, pemilihan bank dan fase. Satu-satunya fungsi yang harus disediakan platform adalah pengirim sinkron satu kata. Inisialisasikan SPI dan GPIO terlebih dahulu.

```c
#include "ad9833.h"

/* Implementasikan tiga fungsi ini dengan SDK mikrokontroler. */
extern void fsync_write(bool high);
extern bool spi_write_wait(const uint8_t *buf, unsigned len);
extern void delay_us(unsigned us);

static bool send_word(uint16_t word)
{
    uint8_t tx[2] = { (uint8_t)(word >> 8), (uint8_t)word };
    fsync_write(false);
    delay_us(1);
    bool ok = spi_write_wait(tx, 2);
    delay_us(1);
    fsync_write(true);
    delay_us(1);
    return ok;
}

bool generator_init(void)
{
    return dds_start(send_word, 1000u, 25000000u);
}
```

Fungsi spi_write_wait harus mengirim kedua byte MSB dahulu dengan CS otomatis dimatikan, menunggu akhir transfer fisik dan mengembalikan SCLK ke idle tinggi. Gunakan timeout pada driver platform. Jeda 1 µs memberi margin pada contoh dengan clock yang berhenti saat idle. Hasil true hanya menunjukkan keberhasilan lokal. Jika transaksi terputus, kembalikan bus ke kondisi idle dan ulangi inisialisasi lengkap.

Rumus inti dalam driver memakai tipe 64 bit **sebelum** pergeseran agar hasil antara tidak meluap pada MCU 8, 16 atau 32 bit.

```c
uint32_t n = (uint32_t)((((uint64_t)hz << 28) + mclk / 2u) / mclk);
uint16_t low  = 0x4000u | (n & 0x3FFFu);
uint16_t high = 0x4000u | ((n >> 14) & 0x3FFFu);
```

Contoh berikut dipanggil setelah generator_init berhasil. Header menerima masukan frekuensi dalam Hz bulat dan sudut dalam derajat bulat. Untuk resolusi sub-Hz, gunakan satuan yang sama pada pembilang dan penyebut serta periksa kembali rentang tipe data.

```c
bool prepare_second_tone(void)
{
    return dds_frequency(send_word, 1, 10000u, 25000000u)
        && dds_phase(send_word, 1, 90u);
}

bool select_tone(bool second, bool shift90)
{
    uint16_t control = 0x2000u;  /* sinus, B28, tanpa reset */
    if (second)  control |= 0x0800u;
    if (shift90) control |= 0x0400u;
    return send_word(control);
}
```

Setelah prepare_second_tone, gunakan select_tone(true, false) untuk 10 kHz dan select_tone(true, true) untuk 10 kHz dengan offset 90°. Bila SPI digunakan oleh beberapa tugas, kunci akses untuk seluruh pasangan kata frekuensi. Pertahankan B28 = 1 selama memakai fungsi dds_frequency.

### 7.2 Alternatif tanpa periferal SPI

Gunakan GPIO biasa untuk menghasilkan urutan mode 2 secara manual. Inisialisasikan SCLK dan FSYNC tinggi, SDATA rendah. Implementasikan sclk_write dan sdata_write sesuai platform. Ganti send_word dengan send_gpio pada pemanggilan driver.

```c
extern void sclk_write(bool high);
extern void sdata_write(bool high);

static bool send_gpio(uint16_t word)
{
    sclk_write(true);
    delay_us(1);
    fsync_write(false);
    for (uint16_t mask = 0x8000u; mask; mask >>= 1) {
        sdata_write((word & mask) != 0);
        delay_us(1);          /* data stabil */
        sclk_write(false);    /* AD9833 membaca di sini */
        delay_us(1);
        sclk_write(true);
    }
    delay_us(1);
    fsync_write(true);
    delay_us(1);
    return true;              /* tidak ada ACK */
}
```

Dua jeda 1 µs per bit memberi batas sekitar 500 kHz sebelum memperhitungkan waktu eksekusi GPIO. Cara ini memudahkan pemeriksaan urutan tepi. SPI perangkat keras mengurangi beban CPU saat frekuensi sering diubah.

## 8. Pengujian

1. Hubungkan kanal logic analyzer ke FSYNC, SCLK, SDATA dan ground. Untuk SCLK 1 MHz pilih laju tangkap misalnya 20 MS/s. Atur decoder SPI mode 2, MSB first, CS aktif rendah. Trigger pada FSYNC turun, lalu reset MCU.
2. Periksa 16 tepi turun per frame dan urutan **21 00 | 69 F1 | 40 00 | C0 00 | 20 00**. Jika pembacaan berbeda, bandingkan level SDATA pada setiap garis sampel Gambar 5 dan 6. Gunakan osiloskop dengan resolusi memadai bila perlu mengukur margin beberapa nanodetik.
3. Amati VOUT dengan basis waktu sekitar 200 µs/div. Sinus 1 kHz seharusnya menempati sekitar lima divisi per periode. Catat frekuensi, Vpp, offset DC, catu dan beban.
4. Tulis FREQ1 tanpa memilihnya. Pastikan periode masih 1 ms. Setelah 0x2800, periode menjadi sekitar 100 µs. Kembalikan ke 0x2000 sebelum menguji bentuk gelombang lain.
5. Ulangi untuk 0x2002, 0x2028 dan 0x2020. Periksa khususnya apakah keluaran terakhir menjadi sekitar 500 Hz.

| Gejala | Pemeriksaan |
|---|---|
| Tidak ada aktivitas serial | Periksa pin alternatif SPI, konfigurasi GPIO dan pemanggilan fungsi init |
| Ada pulsa setiap 8 bit pada FSYNC | Nonaktifkan pulsa NSS otomatis dan kendalikan FSYNC lewat GPIO |
| Decoder membaca 00 21 | Periksa urutan byte di memori dan pengiriman byte atas lebih dahulu |
| Keluaran menetap di sekitar tengah rentang | Periksa MCLK, RESET, bit sleep dan kata RUN |
| 1 kHz benar tetapi 10 kHz salah | Periksa pergeseran 14 bit, B28 dan awalan alamat pada kedua kata |
| Semua frekuensi meleset dengan rasio sama | Periksa frekuensi osilator aktual dan nilai mclk di program |
| Amplitudo rendah atau sinus terdistorsi | Bandingkan sebelum dan sesudah filter, periksa impedansi beban dan rentang penguat |

Untuk eksperimen [pengukuran impedansi](TN3-pengukuran-impedansi-dengan-demodulasi-iq.md), rekam frekuensi aktual dan referensi fase bersama hasil pengukuran. Setelah berpindah frekuensi, tentukan waktu tunggu dari respons rangkaian analog pada beban uji. Latensi digital AD9833 saja belum menggambarkan waktu stabilisasi sistem.
