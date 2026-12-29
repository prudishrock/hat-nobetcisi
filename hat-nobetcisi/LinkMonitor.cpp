#include "LinkMonitor.h"

Fault classify(const Probe& p) {
  if (!p.link) return Fault::Link;
  if (!p.gateway) return Fault::Gateway;
  if (!p.wan) return Fault::Wan;
  if (!p.dns) return Fault::Dns;
  return Fault::None;
}

const char* faultName(Fault f) {
  switch (f) {
    case Fault::None: return "OK";
    case Fault::Link: return "BAGLANTI";
    case Fault::Gateway: return "MODEM";
    case Fault::Wan: return "INTERNET";
    case Fault::Dns: return "DNS";
  }
  return "?";
}

uint64_t MillisClock::extend(uint32_t now) {
  if (now < last_) high_ += (1ULL << 32);
  last_ = now;
  return high_ + now;
}

LinkMonitor::LinkMonitor(uint8_t openAfter, uint8_t closeAfter)
    : openAfter_(openAfter ? openAfter : 1), closeAfter_(closeAfter ? closeAfter : 1) {}

Event LinkMonitor::update(const Probe& p, uint64_t nowMs) {
  if (!started_) {
    started_ = true;
    startedMs_ = nowMs;
  }
  const Fault f = classify(p);

  // Durum zaten bildiğimiz gibi: bekleyen değişiklik varsa iptal.
  if (f == cause()) {
    streak_ = 0;
    return Event::None;
  }

  // Sağlamken farklı hatalar aynı seriye sayılır, çünkü hat her durumda bozuktur.
  // Kesinti sırasında ise yeni sebebin kendisi art arda görülmelidir.
  if (streak_ == 0 || (down_ && f != pending_)) {
    streak_ = 0;
    streakStartMs_ = nowMs;
  }
  pending_ = f;
  if (streak_ < 255) streak_++;

  if (!down_) {
    if (streak_ < openAfter_) return Event::None;
    open(f, streakStartMs_, true);
    return Event::Opened;
  }
  if (f == Fault::None) {
    if (streak_ < closeAfter_) return Event::None;
    close(streakStartMs_);
    closedIncidents_++;
    return Event::Closed;
  }
  if (streak_ < openAfter_) return Event::None;
  const uint64_t changedAt = streakStartMs_;
  close(changedAt);
  open(f, changedAt, false);
  return Event::CauseChanged;
}

void LinkMonitor::open(Fault f, uint64_t startMs, bool newIncident) {
  if (newIncident) incidents_++;
  current_ = Outage{incidents_, f, startMs, 0, true};
  down_ = true;
  streak_ = 0;
}

void LinkMonitor::close(uint64_t endMs) {
  current_.endMs = endMs;
  current_.open = false;
  closedDownMs_ += endMs - current_.startMs;
  history_[head_] = current_;
  head_ = (head_ + 1) % kHistory;
  if (count_ < kHistory) count_++;
  down_ = false;
  streak_ = 0;
}

uint64_t LinkMonitor::downtimeMs(uint64_t nowMs) const {
  return closedDownMs_ + (down_ ? nowMs - current_.startMs : 0);
}

uint64_t LinkMonitor::meanRepairMs() const {
  if (closedIncidents_ == 0) return 0;
  // Açık olayın kapanmış parçaları ortalamaya girmemeli.
  uint64_t partial = 0;
  if (down_) {
    for (size_t i = 0; i < count_; i++)
      if (at(i).incident == current_.incident) partial += at(i).endMs - at(i).startMs;
  }
  return (closedDownMs_ - partial) / closedIncidents_;
}

double LinkMonitor::availability(uint64_t nowMs) const {
  if (!started_ || nowMs <= startedMs_) return 1.0;
  return 1.0 - static_cast<double>(downtimeMs(nowMs)) / static_cast<double>(nowMs - startedMs_);
}

const Outage& LinkMonitor::at(size_t i) const {
  return history_[(head_ + kHistory - count_ + i) % kHistory];
}
