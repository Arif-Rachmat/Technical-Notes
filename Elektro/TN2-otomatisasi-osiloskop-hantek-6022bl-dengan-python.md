# Otomatisasi Osiloskop Hantek 6022BL dengan Python

## 1. Pendahuluan

Dalam industri maupun laboratorium, sering kali dibutuhkan pengukuran sinyal listrik secara berulang, misalnya untuk membandingkan respons rangkaian pada beberapa kondisi uji. Otomatisasi membantu menjaga konsistensi pengaturan osiloskop dan mengurangi pekerjaan manual saat merekam data. Hal ini dapat dilakukan dengan menggunakan API berupa library [Hantek6022API](https://github.com/Ho-Ro/Hantek6022API/tree/main/examples), yang memungkinkan kita untuk mengontrol dan mengendalikan Osiloskop-6022xx beserta pengambilan datanya dengan menggunakan skrip python. Dengan begitu, sekuens otomatisasi apapun dapat dilakukan.

Hantek6022API mengendalikan kedua channel analog/osiloskop melalui USB. Dengan menggunakan library/API ini kita dapat mengatur sample rate dan rentang tegangan, membaca sampel ADC 8-bit, mengonversinya ke volt, dan mengotomatiskan pengukuran atau logging CSV.

>Pastikan osiloskop sudah diatur untuk menggunakan mode *Oscilloscope* dan bukan *Logic Analyzer*. Tekan tombol **H/P** hingga masuk sebelum menyambungkan USB. [Hantek6022API](https://github.com/Ho-Ro/Hantek6022API) · [Mode osiloskop 6022BL](https://github.com/OpenHantek/OpenHantek6022#run-openhantek6022)

## 2. Instalasi

### Linux (Debian, Ubuntu, Raspberry Pi OS)

```bash
sudo apt install git python3 python3-venv libusb-1.0-0
git clone https://github.com/Ho-Ro/Hantek6022API.git
cd Hantek6022API
python3 -m venv .venv
source .venv/bin/activate
python -m pip install .

sudo install -m 644 udev/60-hantek6022api.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules
# Cabut-pasang USB, lalu jalankan tes koneksi.
get_serial_number_6022
```

Jika akses USB ditolak saat memakai SSH, pastikan akun termasuk grup `plugdev` dan tambahkan `MODE="0660"` pada kedua aturan 6022BL. Login ulang setelah perubahan grup, muat ulang aturan, lalu cabut-pasang USB. [Aturan udev](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/udev/60-hantek6022api.rules)

### Windows (PowerShell)

1. Pasang Python 3 dan Git. Untuk driver USB, ekstrak paket Windows **MinGW x64** dari rilis OpenHantek6022, lalu klik kanan `driver\OpenHantek.inf` dan pilih **Install**. Driver **WinUSB** harus melayani kedua ID 6022BL, yaitu `04B4:602A` saat baru terhubung dan `04B5:602A` setelah firmware dimuat. Jika menggunakan Zadig, pasang WinUSB untuk `04B4:602A`, jalankan uji koneksi di bawah agar firmware dimuat, lalu pasang WinUSB untuk `04B5:602A` ketika ID itu muncul dan ulangi uji koneksi. [Rilis OpenHantek6022](https://github.com/OpenHantek/OpenHantek6022/releases) · [Panduan driver](https://github.com/OpenHantek/OpenHantek6022/blob/main/docs/build.md#signed-winusb-driver-for-hantek-6022bebl)
2. Instal paket Python dan uji koneksi. Jika muncul error pemuatan `libusb-1.0.dll`, ambil DLL resmi dengan arsitektur yang sama seperti Python dan letakkan di direktori instalasi Python yang berisi `python.exe`. [Petunjuk Windows upstream](https://github.com/Ho-Ro/Hantek6022API#it-may-even-work-under-windows) · [Unduhan libusb](https://libusb.info/)

```powershell
git clone https://github.com/Ho-Ro/Hantek6022API.git
cd Hantek6022API
py -3 -m venv .venv
.\.venv\Scripts\python.exe -m pip install .
.\.venv\Scripts\get_serial_number_6022.exe
```

Uji koneksi yang berhasil menampilkan nomor seri. Firmware khusus 6022BL dimuat ke RAM dan perlu dimuat lagi setelah USB dicabut. [Kode uji koneksi](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/get_serial_number.py)

### Integrasi dengan Projek Python

Letakkan folder library `OpenHantek6022API/` dan folder `projek-python/` di bawah direktori induk yang sama. Jika belum punya checkout, jalankan perintah berikut dari direktori induk. Argumen terakhir menentukan nama folder lokal.

```bash
git clone https://github.com/Ho-Ro/Hantek6022API.git OpenHantek6022API
```

Masuk ke folder projek dan pasang library ke virtual environment projek. Jalankan langkah pembuatan `.venv` jika belum ada.

**Linux**

```bash
cd projek-python
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -e ../OpenHantek6022API
```

**Windows (PowerShell)**

```powershell
cd projek-python
py -3 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -e ../OpenHantek6022API
```

Gunakan modul `PyHT6022` di dalam skrip projek.

```python
from PyHT6022.LibUsbScope import Oscilloscope
```

Path `../OpenHantek6022API` dipakai saat instalasi dari folder projek. Opsi `-e` membuat Python mengimpor library langsung dari checkout itu. Ulangi pemasangan sekali di setiap virtual environment projek yang membutuhkan library agar semuanya memakai sumber yang sama. Setelah terpasang, skrip dapat dijalankan dari direktori mana pun dengan interpreter virtual environment tersebut. Pengaturan udev di Linux atau driver USB di Windows mengikuti langkah di atas. [Dokumentasi editable install pip](https://pip.pypa.io/en/stable/topics/local-project-installs/#editable-installs)

## 3. Kalibrasi

Untuk kalibrasi awal, lepas DUT dan hubungkan kedua input ke GND (0 V). Pilih satu perintah sesuai kebutuhan.

| Perintah | Hasil |
|---|---|
| `calibrate_6022 -e` | Ukur offset nol dan simpan ke EEPROM. |
| `calibrate_6022 -eg` | Ukur offset dan gain, lalu simpan ke EEPROM. Setelah 0 V, ikuti prompt untuk memberi referensi DC sekitar 0,4 V, 0,8 V, 2 V, dan 4 V pada kedua input. Ketik nilai aktual yang diukur multimeter. |

Di PowerShell, jalankan `.\.venv\Scripts\calibrate_6022.exe` dengan opsi yang sama. Saat akuisisi rutin, panggil `get_calibration_values()` sekali per objek untuk memuat koreksi yang tersimpan. [Kode kalibrasi](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/calibrate.py#L239) · [Pembacaan EEPROM](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L408)

## 4. Akuisisi pertama dari Python

Contoh ini mengambil **4.096 sampel per kanal pada 100 kS/s**. CH1 memakai rentang nominal **±1 V**, CH2 **±5 V**, dan kedua probe disetel ×1. Salin kelima blok Python di bawah secara berurutan ke satu file `ukur.py`. Blok terakhir menjalankan seluruh tahapan.

### 4.1 Inisialisasi perangkat

```python
from PyHT6022.LibUsbScope import Oscilloscope


def init_scope(scope):
    if not scope.setup():
        raise RuntimeError("Hantek tidak terdeteksi.")
    if not scope.open_handle():
        raise RuntimeError("Akses USB gagal dibuka.")
    if not scope.is_device_firmware_present and not scope.flash_firmware():
        raise RuntimeError("Firmware Hantek gagal dimuat.")
```

`setup()` mencari perangkat yang didukung. `open_handle()` membuka dan mengklaim antarmuka USB. Jika firmware yang sesuai belum aktif, `flash_firmware()` memilih firmware melalui PID, memuatnya ke RAM, lalu mendeteksi ulang perangkat dan membuka koneksi kembali. Saat firmware pertama kali dimuat, USB ID 6022BL berubah dari `04B4:602A` ke `04B5:602A`. [Inisialisasi](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L160) · [Pemuatan firmware](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L310)

### 4.2 Muat kalibrasi dan atur akuisisi

```python
RATE_INDEX = 110
RANGE_CH1, RANGE_CH2 = 5, 1


def configure_scope(scope):
    scope.get_calibration_values(timeout=1000)
    scope.set_num_channels(2)
    scope.set_ch1_ch2_ac_dc(scope.DC_DC)
    scope.set_sample_rate(RATE_INDEX)
    scope.set_ch1_voltage_range(RANGE_CH1)
    scope.set_ch2_voltage_range(RANGE_CH2)
```

- **Kalibrasi.** `get_calibration_values()` membaca koreksi offset dan gain dari EEPROM ke objek `scope`. Panggil sekali per objek sebelum scaling. Untuk **mengukur ulang** dan menyimpan koreksi, gunakan `calibrate_6022` seperti pada bagian 3. [Pembacaan kalibrasi](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L408)
- **Kanal dan kopling.** Nilai `2` mengaktifkan CH1 dan CH2 secara sinkron. `DC_DC` memakai kopling DC pada kedua input. [Konfigurasi kanal](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L872) · [Kopling DC](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L992)

#### Kode sample rate

`set_sample_rate()` menerima **indeks integer**. Untuk 100 kS/s gunakan `110` di API dan `-r 100` di CLI `capture_6022`. Untuk memperoleh laju dalam sampel per detik, gunakan `Oscilloscope.SAMPLE_RATES[RATE_INDEX][1]`.

| Indeks | Sample rate | Indeks | Sample rate |
|---:|---:|---:|---:|
| `102` | 20 kS/s | `1` | 1 MS/s |
| `103` | 32 kS/s | `2` | 2 MS/s |
| `104` | 40 kS/s | `3` | 3 MS/s |
| `105` | 50 kS/s | `4` | 4 MS/s |
| `106` | 64 kS/s | `5` | 5 MS/s |
| `110` | 100 kS/s | `6` | 6 MS/s |
| `113` | 128 kS/s | `8` | 8 MS/s |
| `120` | 200 kS/s | `10` | 10 MS/s |
| `140` | 400 kS/s | `12` | 12 MS/s |
| `150` | 500 kS/s | `15` | 15 MS/s |
| `164` | 640 kS/s | `16` | 16 MS/s |
| | | `24` | 24 MS/s |
| | | `30` | 30 MS/s |
| | | `48` | 48 MS/s |

> **Catatan:** Beberapa sampling rate tidak tersedia untuk Hantek-6022BL, dan program tidak akan mengembalikan/menyatakan error meskipun osiloskop tidak dapat menggunakan sampling rate tersebut (sehingga periode pembacaan tidak sesuai harapan). Beberapa diantaranya yang telah diketahui tidak tersedia adalah 48MSPS, 30MSPS, dan 640KSPS. Dibutuhkan pengujian lebih lanjut untuk sampling rate lainnya

#### Kode rentang tegangan

| Indeks `range_index` | Gain analog | Rentang nominal di BNC | Faktor konversi dasar |
|---:|---:|---:|---:|
| `1` | ×1 | ±5 V | 40 mV/count |
| `2` | ×2 | ±2,5 V | 20 mV/count |
| `5` | ×5 | ±1 V | 8 mV/count |
| `10` | ×10 | ±0,5 V | 4 mV/count |

Faktor dasar dihitung dari `scale_read_data()` dengan probe ×1 dan faktor koreksi gain 1. Pilih rentang yang mencakup amplitudo **dan offset DC** sinyal. Contoh, sinyal 0–3,3 V dengan probe ×1 cocok untuk indeks `1`. Jika banyak sampel tertahan di `0` atau `255`, periksa clipping dan coba rentang lebih lebar. [Indeks `VOLTAGE_RANGES`](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L117) · [Implementasi scaling](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L748)

### 4.3 Ambil satu blok sampel ADC

```python
def read_adc(scope, sample_count):
    adc1, adc2 = scope.read_data(
        data_size=sample_count, raw=False, timeout=2000
    )
    if len(adc1) != sample_count or len(adc2) != sample_count:
        raise RuntimeError("Blok sampel tidak lengkap.")
    return adc1, adc2
```

`data_size` adalah jumlah sampel **per kanal**. `read_data()` memulai dan menghentikan akuisisi blok secara otomatis. Dengan `raw=False`, hasilnya dua `array('B')` berisi kode ADC `0–255` yang bisa langsung diteruskan ke fungsi scaling. `timeout=2000` memberi batas 2 detik untuk pembacaan bulk USB. [Implementasi `read_data()`](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L546)

### 4.4 Konversi ADC ke volt dan buat sumbu waktu

```python
def scale_capture(scope, adc1, adc2):
    ch1_v = scope.scale_read_data(adc1, RANGE_CH1, channel=1, probe=1)
    ch2_v = scope.scale_read_data(adc2, RANGE_CH2, channel=2, probe=1)
    time_s, rate_label = scope.convert_sampling_rate_to_measurement_times(
        len(adc1), RATE_INDEX
    )
    return time_s, ch1_v, ch2_v, rate_label
```

Gunakan **indeks rentang yang sama dengan pengaturan hardware** dan nomor kanal yang tepat agar koreksi EEPROM sesuai. Jika probe fisik disetel ×10, gunakan `probe=10` untuk memperoleh tegangan di ujung probe. Probe ×10 dan gain analog ×10 adalah dua pengaturan yang independen.

```text
V = (ADC - 128 - offset_total) × (0.04 / range_index) × gain_koreksi × probe
```

`128` adalah titik tengah nominal ADC. `offset_total` adalah offset EEPROM ditambah koreksi opsional `offset`, dalam count. `gain_koreksi` adalah faktor kalibrasi dari API. Contoh untuk CH1, jika ADC = 155, offset total = 2 count, gain koreksi = 1, dan probe ×1, hasilnya **(155 − 128 − 2) × 0,008 = 0,200 V**. Untuk satu sampel, gunakan `adc_to_voltage()`. [Konversi blok dan sampel tunggal](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L748)

Sumbu waktu dihitung dengan `t[i] = i / fs`. Pada 100 kS/s, jarak antarsampel adalah **10 µs**. Untuk 4.096 sampel yang dimulai dari `t=0`, stempel waktu terakhir adalah **40,95 ms**. [Konversi sumbu waktu](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py#L858)

### 4.5 Jalankan rangkaian pengukuran

```python
if __name__ == "__main__":
    scope = Oscilloscope()
    try:
        init_scope(scope)
        configure_scope(scope)
        adc1, adc2 = read_adc(scope, sample_count=4096)
        time_s, ch1_v, ch2_v, rate_label = scale_capture(scope, adc1, adc2)
    finally:
        scope.close_handle()

    print(f"{len(time_s)} sampel per kanal @ {rate_label}")
    print(f"t={time_s[0]:.6f} s | CH1={ch1_v[0]:.3f} V | CH2={ch2_v[0]:.3f} V")
```

Jalankan `python ukur.py` di venv Linux atau `.\.venv\Scripts\python.exe ukur.py` di PowerShell. Baris pertama menampilkan `4096 sampel per kanal @ 100 kS/s`. Baris kedua menampilkan tegangan sampel pertama kedua kanal. `finally` menutup handle USB saat pengukuran berhasil atau memunculkan error.

## 5. Referensi API

| Metode `Oscilloscope` | Fungsi |
|---|---|
| `setup()` / `open_handle()` / `close_handle()` | Deteksi perangkat, buka akses USB, lalu tutup handle setelah selesai. |
| `flash_firmware()` | Muat firmware ke RAM. Firmware BL dipilih otomatis berdasarkan USB PID `602A`. |
| `get_calibration_values(size=32, timeout=0)` | Baca EEPROM dan siapkan koreksi offset serta gain. |
| `set_num_channels(nchannels)` | `1` untuk CH1 saja, `2` untuk CH1 dan CH2. |
| `set_sample_rate(rate_index)` | Pilih indeks dari `SAMPLE_RATES`. |
| `set_ch1_voltage_range(range_index)` / `set_ch2_voltage_range(range_index)` | Pilih gain analog `1`, `2`, `5`, atau `10` per kanal. |
| `set_ch1_ch2_ac_dc(ac_dc)` | Pilih kopling kedua kanal. Gunakan `scope.DC_DC` pada unit standar. Kopling AC membutuhkan modifikasi hardware. |
| `read_data(data_size=1024, raw=False, timeout=0)` | Baca blok sinkron `(ch1, ch2)`. `data_size` per kanal. Default menghasilkan dua `array('B')`, sedangkan `raw=True` menghasilkan data biner. Timeout dalam ms, `0` berarti tanpa batas. Akuisisi dimulai dan dihentikan oleh metode ini. |
| `scale_read_data(read_data, voltage_range=1, channel=1, probe=1, offset=0)` | Ubah satu blok ADC menjadi daftar tegangan. Gunakan `adc_to_voltage(...)` untuk satu nilai. |
| `convert_sampling_rate_to_measurement_times(num_points, rate_index)` | Kembalikan `(waktu_dalam_detik, label_sample_rate)`. |
| `read_async(callback, data_size, outstanding_transfers=3, raw=False)` | Streaming ke `callback(ch1, ch2)`. Urutannya `start_capture()` → `read_async(...)` → panggil `poll()` berulang → `stop_capture()` dan `.set()` pada event dari `read_async()`. |

Trigger level atau edge pada jalur akuisisi ini dapat diterapkan di software dari sampel yang diterima. [Kode API](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/PyHT6022/LibUsbScope.py) · [Dokumentasi hardware dan firmware](https://github.com/Ho-Ro/Hantek6022API/blob/cf6a1032f1064397b98da6f297f7ba6f71b5fb78/docs/README.md)

### Logging CSV dari terminal

```bash
capture_6022 -r 100 -t 1 -x 5 -y 1 -o capture.csv
```

Perintah ini merekam dua kanal selama 1 detik pada 100 kS/s dengan gain CH1 ×5 dan CH2 ×1. CSV berisi waktu (s), CH1 (V), dan CH2 (V), tanpa header. `-r` pada CLI memakai kS/s. Di PowerShell, ganti nama perintah dengan `.\.venv\Scripts\capture_6022.exe`.
