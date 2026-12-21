# Pengukuran Impedansi dengan Demodulasi I/Q

## 1. Pendahuluan: Konsep Dasar Impedansi

### 1.1 Pengertian Impedansi

Dalam rangkaian listrik, impedansi (*impedance*) merupakan besaran yang menyatakan keseluruhan hambatan suatu rangkaian terhadap aliran arus listrik bolak-balik (*Alternating Current* atau AC). Berbeda dengan resistansi yang hanya menggambarkan hambatan disipatif, impedansi juga memperhitungkan pengaruh elemen penyimpan energi, seperti induktor dan kapasitor.

Impedansi dinyatakan menggunakan simbol (Z), dengan satuan Ohm ((\Omega)). Secara umum, impedansi merupakan perbandingan antara fasor tegangan dan fasor arus pada kondisi tunak sinusoidal (*sinusoidal steady state*):

$$
\boxed{Z = \frac{\underline{V}}{\underline{I}}}  $$

Dengan:

- $Z$: impedansi rangkaian ($\Omega$).

- $\underline{V}$: fasor tegangan ($V$).

- $$\underline{I}$$: fasor arus ($A$).

Penggunaan fasor sangat penting karena pada rangkaian AC, tegangan dan arus tidak selalu memiliki fase yang sama. Selain perbedaan amplitudo, terdapat kemungkinan pergeseran fase (*phase shift*) antara kedua sinyal tersebut.

Oleh karena itu, impedansi tidak cukup direpresentasikan menggunakan satu nilai resistansi saja. Impedansi perlu direpresentasikan sebagai besaran kompleks yang mengandung informasi mengenai magnitudo dan fase.

### 1.2 Representasi Kompleks Impedansi

Impedansi dinyatakan dalam bentuk bilangan kompleks:

$$
\boxed{Z = R + jX}  $$

Dengan:

- $R$: resistansi (*resistance*), yaitu bagian real dari impedansi.

- $X$: reaktansi (*reactance*), yaitu bagian imajiner dari impedansi.

- $j$: unit imajiner, dengan $j^2=-1$.

Dalam teknik elektro, simbol (j) digunakan sebagai pengganti (i) untuk menghindari kebingungan dengan simbol arus listrik (*current*).

Resistansi berkaitan dengan energi listrik yang dikonversikan menjadi bentuk energi lain, misalnya panas. Sementara itu, reaktansi berkaitan dengan penyimpanan dan pengembalian energi oleh elemen reaktif, seperti induktor dan kapasitor.

Dari representasi kompleks tersebut, impedansi dapat dinyatakan dalam dua bentuk:

**a. Bentuk rectangular**

$$
Z = R+jX  $$

Bentuk ini menunjukkan komponen real dan imajiner impedansi secara langsung.

**b. Bentuk polar**

$$
Z = |Z|\angle\theta  $$

Dengan magnitudo:

$$
\boxed{|Z|=\sqrt{R^2+X^2}}  $$

Dan sudut fase:

$$
\boxed{\theta=\tan^{-1}\left(\frac{X}{R}\right)}  $$

Dalam implementasi perhitungan, fungsi (\operatorname{atan2}(X,R)) lebih disarankan dibandingkan invers tangen biasa karena dapat menentukan kuadran sudut dengan benar.

Hubungan antara bentuk rectangular dan polar adalah:

$$
Z=|Z|(\cos\theta+j\sin\theta)  $$

Sehingga:

$$
R=|Z|\cos\theta  $$

$$
X=|Z|\sin\theta  $$

Representasi tersebut dapat divisualisasikan pada bidang kompleks. Sumbu horizontal menunjukkan resistansi, sedangkan sumbu vertikal menunjukkan reaktansi.

### 1.3 Hubungan Impedansi, Tegangan, dan Arus

Untuk memahami makna fisik impedansi, tinjau suatu rangkaian yang diberikan sinyal tegangan sinusoidal:

$$
v(t)=V_m\cos(\omega t)  $$

Dengan:

- $V_m$: amplitudo maksimum tegangan.

- $\omega$: frekuensi sudut dalam rad/s.

- $t$: waktu.

Misalkan arus yang mengalir pada rangkaian memiliki amplitudo dan fase yang berbeda:

$$
i(t)=I_m\cos(\omega t-\phi)  $$

Di sini, $\phi$ merupakan perbedaan fase antara tegangan dan arus.

Menggunakan representasi fasor:

