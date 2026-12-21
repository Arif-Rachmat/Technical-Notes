# Technical Notes #3 — I²C pada Embedded Linux

---

## 1. Arsitektur I²C pada Linux

Di Linux, komunikasi I²C dapat dilakukan melalui dua pendekatan utama: mengakses bus dari userspace secara langsung, atau menggunakan driver kernel yang menyediakan interface standar bagi aplikasi.

| **Aspek**                           | **Userspace I²C**                                                                       | **Kernel Driver + Device Tree**                         |
| ----------------------------------- | --------------------------------------------------------------------------------------- | ------------------------------------------------------- |
| **Aplikasi**                        | Aplikasi C/C++                                                                          | Aplikasi C/C++                                          |
| **Peran / Akses Data**              | Membaca register, mengirim command, mengolah data                                       | Antarmuka kernel, misalnya `hwmon` melalui sysfs        |
| **Alur Perangkat Lunak & Hardware** | `/dev/i2c-N` → `i2c-dev` → I²C core → I²C adapter driver → controller hardware → sensor | Driver sensor → I²C core → controller hardware → sensor |
| Komunikasi sensor     | Program sendiri                         | Ditangani driver                          |
| Konversi data         | Program sendiri                         | Driver atau aplikasi, sesuai antarmuka    |
| Identifikasi hardware | Alamat dan konfigurasi dalam program    | Dapat dideklarasikan melalui Device Tree  |
| Antarmuka aplikasi    | `/dev/i2c-N`                            | Misalnya `/sys/class/hwmon/`              |
| Cocok untuk           | Eksperimen, prototipe, perangkat khusus | Integrasi sistem, aplikasi jangka panjang |

Prinsip penting: Device Tree tidak menggantikan driver. Device Tree mendeskripsikan hardware, sedangkan driver mengoperasikan hardware tersebut.

## 2. Persiapan lingkungan

Contoh perintah berikut ditujukan untuk Raspberry Pi OS atau distribusi embedded Linux yang menyediakan `i2c-tools`.

Pasang utilitas:

```
sudo apt update
sudo apt install i2c-tools
```

Periksa adapter I²C:

```
i2cdetect -l
```

Contoh hasil:

```
i2c-1   i2c   bcm2835 (i2c@7e804000)   I2C adapter
```

Periksa perangkat karakter yang tersedia:

```
ls -l /dev/i2c-*
```

Untuk melihat informasi adapter tertentu:

```
i2cdetect -F 1
```

Perintah terakhir menampilkan kemampuan adapter, bukan melakukan pemindaian alamat.

Jika `/dev/i2c-1` belum tersedia, periksa konfigurasi antarmuka I²C, dukungan kernel, dan apakah driver adapter telah dimuat. Nama dan nomor adapter tidak universal; gunakan hasil sistem aktual, bukan mengasumsikan selalu `i2c-1`.

### Memeriksa alamat perangkat

```
sudo i2cdetect -y 1
```

Contoh sebagian hasil:

```
     0 1 2 3 4 5 6 7 8 9 a b c d e f
30: -- -- -- -- -- -- -- -- 38 -- -- -- -- -- -- --
40: -- -- -- -- -- -- -- -- -- -- -- -- -- -- -- --
70: -- -- -- -- -- -- 76 --
```

Alamat `0x38` umum untuk AHT10. BMP280 biasanya menggunakan `0x76` atau `0x77`, bergantung pada konfigurasi pin SDO.

Pemindaian tidak selalu aman: beberapa perangkat tidak menangani semua jenis probe dengan baik. Jangan menjalankan `i2cdetect` secara sembarangan pada bus produksi atau ketika driver kernel sedang mengendalikan perangkat. Alamat yang terdeteksi juga tidak membuktikan identitas chip.

## 3. Metode pertama: akses I²C sederhana dengan `read()` dan `write()`

Sebelum memakai API I²C khusus, penting memahami bahwa `/dev/i2c-N` merupakan character device. Linux menyediakan operasi file untuk mengaksesnya.

Namun, ada perbedaan antara operasi file biasa dan protokol register sensor.

### 3.1 Membuka adapter

```
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    int fd = open("/dev/i2c-1", O_RDWR);

    if (fd < 0) {
        perror("open");
        return EXIT_FAILURE;
    }

    /* Operasi I2C */

    close(fd);
    return EXIT_SUCCESS;
}
```

`open()` memperoleh file descriptor untuk adapter. Flag `O_RDWR` membuka akses baca dan tulis.

Perlu diingat: membuka adapter tidak otomatis menentukan alamat sensor. Pada antarmuka `i2c-dev`, alamat biasanya ditetapkan melalui `ioctl()`.

### 3.2 Menetapkan alamat menggunakan `I2C_SLAVE`

```
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>

unsigned long addr = 0x38;

if (ioctl(fd, I2C_SLAVE, addr) < 0) {
    perror("I2C_SLAVE");
    close(fd);
    return EXIT_FAILURE;
}
```

