#pragma once
#include <stddef.h>
#include <stdint.h>

// Donanımdan bağımsız kesinti takibi. Arduino'ya bağlı değildir,
// bu yüzden bilgisayarda test edilebilir (bkz. tests/).

// Katmanlar aşağıdan yukarıya sıralıdır. Arıza, bozulan ilk katmana yazılır.
enum class Fault : uint8_t { None, Link, Gateway, Wan, Dns };

struct Probe {
  bool link;     // Wi-Fi veya Ethernet bağlı mı
  bool gateway;  // modem yanıt veriyor mu
  bool wan;      // dışarıdaki bir IP'ye ulaşılıyor mu
  bool dns;      // alan adı çözülüyor mu
};

Fault classify(const Probe& p);
const char* faultName(Fault f);

struct Outage {
  uint32_t incident;  // sebebi değişen kesinti aynı olay numarasını korur
  Fault cause;
  uint64_t startMs;
  uint64_t endMs;  // open ise geçersiz
  bool open;
};

enum class Event : uint8_t { None, Opened, CauseChanged, Closed };

// 32 bitlik millis() yaklaşık 49,7 günde sıfırlanır. Bu sınıf onu 64 bite taşır.
class MillisClock {
 public:
  uint64_t extend(uint32_t now);

 private:
  uint32_t last_ = 0;
  uint64_t high_ = 0;
};

class LinkMonitor {
 public:
  static const size_t kHistory = 32;

  // openAfter: kesinti saymak için art arda gereken hatalı ölçüm sayısı.
  // closeAfter: düzeldi demek için art arda gereken sağlam ölçüm sayısı.
  explicit LinkMonitor(uint8_t openAfter = 3, uint8_t closeAfter = 2);

  Event update(const Probe& p, uint64_t nowMs);

  bool down() const { return down_; }
  Fault cause() const { return down_ ? current_.cause : Fault::None; }
  uint32_t incidents() const { return incidents_; }

  uint64_t downtimeMs(uint64_t nowMs) const;
  uint64_t meanRepairMs() const;  // yalnızca kapanmış olaylar
  double availability(uint64_t nowMs) const;  // 0..1

  size_t count() const { return count_; }
  const Outage& at(size_t i) const;  // 0 = en eski kayıt

 private:
  void open(Fault f, uint64_t startMs, bool newIncident);
  void close(uint64_t endMs);

  uint8_t openAfter_, closeAfter_;
  bool started_ = false;
  uint64_t startedMs_ = 0;

  bool down_ = false;
  Outage current_{};
  uint32_t incidents_ = 0;
  uint32_t closedIncidents_ = 0;
  uint64_t closedDownMs_ = 0;

  uint8_t streak_ = 0;  // aynı yönde art arda ölçüm sayısı
  Fault pending_ = Fault::None;
  uint64_t streakStartMs_ = 0;

  Outage history_[kHistory]{};
  size_t head_ = 0, count_ = 0;
};