$$
\underline{V}=V\angle 0^\circ  $$

$$
\underline{I}=I\angle-\phi  $$

Maka impedansi menjadi:

$$
Z=\frac{V\angle0^\circ}{I\angle-\phi}  $$

$$
\boxed{Z=\frac{V}{I}\angle\phi}  $$

Persamaan tersebut menunjukkan bahwa impedansi memiliki dua informasi utama:

1. **Magnitudo impedansi**, yaitu perbandingan amplitudo tegangan terhadap arus.

2. **Sudut fase impedansi**, yaitu selisih fase antara tegangan dan arus.

Dengan demikian:

$$
\boxed{|Z|=\frac{V}{I}}  $$

$$
\boxed{\theta_Z=\theta_V-\theta_I}  $$

Magnitudo dan fase merupakan dua parameter penting yang nantinya harus diperoleh dalam proses pengukuran impedansi.

> **Catatan:** Perbandingan (v(t)/i(t)) pada satu titik waktu secara umum bukan impedansi rangkaian. Definisi impedansi menggunakan rasio fasor untuk sinyal sinusoidal pada frekuensi yang sama dalam kondisi tunak. Untuk memperoleh hasil yang benar, amplitudo dan fase kedua sinyal harus diperhitungkan.

### 1.4 Karakteristik Impedansi Komponen Dasar

Setiap komponen listrik memiliki karakteristik impedansi yang berbeda. Untuk komponen ideal, karakteristik tersebut dapat diturunkan dari hubungan tegangan dan arusnya.

#### A. Resistor

Hubungan tegangan dan arus pada resistor mengikuti Hukum Ohm:

$$
v(t)=Ri(t)  $$

Jika diberikan tegangan sinusoidal:

$$
v(t)=V_m\cos(\omega t)  $$

Arus yang mengalir adalah:

$$
i(t)=\frac{V_m}{R}\cos(\omega t)  $$

Dengan demikian, tegangan dan arus memiliki fase yang sama.

Impedansi resistor adalah:

$$
\boxed{Z_R=R}  $$

Atau dalam bentuk polar:

$$
Z_R=R\angle0^\circ  $$

#### B. Induktor

Hubungan tegangan dan arus pada induktor ideal adalah:

$$
v(t)=L\frac{di(t)}{dt}  $$

Apabila arus berbentuk:

$$
i(t)=I_m\cos(\omega t)  $$

Maka tegangan induktor menjadi:

$$
v(t)=-\omega LI_m\sin(\omega t)  $$

Dengan menggunakan identitas trigonometri:

$$
v(t)=\omega LI_m\cos(\omega t+90^\circ)  $$

Artinya, tegangan mendahului arus sebesar $90^\circ$, atau arus tertinggal terhadap tegangan sebesar $90^\circ$.

Impedansi induktor ideal:

$$
\boxed{Z_L=j\omega L}  $$

Karena:

$$
\omega=2\pi f  $$

Maka:

$$
\boxed{Z_L=j2\pi fL}  $$

Magnitudo impedansinya:

$$
|Z_L|=\omega L  $$

Sudut fasenya:

$$
\theta_L=+90^\circ  $$

#### C. Kapasitor

Hubungan tegangan dan arus pada kapasitor ideal adalah:

$$
i(t)=C\frac{dv(t)}{dt}  $$

Apabila tegangan diberikan dalam bentuk:

$$
v(t)=V_m\cos(\omega t)  $$

Maka arus kapasitor menjadi:

$$
i(t)=-\omega CV_m\sin(\omega t)  $$

Atau:

$$
i(t)=\omega CV_m\cos(\omega t+90^\circ)  $$

Artinya, arus mendahului tegangan sebesar $90^\circ$.

Impedansi kapasitor ideal:

$$
\boxed{Z_C=\frac{1}{j\omega C}}  $$

Dengan menggunakan identitas $1/j=-j$:

$$
\boxed{Z_C=-\frac{j}{\omega C}}  $$

Magnitudo impedansinya:

$$
|Z_C|=\frac{1}{\omega C}  $$

Sudut fasenya:

$$
\theta_C=-90^\circ  $$

#### Ringkasan karakteristik komponen

| Komponen  | Impedansi         | Sudut fase ideal |
| --------- | ----------------- | ---------------- |
| Resistor  | $R$               | $0^\circ$        |
| Induktor  | $j\omega L$       | $+90^\circ$      |
| Kapasitor | $$-j/(\omega C)$$ | $-90^\circ$      |