Setelah berhasil, operasi `read()` dan `write()` pada file descriptor tersebut menggunakan alamat target yang dipilih.

Alamat di atas merupakan alamat I²C 7-bit, bukan byte alamat yang sudah digeser dan ditambah bit read/write.

### 3.3 Mengirim data dengan `write()`

Misalnya perangkat menerima command satu byte:

```
unsigned char command = 0xE1;

if (write(fd, &command, 1) != 1) {
    perror("write");
}
```

Ini mengirim satu byte ke target. Apa arti `0xE1` ditentukan oleh protokol perangkat, bukan oleh Linux.

### 3.4 Membaca data dengan `read()`

```
unsigned char buffer[6];

ssize_t n = read(fd, buffer, sizeof(buffer));

if (n < 0) {
    perror("read");
} else if (n != sizeof(buffer)) {
    fprintf(stderr, "Pembacaan tidak lengkap: %zd byte\n", n);
}
```

Jangan menganggap `read()` selalu mengembalikan jumlah byte yang diminta. Periksa nilai baliknya.

Batasan penting: `read()` dan `write()` sederhana tidak selalu dapat membentuk urutan transaksi yang dibutuhkan sensor. Banyak sensor memerlukan penulisan alamat register, dilanjutkan pembacaan data tanpa kondisi STOP di antara keduanya (repeated START). Dua pemanggilan terpisah tidak menjamin urutan tersebut.

Untuk transaksi seperti itu, gunakan API I²C yang sesuai.

## 4. Metode kedua: Linux I²C userspace API dengan `ioctl(I2C_RDWR)`

Untuk sensor yang memerlukan transaksi register atau urutan command tertentu, Linux menyediakan API yang lebih tepat melalui `i2c-dev`.

Header yang digunakan:

```
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
```

`I2C_RDWR` memungkinkan beberapa pesan I²C dikirim dalam satu operasi, termasuk transaksi gabungan dengan repeated START. Ini merupakan metode yang digunakan dalam implementasi BMP280 yang diberikan.

### 4.1 Struktur dasar transaksi

```
struct i2c_msg {
    __u16 addr;    /* Alamat target */
    __u16 flags;   /* Arah dan opsi transaksi */
    __u16 len;     /* Panjang data */
    __u8 *buf;     /* Buffer data */
};

struct i2c_rdwr_ioctl_data {
    struct i2c_msg *msgs;
    __u32 nmsgs;
};
```

Secara konseptual:

- `i2c_msg` mewakili satu pesan pada bus.

- `I2C_M_RD` menandai pesan baca.

- `I2C_RDWR` menjalankan kumpulan pesan tersebut.

- Pesan dalam satu operasi dapat dipisahkan dengan repeated START, bukan STOP, sesuai semantik transaksi gabungan.

### 4.2 Membaca register sensor

Misalnya, membaca enam byte dari register awal `0xF7`:

```
uint8_t reg = 0xF7;
uint8_t data[6];

struct i2c_msg msgs[2] = {
    {
        .addr  = 0x76,
        .flags = 0,
        .len   = 1,
        .buf   = &reg,
    },
    {
        .addr  = 0x76,
        .flags = I2C_M_RD,
        .len   = sizeof(data),
        .buf   = data,
    },
};

struct i2c_rdwr_ioctl_data transfer = {
    .msgs  = msgs,
    .nmsgs = 2,
};

if (ioctl(fd, I2C_RDWR, &transfer) < 0) {
    perror("I2C_RDWR");
}
```

Urutan transaksi secara konseptual:

```
START
  │
  ├── Address + WRITE
  ├── Register 0xF7
  │
  ├── Repeated START
  ├── Address + READ
  ├── Data[0] ... Data[5]
  │
STOP
```

Keuntungan utamanya adalah pemilihan register dan pembacaan data berada dalam satu operasi gabungan.

### 4.3 Menulis register sensor

Untuk menulis dua byte data ke register `0xF5`, bentuk buffer:

```
uint8_t tx[] = {0xF5, 0xA0, 0x01};

struct i2c_msg msg = {
    .addr  = 0x76,
    .flags = 0,
    .len   = sizeof(tx),
    .buf   = tx,
};

struct i2c_rdwr_ioctl_data transfer = {
    .msgs  = &msg,
    .nmsgs = 1,
};

if (ioctl(fd, I2C_RDWR, &transfer) < 0) {
    perror("I2C_RDWR");
}
```

Byte pertama merupakan alamat register, sedangkan byte selanjutnya merupakan data yang ditulis. Format ini berlaku jika memang sesuai dengan protokol register perangkat yang digunakan.

### 4.4 Memeriksa kemampuan adapter

Tidak semua adapter mendukung semua fitur I²C. Periksa kemampuannya sebelum memakai API tertentu:

```
unsigned long funcs;

if (ioctl(fd, I2C_FUNCS, &funcs) < 0) {
    perror("I2C_FUNCS");
    return EXIT_FAILURE;
}

if (!(funcs & I2C_FUNC_I2C)) {
    fprintf(stderr, "Adapter tidak mendukung transaksi I2C penuh\n");
    return EXIT_FAILURE;
}
```

