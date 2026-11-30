# Mini AGV — STM32 Gömülü Kontrol Yazılımı (v0.1.0)

Otonom forklift (AGV) projesi öncesinde donanım-yazılım entegrasyonunu test etmek amacıyla geliştirilen mini prototip aracın STM32 HAL tabanlı gömülü yazılımıdır.

## Temel Özellikler

* **Bluetooth Kontrolü (UART Interrupt):** Mobil uygulamadan gelen hareket komutlarını işlemciyi kilitlemeden kesme (interrupt) tabanlı olarak okur.
* **PWM Hız ve Yön Kontrolü:** L298N motor sürücü üzerinden DC motorun hızını ve ileri/geri yönünü kontrol eder.
* **Donanımsal Enkoder Okuma:** Timer Encoder Mode kullanarak motor devrini (RPM) işlemciye yük bindirmeden hesaplar.
* **Engel Güvenlik Kilidi (Safety Override):** Ön mesafe sensörü kritik sınırın (20 cm) altına düştüğünde ileri yönlü hareketi otomatik keser, sesli/ışıklı uyarı verir ve yalnızca geri manevraya izin verir.
* **Canlı Telemetri:** Her 200 ms'de bir güncel komut, RPM ve engel mesafesi bilgisini seri port üzerinden mobil uygulamaya iletir.

---

## Donanım Pin Bağlantı Tablosu (STM32F103C8T6)

Elektronik ve PCB tasarımı için referans alınan varsayılan pin dağılımı:

| Çevre Birimi | STM32 Pini | Mod / Protokol | Açıklama |
| :--- | :--- | :--- | :--- |
| **Bluetooth TX / RX** | `PA9` / `PA10` | `USART1` (115200 bps) | Çapraz bağlanır (Modül TX → PA10, RX → PA9) |
| **Motor PWM (ENA)** | `PA8` | `TIM1_CH1` (PWM) | L298N hız kontrol pini |
| **Motor Yön (IN1 / IN2)** | `PB0` / `PB1` | `GPIO_Output` | İleri / Geri yön kontrolü |
| **Enkoder A / B** | `PA0` / `PA1` | `TIM2_CH1 / CH2` | Donanımsal Encoder Mode |
| **Mesafe Trig / Echo** | `PB4` / `PB5` | `GPIO` + `TIM3` | HC-SR04 (Echo pini için 3.3V lojik uyumu gerekir) |
| **Buzzer** | `PB6` | `GPIO_Output` | Engel uyarı sesi |
| **Durum LED'i** | `PC13` | `GPIO_Output` | Dahili uyarı LED'i (Aktif-Düşük) |

---

## Haberleşme Protokolü (Mobil Uygulama ↔ STM32)

* **Telefondan Gelen Komutlar (Tek Karakter):**
  * `F` : İleri git (Forward)
  * `B` : Geri git (Backward)
  * `S` : Dur (Stop)

* **STM32'den Gönderilen Telemetri Paketi (200 ms periyot):**
  ```text
  CMD:F | RPM:145.2 | DIST:48 cm