### 1.5 Pengaruh Frekuensi terhadap Impedansi

Berbeda dengan resistansi ideal, impedansi komponen reaktif bergantung pada frekuensi sinyal yang diberikan.

Untuk induktor:

$$
\boxed{X_L=\omega L=2\pi fL}  $$

Artinya, semakin tinggi frekuensi, semakin besar reaktansi induktifnya.

Sebaliknya, untuk kapasitor:

$$
\boxed{X_C=-\frac{1}{\omega C}
=-\frac{1}{2\pi fC}}  $$

Magnitudo reaktansi kapasitif semakin kecil ketika frekuensi meningkat.

Perilaku tersebut dapat dirangkum sebagai berikut:

- Pada induktor, impedansi ideal meningkat seiring meningkatnya frekuensi.

- Pada kapasitor, magnitudo impedansi ideal menurun seiring meningkatnya frekuensi.

- Pada resistor ideal, impedansi tidak bergantung pada frekuensi.

Hal ini merupakan salah satu alasan mengapa pengukuran impedansi umumnya dilakukan pada beberapa frekuensi. Sebuah DUT (*Device Under Test*) dapat memiliki karakteristik impedansi yang berbeda pada frekuensi yang berbeda.

### 1.6 Mengapa Magnitudo dan Fase Harus Diukur?

Dalam pengukuran impedansi, memperoleh magnitudo saja belum cukup untuk menggambarkan karakteristik suatu DUT.

Sebagai contoh, terdapat dua DUT dengan magnitudo impedansi yang sama:

$$
Z_1=100\angle30^\circ\ \Omega  $$

$$
Z_2=100\angle-30^\circ\ \Omega  $$

Keduanya memiliki magnitudo:

$$
|Z_1|=|Z_2|=100\ \Omega  $$

Namun, komponen reaktansinya berbeda.

Untuk DUT pertama:

$$
R_1=100\cos30^\circ=86.60\ \Omega  $$

$$
X_1=100\sin30^\circ=50\ \Omega  $$

Sehingga:

$$
Z_1=86.60+j50\ \Omega  $$

Untuk DUT kedua:

$$
R_2=86.60\ \Omega  $$

$$
X_2=-50\ \Omega  $$

Sehingga:

$$
Z_2=86.60-j50\ \Omega  $$

Walaupun memiliki magnitudo yang sama, kedua DUT memiliki karakteristik reaktif yang berlawanan. DUT pertama bersifat induktif, sedangkan DUT kedua bersifat kapasitif.

Karena itu, suatu instrumen pengukuran impedansi perlu memperoleh dua parameter sekaligus:

$$
\boxed{\text{Impedansi} \longrightarrow
\left(|Z|,\theta_Z\right)}  $$

Kedua parameter tersebut kemudian dapat digunakan untuk menghitung bagian real dan imajiner impedansi:

$$
R=|Z|\cos\theta_Z  $$

$$
X=|Z|\sin\theta_Z  $$



### 1.7 Kaitan dengan Metode I/Q Demodulation

Dalam sistem pengukuran impedansi, sinyal eksitasi diberikan kepada DUT, kemudian respons tegangan dan arusnya diukur.

Informasi yang ingin diperoleh bukan hanya besar amplitudo masing-masing sinyal, tetapi juga perbedaan fase di antara keduanya.

Secara konseptual, proses pengukuran dapat dirumuskan sebagai:

$$
\boxed{Z=\frac{\underline{V}*{DUT}}{\underline{I}*{DUT}}}  $$

Salah satu pendekatan untuk memperoleh informasi kompleks tersebut adalah menggunakan **I/Q Demodulation** (*In-phase and Quadrature Demodulation*).

Metode ini memproyeksikan sinyal yang diukur terhadap dua sinyal referensi yang saling berbeda fase sebesar $90^\circ$:

- **I (In-phase):** komponen sinyal yang sefase dengan referensi.

- **Q (Quadrature):** komponen sinyal yang berbeda fase (90^\circ) dari referensi.

Kedua komponen tersebut memungkinkan amplitudo dan fase sinyal direpresentasikan dalam bentuk kompleks.

Dengan demikian, I/Q demodulation menyediakan cara untuk memperoleh informasi yang diperlukan dalam perhitungan impedansi, yaitu magnitudo dan fase respons DUT.

Prinsip matematis dan implementasinya akan dibahas pada bab berikutnya.