`I2C_FUNC_I2C` diperlukan untuk transaksi I²C biasa melalui `I2C_RDWR`. Jangan mengasumsikan semua adapter mendukung seluruh fitur.

## 5. Studi kasus pertama — BMP280 melalui userspace I²C

Kode BMP280 yang diberikan memakai pendekatan userspace driver: aplikasi menangani transaksi I²C, konfigurasi sensor, pengambilan data mentah, kompensasi pengukuran, dan output.

Alur implementasinya:

1. Buka `/dev/i2c-1`

2. Baca chip ID

3. Reset dan konfigurasi sensor

4. Baca koefisien kalibrasi

5. Baca data mentah tekanan dan suhu

6. Kompensasi → hasil fisik → output

### 5.1 Abstraksi perangkat

```
typedef struct {
    int fd;
    uint8_t addr;
} i2c_device_t;
```

Struktur ini menyimpan dua informasi:

- `fd`: file descriptor adapter yang dibuka.

- `addr`: alamat I²C target.

Keuntungan abstraksi ini adalah fungsi transaksi dapat dipakai ulang oleh perangkat lain dengan alamat yang berbeda, tanpa mengubah cara kerja adapter.

Dalam kode, alamat BMP280 ditentukan dengan:

```
sensor.addr = BMP280_I2C_ADDR_LOW;
```

Pastikan konstanta tersebut sesuai dengan alamat fisik sensor. BMP280 lazimnya menggunakan `0x76` atau `0x77`; nama `LOW` harus didefinisikan secara konsisten dengan konfigurasi SDO dan header proyek.

### 5.2 Fungsi `i2c_read_regs()`

Fungsi ini merupakan inti komunikasi register:

```
int i2c_read_regs(
    i2c_device_t *device,
    unsigned char reg,
    void *buf,
    unsigned short len
);
```

Pesan pertama menuliskan alamat register:

```
messages[0].addr = device->addr;
messages[0].flags = 0;
messages[0].buf = ®
messages[0].len = 1;
```

Pesan kedua membaca data:

```
messages[1].addr = device->addr;
messages[1].flags = I2C_M_RD;
messages[1].buf = (unsigned char *)buf;
messages[1].len = len;
```

Kemudian keduanya dikirim melalui:

```
ioctl(device->fd, I2C_RDWR, &transfer);
```

Karena kedua pesan berada dalam satu transaksi gabungan, sensor dapat menerima alamat register lalu mengirim data secara berurutan tanpa aplikasi memisahkan operasi menjadi dua pemanggilan sistem.

Fungsi ini mengasumsikan bahwa sensor mendukung pembacaan berurutan dari register yang dipilih.

### 5.3 Fungsi `i2c_write_regs()`

Fungsi penulisan membentuk satu buffer berisi alamat register dan data:

```
unsigned char write_buf[len + 1];

write_buf[0] = reg;
memcpy(write_buf + 1, buf, len);
```

Contohnya:

```
Register = 0xF5
Data     = 0xA0 0x01

Buffer:
0xF5 0xA0 0x01
```

Buffer tersebut dikirim sebagai satu pesan I²C. Fungsi `i2c_write_reg()` kemudian menjadi pembungkus untuk kasus penulisan satu byte.

Catatan kualitas kode: `write_buf[len + 1]` merupakan variable-length array (VLA). Untuk panjang yang dikendalikan input, ini berisiko menggunakan stack secara berlebihan; bahkan untuk panjang yang kecil, perlu dipastikan panjang tidak melampaui batas API. Library reusable sebaiknya memakai buffer berukuran tetap dengan pemeriksaan batas atau alokasi yang tervalidasi.

### 5.4 Identifikasi chip dan reset

```
i2c_read_regs(&sensor, BMP280_REG_ID, buffer, 1);

if (buffer[0] != BMP280_CHIP_ID) {
    /* Sensor tidak dikenali */
}
```

Pembacaan chip ID membantu memverifikasi bahwa target yang merespons memiliki identitas yang diharapkan. Akan tetapi, kode asli tidak memeriksa nilai balik `i2c_read_regs()` sebelum menggunakan `buffer[0]`. Jika transfer gagal, data buffer belum tentu valid.

Pola yang lebih aman:

```
if (i2c_read_regs(&sensor, BMP280_REG_ID, buffer, 1) < 0) {
    perror("Read BMP280 ID");
    close(sensor.fd);
    return EXIT_FAILURE;
}

if (buffer[0] != BMP280_CHIP_ID) {
    fprintf(stderr, "BMP280 tidak dikenali\n");
    close(sensor.fd);
    return EXIT_FAILURE;
}
```

Setelah itu, program menulis nilai reset dan memberi jeda:

```
i2c_write_reg(&sensor, BMP280_REG_RESET, BMP280_RESET_VALUE);
msleep(100);
```

