// Hat Nöbetçisi: internet kesintisini ve hangi katmanda olduğunu kaydeder.
#include <Arduino.h>
#include <WiFi.h>
#include "ping/ping_sock.h"

#include "LinkMonitor.h"
#include "config.h"

static LinkMonitor monitor;
static MillisClock clock64;
static Fault injected = Fault::None;  // test için taklit edilen arıza

// ── Ölçümler ────────────────────────────────────────────────────────────────
static void onPingEnd(esp_ping_handle_t, void* arg) {
  xSemaphoreGive(static_cast<SemaphoreHandle_t>(arg));
}

static bool pingOnce(IPAddress ip) {
  SemaphoreHandle_t done = xSemaphoreCreateBinary();
  if (!done) return false;

  esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
  cfg.count = 1;
  cfg.timeout_ms = PROBE_TIMEOUT_MS;
  ipaddr_aton(ip.toString().c_str(), &cfg.target_addr);

  esp_ping_callbacks_t cb = {};
  cb.cb_args = done;
  cb.on_ping_end = onPingEnd;

  esp_ping_handle_t h = nullptr;
  uint32_t replies = 0;
  if (esp_ping_new_session(&cfg, &cb, &h) == ESP_OK) {
    if (esp_ping_start(h) == ESP_OK) xSemaphoreTake(done, portMAX_DELAY);
    esp_ping_get_profile(h, ESP_PING_PROF_REPLY, &replies, sizeof(replies));
    esp_ping_delete_session(h);
  }
  vSemaphoreDelete(done);
  return replies > 0;
}

static bool tcpReachable(IPAddress ip, uint16_t port) {
  WiFiClient c;
  const bool ok = c.connect(ip, port, PROBE_TIMEOUT_MS);
  c.stop();
  return ok;
}

static Probe measure() {
  Probe p = {false, false, false, false};
  p.link = WiFi.status() == WL_CONNECTED;
  if (p.link) {
    // Tek bir sunucunun arızası kesinti sayılmasın diye iki hedef denenir.
    p.wan = tcpReachable(IPAddress(1, 1, 1, 1), 443) || tcpReachable(IPAddress(8, 8, 8, 8), 443);
    // İnternete çıkılabiliyorsa modem de çalışıyordur. Bazı modemler ping'e yanıt vermez.
    p.gateway = p.wan || pingOnce(WiFi.gatewayIP());
    IPAddress resolved;
    p.dns = p.wan && WiFi.hostByName(DNS_TEST_HOST, resolved) == 1;
  }
  switch (injected) {
    case Fault::Link: p.link = false; break;
    case Fault::Gateway: p.gateway = false; break;
    case Fault::Wan: p.wan = false; break;
    case Fault::Dns: p.dns = false; break;
    case Fault::None: break;
  }
  return p;
}

// ── Çıktı ───────────────────────────────────────────────────────────────────
static void showLeds(Fault f) {
  // Arızanın altındaki katmanlar yanar, arızalı katman ve üstü söner.
  const uint8_t broken = f == Fault::None ? 5 : static_cast<uint8_t>(f);
  const uint8_t pins[] = {LED_LINK, LED_GATEWAY, LED_WAN, LED_DNS};
  for (uint8_t i = 0; i < 4; i++) digitalWrite(pins[i], i + 1 < broken ? HIGH : LOW);
}

static void printStatus(uint64_t now) {
  Serial.printf("durum=%s olay=%u kesinti_sn=%llu ort_onarim_sn=%llu erisilebilirlik=%%%.3f\n",
                faultName(monitor.cause()), (unsigned)monitor.incidents(),
                (unsigned long long)(monitor.downtimeMs(now) / 1000),
                (unsigned long long)(monitor.meanRepairMs() / 1000),
                monitor.availability(now) * 100.0);
}

static void printLog() {
  Serial.println("olay,sebep,baslangic_sn,sure_sn");
  for (size_t i = 0; i < monitor.count(); i++) {
    const Outage& o = monitor.at(i);
    Serial.printf("%u,%s,%llu,%llu\n", (unsigned)o.incident, faultName(o.cause),
                  (unsigned long long)(o.startMs / 1000),
                  (unsigned long long)((o.endMs - o.startMs) / 1000));
  }
}

// ── Komutlar ────────────────────────────────────────────────────────────────
static void setInjected(Fault f) {
  injected = f;
  Serial.printf("taklit edilen ariza: %s\n", faultName(f));
}

static void handleSerial(uint64_t now) {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd == "durum") printStatus(now);
  else if (cmd == "kayit") printLog();
  else if (cmd == "ariza link") setInjected(Fault::Link);
  else if (cmd == "ariza modem") setInjected(Fault::Gateway);
  else if (cmd == "ariza internet") setInjected(Fault::Wan);
  else if (cmd == "ariza dns") setInjected(Fault::Dns);
  else if (cmd == "ariza yok") setInjected(Fault::None);
  else if (cmd.length()) Serial.println("komutlar: durum, kayit, ariza link|modem|internet|dns|yok");
}

static void handleButton() {
  static bool wasDown = false;
  static uint32_t lastChange = 0;
  const bool isDown = digitalRead(BTN_FAULT) == LOW;
  if (isDown == wasDown || millis() - lastChange < 50) return;
  wasDown = isDown;
  lastChange = millis();
  if (isDown) setInjected(static_cast<Fault>((static_cast<uint8_t>(injected) + 1) % 5));
}

void setup() {
  Serial.begin(115200);
  const uint8_t leds[] = {LED_LINK, LED_GATEWAY, LED_WAN, LED_DNS};
  for (uint8_t pin : leds) pinMode(pin, OUTPUT);
  pinMode(BTN_FAULT, INPUT_PULLUP);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (uint32_t t = millis(); WiFi.status() != WL_CONNECTED && millis() - t < 15000;) delay(100);
  Serial.println("Hat Nobetcisi hazir. Komutlar icin 'yardim' yaz.");
}

void loop() {
  static uint32_t lastProbe = 0;
  static bool first = true;
  const uint64_t now = clock64.extend(millis());

  handleSerial(now);
  handleButton();

  if (first || millis() - lastProbe >= PROBE_PERIOD_MS) {
    first = false;
    lastProbe = millis();
    const Probe p = measure();
    showLeds(classify(p));
    // Kesinti başlangıcı ölçümün başladığı ana yazılır.
    switch (monitor.update(p, now)) {
      case Event::Opened: Serial.printf("KESINTI basladi: %s\n", faultName(monitor.cause())); break;
      case Event::CauseChanged: Serial.printf("SEBEP degisti: %s\n", faultName(monitor.cause())); break;
      case Event::Closed: Serial.println("Hat duzeldi."); printStatus(now); break;
      case Event::None: break;
    }
  }
  delay(5);
}
