# Hat Nöbetçisi

İnternet kesintisinin ne zaman başladığını, ne kadar sürdüğünü ve hangi katmanda olduğunu kaydeden ESP32 cihazı.

"İnternet yok" şikâyetinin sebebi Wi-Fi, modem, dış hat veya DNS olabilir. Cihaz her 5 saniyede bu katmanları aşağıdan yukarıya dener ve kesintiyi bozulan ilk katmana yazar.

```mermaid
flowchart LR
    A[Bağlantı] --> B[Modem] --> C[İnternet] --> D[DNS]
    A & B & C & D --> S[Bozulan ilk katmanı bul]
    S --> T[Kesinti takibi<br>3 hatalı aç, 2 sağlam kapat]
    T --> L[LED'ler]
    T --> K[Kayıt ve özet]
```

| Katman | Nasıl ölçülür | LED |
| --- | --- | --- |
| Bağlantı | Wi-Fi durumu | GPIO16 |
| Modem | ICMP ping | GPIO17 |
| İnternet | 1.1.1.1 veya 8.8.8.8 adresine TCP 443 | GPIO18 |
| DNS | Alan adı çözme | GPIO19 |

Arızalı katman ve üstündeki LED'ler söner. İlk sönen LED arızanın yerini gösterir.

## Kesinti nasıl sayılır

- Art arda 3 hatalı ölçüm kesinti açar, 2 sağlam ölçüm kapatır. Tek paket kaybı alarm üretmez.
- Başlangıç, ilk hatalı ölçümün zamanıdır. Onayı beklerken geçen süre de kesintiye yazılır.
- Kesinti sürerken sebep değişirse olay numarası aynı kalır, yeni sebep ayrı satıra yazılır.
- Ortalama onarım süresi ve erişilebilirlik yüzdesi hesaplanır.
- `millis()` sayacı 49,7 günde sıfırlandığı için zaman 64 bit tutulur.

## Çalıştırma

**Simülatörde:** [Wokwi](https://wokwi.com) üzerinde yeni bir ESP32 projesi aç. `hat-nobetcisi/` içindeki dosyaları ve `wokwi/diagram.json` dosyasını yükle, `.ino` içeriğini `sketch.ino` dosyasına yapıştır.

**Kartta:** `secrets.example.h` dosyasını `secrets.h` adıyla kopyala, Wi-Fi bilgilerini yaz ve Arduino IDE ile yükle. Seri port hızı 115200.

**Testler:** `make test`

## Komutlar

| Komut | İşlev |
| --- | --- |
| `durum` | Anlık durum ve özet |
| `kayit` | Kapanmış kesintiler, CSV olarak |
| `ariza link`, `modem`, `internet`, `dns`, `yok` | Arıza taklidi |

Butona her basış da sıradaki arızayı taklit eder.

Simülatörden örnek çıktı:

```
taklit edilen ariza: BAGLANTI
KESINTI basladi: BAGLANTI
taklit edilen ariza: OK
Hat duzeldi.
durum=OK olay=1 kesinti_sn=20 ort_onarim_sn=20 erisilebilirlik=%49.993
olay,sebep,baslangic_sn,sure_sn
1,BAGLANTI,18,20
```

## Yapı

- `LinkMonitor`: sınıflandırma ve kesinti mantığı. Arduino'ya bağlı değildir, bilgisayarda test edilir.
- `hat-nobetcisi.ino`: ölçümler, LED'ler ve seri port.
- `tests/`: 10 test. Titreşim, sebep değişimi, kayıt taşması ve sayaç sıfırlanması dahil.

## Durum ve sınırlar

- Kesinti mantığı bilgisayarda test edildi. Yazılım Wokwi simülatöründe arıza taklidiyle denendi, fiziksel kartta henüz denenmedi.
- Kayıtlar RAM'de tutulur, güç kesilince silinir. Son 32 kayıt saklanır.
- DNS yanıtı önbellekten gelebilir. Bu durumda DNS arızası geç fark edilir.
- Cihaz açılıştan beri geçen süreyi yazar, gerçek saat tutmaz.

Geliştirirken Claude kullanıldı.