Jeda harus mengikuti kebutuhan datasheet. Untuk implementasi yang lebih baik, kegagalan reset juga harus diperiksa, dan waktu tunggu perlu disesuaikan dengan karakteristik perangkat.

### 5.5 Membaca kalibrasi dan mengonfigurasi pengukuran

```
i2c_read_regs(
    &sensor,
    BMP280_REG_CALIB,
    &calib_coeff,
    sizeof(calib_coeff)
);
```

BMP280 memerlukan koefisien kalibrasi internal untuk mengubah data ADC mentah menjadi suhu dan tekanan yang terkompensasi. Data tersebut kemudian dipakai oleh fungsi:

```
bmp280_compensate_T_double(raw_temps);
bmp280_compensate_P_double(raw_press);
```

Urutan penting: fungsi kompensasi tekanan memakai `t_fine`, yang dihitung oleh fungsi kompensasi suhu. Karena itu, suhu perlu dikompensasi terlebih dahulu dari sampel yang sesuai.

Program lalu mengatur register konfigurasi dan kontrol pengukuran:

```
i2c_write_reg(
    &sensor,
    BMP280_REG_CONFIG,
    (BMP280_STANDBY_0_5_MS << 5) |
    (BMP280_FILTER_16 << 2)
);

i2c_write_reg(
    &sensor,
    BMP280_REG_CTRL_MEAS,
    (BMP280_OSRS_X16 << 5) |
    (BMP280_OSRS_X16 << 2) |
    BMP280_MODE_NORMAL
);
```

Nilai-nilai tersebut merupakan konfigurasi sensor yang didefinisikan oleh header `bmp280.h`. Secara konsep, program memilih konfigurasi filter, interval standby, oversampling suhu dan tekanan, serta mode pengukuran.

Penting: kode asli juga tidak memeriksa kegagalan pembacaan kalibrasi atau penulisan register konfigurasi. Pada implementasi yang digunakan secara berkelanjutan, setiap transaksi kritis harus diperiksa sebelum program melanjutkan.

### 5.6 Menggabungkan data mentah

BMP280 menghasilkan data tekanan dan suhu sebagai nilai 20-bit. Kode menggabungkan tiga byte menjadi satu nilai:

```
int32_t raw_press =
    (buffer[0] << 12) |
    (buffer[1] << 4) |
    (buffer[2] >> 4);

int32_t raw_temps =
    (buffer[3] << 12) |
    (buffer[4] << 4) |
    (buffer[5] >> 4);
```

Secara konseptual:

```
MSB            LSB
[7:0] [7:0] [7:4]
  8     8     4  = 20 bit
```

Sebelum diproses, data perlu divalidasi berdasarkan status pengukuran dan hasil transfer. Pemeriksaan terhadap nilai mentah tertentu saja bukan pengganti pemeriksaan kegagalan I²C.

### 5.7 Kompensasi dan output

```
double compensated_temps =
    bmp280_compensate_T_double(raw_temps);

double compensated_press =
    bmp280_compensate_P_double(raw_press);

printf("%f %f\n", compensated_temps, compensated_press);
```

Fungsi kompensasi menghasilkan suhu dalam °C dan tekanan dalam Pa, sesuai komentar kode.

Untuk implementasi yang lebih aman dan portabel:

- Pastikan pembacaan kalibrasi mengikuti layout, ukuran, dan endianness yang didefinisikan datasheet.

- Hindari mengandalkan layout `struct` native tanpa memastikan padding dan alignment.

- Periksa seluruh transaksi I²C, termasuk reset, konfigurasi, dan pembacaan kalibrasi.

- Pertimbangkan tipe integer dan aritmetika yang ditentukan datasheet; gunakan tipe fixed-width saat menggabungkan register.

- Tangani `SIGINT` secara aman. Flag `volatile sig_atomic_t` sesuai untuk komunikasi sederhana dari signal handler, tetapi hindari memanggil fungsi non-async-signal-safe di dalam handler.

- Pastikan buffer diinisialisasi atau tidak digunakan ketika transfer gagal.

Kesimpulan studi BMP280: pendekatan ini memberikan kontrol penuh atas register dan proses pengukuran. Namun, aplikasi juga harus menanggung tanggung jawab terhadap validasi data, penanganan error, sinkronisasi, serta implementasi protokol perangkat.

## 6. Studi kasus kedua — AHT10 melalui userspace I²C

Berbeda dengan BMP280, kode AHT10 yang diberikan memakai abstraksi yang lebih sederhana: fungsi `i2c_rw()` mengirim atau membaca buffer langsung, tanpa memilih register terlebih dahulu.

Hal ini sesuai dengan pola komunikasi AHT10 yang menggunakan command untuk memulai pengukuran dan frame data untuk mengambil hasilnya.

### 6.1 Fungsi `i2c_rw()`

```
enum i2c_command_t {
    I2C_WRITE = 0,
    I2C_READ = I2C_M_RD,
};
```

Konstanta tersebut memetakan operasi ke flag pesan I²C. Selanjutnya:

```
struct i2c_msg message = {
    .addr  = device->addr,
    .flags = command,
    .buf   = (unsigned char *)buf,
    .len   = len
};
```

Fungsi ini mengirim satu pesan menggunakan `I2C_RDWR`.

Perbedaannya dari `i2c_read_regs()` pada BMP280 adalah:

| BMP280                                    | AHT10                                |
| ----------------------------------------- | ------------------------------------ |
| Menulis alamat register lalu membaca data | Mengirim command atau membaca frame  |
| Dua pesan untuk pembacaan register        | Satu pesan per pemanggilan           |
| Cocok untuk protokol register             | Cocok untuk operasi berbasis command |

`I2C_RDWR` tetap dipakai, tetapi jumlah pesan dalam setiap transaksi berbeda sesuai kebutuhan protokol perangkat.

### 6.2 Urutan pengukuran AHT10

Kode yang diberikan menggunakan urutan:

```
Buka adapter
     │
     ▼
Tentukan alamat 0x38
     │
     ▼
Kirim command pengukuran
     │
     ▼
Tunggu
     │
     ▼
Baca frame data
     │
     ▼
Ekstrak humidity dan temperature
     │
     ▼
Konversi menjadi satuan fisik
```

Ada satu hal penting yang perlu diperbaiki sebelum kode ini dijadikan referensi implementasi: command trigger AHT10 umumnya terdiri dari tiga byte, yaitu `0xAC, 0x33, 0x00`, bukan hanya satu byte.

Pada kode yang diberikan:

```
static const uint8_t CONVERSION_TRIGGER = AHT10_CMD_TRIGGER;
```

kemudian:

```
i2c_rw(&sensor, (void *)&CONVERSION_TRIGGER, 1, I2C_WRITE);
```

hanya satu byte yang dikirim. Periksa definisi `AHT10_CMD_TRIGGER` di `aht10.h`; jika nilainya memang hanya opcode `0xAC`, implementasi tersebut tidak mengirim keseluruhan command sesuai urutan trigger yang umum digunakan.

Contoh pola pengiriman command tiga byte:

```
static const uint8_t trigger[] = {
    0xAC, 0x33, 0x00
};

/* Fungsi i2c_write() perlu menerima buffer dan panjangnya. */
if (i2c_write(&sensor, trigger, sizeof(trigger)) < 0) {
    /* Tangani error */
}
```

`i2c_write()` pada contoh tersebut adalah fungsi pembungkus yang perlu diimplementasikan atau disesuaikan dengan library Anda.

### 6.3 Mengekstrak data pengukuran

Kode menggabungkan bit dari frame menjadi nilai mentah 20-bit:

```
uint32_t raw_humidity =
    ((uint32_t)buffer[1] << 12) |
    ((uint32_t)buffer[2] << 4) |
    ((buffer[3] & 0xF0) >> 4);

uint32_t raw_temperature =
    ((uint32_t)(buffer[3] & 0x0F) << 16) |
    ((uint32_t)buffer[4] << 8) |
    buffer[5];
```

Bit frame dibagi menjadi dua nilai:

```
Humidity:
buffer[1] buffer[2] buffer[3][7:4]

Temperature:
buffer[3][3:0] buffer[4] buffer[5]
```

Konversi yang digunakan:

```
float humidity =
    (float)raw_humidity * 100 / 1048576;

float temperature =
    ((float)raw_temperature / 1048576.0f) * 200.0f - 50.0f;
```

Secara matematis:

\[
RH = \frac{S_{RH}}{2^{20}}\times100\%
\]

\[
T = \frac{S_T}{2^{20}}\times200-50
\]

dengan \(S_{RH}\) dan \(S_T\) merupakan data mentah kelembapan dan suhu.

### 6.4 Perbaikan penting untuk implementasi AHT10

Kode contoh masih perlu beberapa pengamanan:

1. Validasi status sensor. Periksa bit status busy dan status kalibrasi sebelum menggunakan hasil pengukuran.

2. Periksa nilai balik setiap transaksi. Jangan membaca buffer setelah transfer gagal.

3. Hormati waktu konversi. Waktu tunggu harus mengikuti datasheet dan status sensor, bukan hanya jeda arbitrer.

4. Validasi frame. Pastikan jumlah byte sesuai dan data berasal dari pengukuran yang valid.

5. Periksa kebutuhan inisialisasi. Sensor yang belum terkalibrasi mungkin memerlukan prosedur inisialisasi.

6. Gunakan tipe data yang sesuai. Nilai mentah sebaiknya menggunakan tipe unsigned dengan lebar yang memadai.

Khusus AHT20, protokol frame juga dapat mencakup CRC8. Jangan menganggap prosedur validasi AHT10 dan AHT20 identik untuk seluruh aspek.

Kesimpulan studi AHT10: abstraksi command-based dapat lebih sederhana daripada abstraksi register-based, tetapi tetap harus mengikuti format command, status, dan frame yang didefinisikan datasheet.

## 7. Membandingkan `read()`/`write()` dengan `I2C_RDWR`

Ketiga metode perlu dibedakan dengan jelas.

| Metode                                    | Cara kerja                                                  | Kapan digunakan                                           |
| ----------------------------------------- | ----------------------------------------------------------- | --------------------------------------------------------- |
| `read()` / `write()`                      | Operasi baca/tulis sederhana pada file descriptor           | Transfer sederhana yang sesuai dengan semantik perangkat  |
| `ioctl(I2C_SLAVE)` + `read()` / `write()` | Memilih alamat target, lalu melakukan operasi file          | Perangkat dengan protokol transfer sederhana              |
| `ioctl(I2C_RDWR)`                         | Menjalankan satu atau beberapa pesan I²C dalam satu operasi | Transaksi register, repeated START, atau command kompleks |

Untuk BMP280, `I2C_RDWR` memudahkan pembacaan register secara berurutan. Untuk AHT10, `I2C_RDWR` dapat digunakan untuk mengirim command dan membaca frame sesuai protokolnya.

Perlu diingat bahwa `I2C_RDWR` bukan driver sensor. API ini hanya menyediakan mekanisme transaksi; pengaturan sensor dan interpretasi data tetap menjadi tanggung jawab aplikasi.

## 8. Studi kasus ketiga — AHT10 melalui kernel driver dan Device Tree

Kode ketiga berbeda secara mendasar dari dua contoh sebelumnya.

```
static const char *TempFile =
    "/sys/class/hwmon/hwmon2/temp1_input";

static const char *HumidFile =
    "/sys/class/hwmon/hwmon2/humidity1_input";
```

Program tidak lagi mengakses `/dev/i2c-1`, tidak mengirim command sensor, dan tidak menggabungkan data mentah.

Program membaca nilai yang sudah disediakan oleh kernel driver melalui subsistem hwmon.

Linux menyediakan driver kernel untuk AHT10/AHT20 yang melaporkan temperatur dan kelembapan melalui antarmuka tersebut.

![](https://www.google.com/s2/favicons?domain=https://docs.kernel.org&sz=32)

The Linux Kernel documentation

+1

### 8.1 Arsitektur baru

Aplikasi C

open() · read() · lseek()

hwmon sysfs

temp1_input · humidity1_input

Kernel AHT10 driver

I²C core → adapter driver → AHT10

Pembagian tanggung jawabnya sekarang menjadi:

- Kernel menangani komunikasi I²C, command pengukuran, dan interpretasi data melalui driver.

- Aplikasi membaca nilai yang telah dikonversi ke satuan standar.

- Device Tree dapat digunakan untuk mendeklarasikan keberadaan AHT10 pada bus yang benar.

Dengan pendekatan ini, aplikasi tidak perlu mengetahui detail register dan frame sensor.

### 8.2 Device Tree khusus untuk I²C

Device Tree mendeklarasikan perangkat I²C sebagai child node dari controller yang menghubungkannya. Kernel kemudian membuat objek perangkat I²C dan mencocokkannya dengan driver yang sesuai.

![](https://www.google.com/s2/favicons?domain=https://docs.kernel.org&sz=32)

The Linux Kernel documentation

+1

Contoh ilustratif untuk sebuah controller I²C:

```
&i2c1 {
    status = "okay";

    aht10@38 {
        compatible = "aosong,aht10";
        reg = <0x38>;
    };
};
```

Makna bagian-bagian tersebut:

| Properti          | Fungsi                                                                            |
| ----------------- | --------------------------------------------------------------------------------- |
| `&i2c1`           | Referensi ke node controller yang sudah didefinisikan dalam Device Tree SoC/board |
| `status = "okay"` | Mengaktifkan controller tersebut                                                  |
| `aht10@38`        | Node perangkat pada alamat I²C `0x38`                                             |
| `compatible`      | Identitas kompatibilitas yang digunakan untuk pencocokan driver                   |
| `reg = <0x38>`    | Alamat I²C 7-bit perangkat                                                        |

Catatan: nilai `compatible` harus sesuai dengan binding dan tabel pencocokan driver pada versi kernel yang digunakan. Jangan menganggap string ilustratif tersebut pasti cocok untuk setiap kernel. Periksa binding resmi dan source driver sebelum menggunakannya dalam DTS produksi.

Device Tree tidak menjalankan komunikasi I²C dengan sendirinya. Fungsinya adalah mendeskripsikan hubungan hardware agar kernel dapat menginstansiasi perangkat dan menghubungkannya dengan driver.

### 8.3 Bagaimana hubungan Device Tree dengan driver?

Alurnya:

```
DTS
 │
 ▼
DTB
 │
 ▼
Kernel membaca Device Tree
 │
 ▼
I²C client dibuat pada alamat 0x38
 │
 ▼
Driver dicocokkan melalui compatible
 │
 ▼
Probe driver AHT10
 │
 ▼
Driver mendaftarkan antarmuka hwmon
 │
 ▼
temp1_input dan humidity1_input
```

Syarat penting agar alur tersebut berhasil:

- Controller I²C aktif dan driver adapter tersedia.

- Alamat dan wiring sensor benar.

- Driver AHT10 tersedia dan diaktifkan pada kernel.

- String `compatible` sesuai dengan driver.

- Probe driver berhasil.

- Antarmuka hwmon benar-benar dibuat.

Jika salah satu langkah tersebut gagal, keberadaan node DTS saja tidak menjamin file sysfs akan tersedia.

### 8.4 Membaca nilai dari `hwmon`

Untuk memeriksa file yang tersedia:

```
ls -l /sys/class/hwmon/
```

Periksa nama masing-masing perangkat:

```
for f in /sys/class/hwmon/hwmon*/name; do
    printf '%s: ' "$f"
    cat "$f"
done
```

Kemudian temukan file pengukuran:

```
find -L /sys/class/hwmon \
    -type f \( -name 'temp*_input' \
    -o -name 'humidity*_input' \)
```

Dokumentasi driver AHT10 menyebutkan:

- `temp1_input`: temperatur dalam millidegree Celsius.

- `humidity1_input`: kelembapan dalam persen.

- `update_interval`: interval pembaruan minimum dalam milidetik, dengan nilai minimum 2000 ms pada driver yang didokumentasikan.
  
  ![](https://www.google.com/s2/favicons?domain=https://docs.kernel.org&sz=32)
  
  The Linux Kernel documentation
  
  +1

Misalnya:

```
temp1_input      = 27450
humidity1_input  = 56234
```

Artinya secara konseptual:

```
Temperature = 27.450 °C
Humidity    = 56.234 %
```

Format dan nilai aktual tetap mengikuti driver serta perangkat yang digunakan.

### 8.5 Analisis kode pembacaan sysfs

Kode Anda menggunakan:

```
lseek(Temp_fd, 0, SEEK_SET);
bytes_read = read(
    Temp_fd,
    temp_buffer,
    sizeof(temp_buffer) - 1
);
temp_buffer[bytes_read] = '\0';
```

`lseek()` mengembalikan posisi pembacaan ke awal file sebelum `read()` berikutnya. Ini penting ketika file descriptor tetap terbuka di dalam loop.

Namun, ada masalah yang perlu diperbaiki:

- Jika `read()` gagal dan mengembalikan `-1`, penggunaan `temp_buffer[bytes_read]` akan mengakses indeks yang tidak valid.

- Jika `open()` untuk `HumidFile` gagal, `Temp_fd` harus ditutup sebelum keluar.

- Kedua file descriptor perlu ditutup saat program selesai.

- `atoi()` tidak memberikan cara yang baik untuk mendeteksi string numerik yang tidak valid.

- Nomor `hwmon2` tidak stabil dan dapat berubah setelah reboot atau perubahan konfigurasi hardware.

Untuk sistem yang lebih tahan perubahan, temukan direktori berdasarkan isi file `name` atau identitas perangkat, bukan nomor `hwmon` yang di-hardcode.

### 8.6 Versi pembacaan sysfs yang lebih aman

Berikut contoh helper sederhana untuk membaca satu nilai numerik dari sysfs:

```
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int read_sysfs_long(const char *path, long *value)
{
    char buffer[64];
    char *end;
    int fd = open(path, O_RDONLY);

    if (fd < 0)
        return -1;

    ssize_t n = read(fd, buffer, sizeof(buffer) - 1);
    int saved_errno = errno;
    close(fd);

    if (n < 0) {
        errno = saved_errno;
        return -1;
    }

    if (n == 0 || (size_t)n >= sizeof(buffer)) {
        errno = EIO;
        return -1;
    }

    buffer[n] = '\0';

    errno = 0;
    long parsed = strtol(buffer, &end, 10);

    if (errno != 0 || end == buffer) {
        errno = EINVAL;
        return -1;
    }

    while (*end == ' ' || *end == '\n' ||
           *end == '\t' || *end == '\r')
        ++end;

    if (*end != '\0') {
        errno = EINVAL;
        return -1;
    }

    *value = parsed;
    return 0;
}
```

Contoh penggunaan:

```
long temp_mC;
long humidity_mPct;

if (read_sysfs_long(
        "/sys/class/hwmon/hwmon2/temp1_input",
        &temp_mC) < 0) {
    perror("read temperature");
}

if (read_sysfs_long(
        "/sys/class/hwmon/hwmon2/humidity1_input",
        &humidity_mPct) < 0) {
    perror("read humidity");
}
```

Kode ini memperbaiki penanganan error dan parsing numerik, tetapi tetap menggunakan path yang di-hardcode sebagai contoh. Untuk implementasi produksi, temukan perangkat hwmon secara dinamis.

## 9. Perbandingan ketiga implementasi

| Aspek                   | BMP280 userspace   | AHT10 userspace                     | AHT10 kernel + DT          |
| ----------------------- | ------------------ | ----------------------------------- | -------------------------- |
| Akses utama             | `/dev/i2c-1`       | `/dev/i2c-1`                        | `/sys/class/hwmon/`        |
| Mekanisme               | `I2C_RDWR`         | `I2C_RDWR`                          | Driver kernel              |
| Konfigurasi sensor      | Aplikasi           | Aplikasi                            | Driver                     |
| Parsing frame/register  | Aplikasi           | Aplikasi                            | Driver                     |
| Kompensasi pengukuran   | Aplikasi           | Aplikasi atau library               | Driver                     |
| Deklarasi hardware      | Alamat dalam kode  | Alamat dalam kode                   | Device Tree                |
| Antarmuka aplikasi      | API buatan sendiri | API buatan sendiri                  | Antarmuka standar hwmon    |
| Kelebihan               | Kontrol penuh      | Implementasi langsung dan sederhana | Integrasi Linux lebih baik |
| Tanggung jawab aplikasi | Besar              | Besar                               | Lebih kecil                |

### Kapan menggunakan masing-masing pendekatan?

Userspace I²C sesuai untuk eksperimen, prototipe, debugging, pengujian perangkat, atau ketika Anda perlu mengakses fitur sensor yang belum didukung driver kernel.

Kernel driver + Device Tree lebih sesuai ketika perangkat menjadi bagian tetap dari platform embedded Linux, driver tersedia, dan aplikasi hanya memerlukan data pengukuran melalui antarmuka standar.

Jika sensor sudah didukung driver kernel, hindari mengakses register perangkat secara langsung dari userspace bersamaan dengan driver tersebut. Kedua pihak dapat saling mengganggu konfigurasi dan transaksi.

## 10. Best practices untuk implementasi I²C di Linux

### A. Pada userspace

1. Gunakan alamat I²C 7-bit sesuai datasheet.

2. Periksa `open()`, `ioctl()`, `read()`, dan setiap transaksi tulis.

3. Gunakan `I2C_RDWR` untuk transaksi gabungan yang memerlukan repeated START.

4. Periksa kemampuan adapter dengan `I2C_FUNCS`.

5. Validasi data mentah dan status perangkat sebelum konversi.

6. Gunakan buffer dengan panjang yang tervalidasi.

7. Jangan mengakses perangkat yang sedang dikendalikan driver kernel tanpa alasan dan mekanisme koordinasi yang jelas.

8. Pisahkan lapisan komunikasi I²C dari logika sensor dan aplikasi.

### B. Pada kernel dan Device Tree

1. Gunakan driver kernel yang tersedia jika sesuai dengan kebutuhan.

2. Ikuti binding Device Tree resmi; jangan membuat `compatible` atau properti sendiri tanpa alasan.

3. Deklarasikan perangkat sebagai child node controller I²C yang benar.

4. Pastikan alamat `reg` sesuai dengan wiring fisik.

5. Validasi DTS/DTB dan periksa log kernel jika driver gagal melakukan probe.

6. Gunakan antarmuka kernel yang sesuai, seperti hwmon untuk sensor temperatur/kelembapan.

7. Jangan mengasumsikan nomor adapter atau direktori `hwmon` akan selalu sama.

### C. Untuk debugging

Periksa perangkat dan driver:

```
i2cdetect -l
ls -l /dev/i2c-*
dmesg | grep -iE 'i2c|aht10|bmp280|hwmon'
```

Periksa antarmuka sensor:

```
for f in /sys/class/hwmon/hwmon*/name; do
    printf '%s: ' "$f"
    cat "$f"
done
```

Jika transfer gagal, periksa alamat, koneksi SDA/SCL, pull-up, catu daya, kompatibilitas tegangan, status controller, dan apakah perangkat sedang digunakan driver lain.

## 11. Ringkasan

Konsep terpenting dari catatan ini adalah pemisahan tanggung jawab antara aplikasi, kernel, dan hardware.

- `read()` dan `write()` adalah operasi file yang dapat dipakai untuk komunikasi sederhana, tetapi tidak selalu mencukupi untuk urutan transaksi I²C yang kompleks.

- `ioctl(I2C_RDWR)` menyediakan cara untuk mengirim beberapa pesan dalam satu operasi dan cocok untuk transaksi register seperti pada BMP280.

- Pada pendekatan userspace, aplikasi bertanggung jawab atas protokol sensor, konfigurasi, validasi, dan konversi data.

- Device Tree mendeskripsikan keberadaan perangkat dan alamatnya pada bus I²C; driver kernel yang cocok kemudian mengoperasikannya.

- `hwmon` menyediakan antarmuka standar sehingga aplikasi dapat membaca pengukuran tanpa mengimplementasikan protokol sensor secara langsung.

Dokumentasi lanjutan:

- [Linux I²C userspace interface](https://docs.kernel.org/i2c/dev-interface.html)

- [How to instantiate I²C devices](https://docs.kernel.org/i2c/instantiating-devices.html)

- [Linux AHT10 kernel driver](https://docs.kernel.org/hwmon/aht10.html)

- [Linux hwmon sysfs interface](https://docs.kernel.org/hwmon/sysfs-interface.html)
