#include <cmath>
#include <cstdio>

#include "../hat-nobetcisi/LinkMonitor.h"

static int failures = 0, checks = 0;
#define CHECK(x) \
  do { checks++; if (!(x)) { failures++; std::printf("  HATA %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)

static const Probe OK{true, true, true, true};
static const Probe NO_LINK{false, false, false, false};
static const Probe NO_GW{true, false, false, false};
static const Probe NO_WAN{true, true, false, false};
static const Probe NO_DNS{true, true, true, false};

static void ariza_ilk_bozulan_katmana_yazilir() {
  CHECK(classify(OK) == Fault::None);
  CHECK(classify(NO_LINK) == Fault::Link);
  CHECK(classify(NO_GW) == Fault::Gateway);
  CHECK(classify(NO_WAN) == Fault::Wan);
  CHECK(classify(NO_DNS) == Fault::Dns);
}

static void tek_kayip_kesinti_sayilmaz() {
  LinkMonitor m(3, 2);
  uint64_t t = 0;
  for (int i = 0; i < 20; i++) {
    CHECK(m.update(NO_WAN, t += 1000) == Event::None);
    CHECK(m.update(NO_WAN, t += 1000) == Event::None);
    CHECK(m.update(OK, t += 1000) == Event::None);
  }
  CHECK(m.incidents() == 0);
  CHECK(m.downtimeMs(t) == 0);
}

static void kesinti_ilk_hatali_olcumden_baslar() {
  LinkMonitor m(3, 2);
  m.update(OK, 0);
  m.update(NO_WAN, 10000);
  m.update(NO_WAN, 15000);
  CHECK(m.update(NO_WAN, 20000) == Event::Opened);
  CHECK(m.cause() == Fault::Wan);
  CHECK(m.downtimeMs(20000) == 10000);
}

static void kesinti_ilk_saglam_olcumde_biter() {
  LinkMonitor m(3, 2);
  m.update(OK, 0);
  for (uint64_t t = 10000; t <= 20000; t += 5000) m.update(NO_WAN, t);
  CHECK(m.update(OK, 40000) == Event::None);
  CHECK(m.down());
  CHECK(m.update(OK, 45000) == Event::Closed);
  CHECK(m.count() == 1);
  CHECK(m.at(0).startMs == 10000 && m.at(0).endMs == 40000);
  CHECK(m.meanRepairMs() == 30000);
  CHECK(std::fabs(m.availability(100000) - 0.70) < 1e-9);
}

static void kisa_duzelme_kesintiyi_bolmez() {
  LinkMonitor m(2, 2);
  m.update(NO_WAN, 0);
  m.update(NO_WAN, 1000);
  m.update(OK, 2000);
  m.update(NO_WAN, 3000);
  m.update(OK, 4000);
  CHECK(m.update(OK, 5000) == Event::Closed);
  CHECK(m.incidents() == 1);
  CHECK(m.at(0).endMs == 4000);
}

static void sebep_degisince_ayni_olay_surer() {
  LinkMonitor m(2, 2);
  m.update(NO_DNS, 0);
  m.update(NO_DNS, 1000);
  CHECK(m.update(NO_LINK, 5000) == Event::None);
  CHECK(m.update(NO_LINK, 6000) == Event::CauseChanged);
  CHECK(m.incidents() == 1);
  CHECK(m.at(0).cause == Fault::Dns && m.at(0).endMs == 5000);
  m.update(OK, 9000);
  CHECK(m.update(OK, 10000) == Event::Closed);
  CHECK(m.count() == 2);
  CHECK(m.at(1).cause == Fault::Link && m.at(1).startMs == 5000);
  CHECK(m.at(0).incident == m.at(1).incident);
  CHECK(m.meanRepairMs() == 9000);  // iki parça, tek olay
}

static void acik_olay_ortalamayi_bozmaz() {
  LinkMonitor m(1, 1);
  m.update(NO_WAN, 0);
  m.update(OK, 4000);        // 1. olay: 4 sn
  m.update(NO_DNS, 10000);   // 2. olay açık
  m.update(NO_LINK, 90000);  // sebep değişti, ilk parça kapandı
  CHECK(m.down());
  CHECK(m.meanRepairMs() == 4000);
  CHECK(m.downtimeMs(100000) == 94000);
}

static void farkli_hatalar_ayni_seriye_sayilir() {
  LinkMonitor m(3, 2);
  m.update(OK, 0);
  m.update(NO_DNS, 1000);
  m.update(NO_WAN, 2000);
  CHECK(m.update(NO_LINK, 3000) == Event::Opened);
  CHECK(m.cause() == Fault::Link);
  CHECK(m.downtimeMs(3000) == 2000);
}

static void kayit_dolunca_en_eski_silinir() {
  LinkMonitor m(1, 1);
  uint64_t t = 0;
  for (int i = 0; i < 40; i++) {
    m.update(NO_WAN, t += 1000);
    m.update(OK, t += 1000);
  }
  CHECK(m.count() == LinkMonitor::kHistory);
  CHECK(m.at(0).incident == 9);
  CHECK(m.at(m.count() - 1).incident == 40);
  CHECK(m.downtimeMs(t) == 40000);  // toplam, silinen kayıtları da içerir
}

static void millis_sifirlaninca_sure_bozulmaz() {
  MillisClock c;
  LinkMonitor m(1, 1);
  m.update(OK, c.extend(0xFFFFFFFFu - 5000));
  m.update(NO_WAN, c.extend(0xFFFFFFFFu - 999));
  m.update(OK, c.extend(1000));  // sayaç sıfırlandı
  CHECK(m.at(0).endMs - m.at(0).startMs == 2000);
}

int main() {
#define RUN(t) do { int before = failures; t(); std::printf("%s  %s\n", failures == before ? "GECTI" : "KALDI", #t); } while (0)
  RUN(ariza_ilk_bozulan_katmana_yazilir);
  RUN(tek_kayip_kesinti_sayilmaz);
  RUN(kesinti_ilk_hatali_olcumden_baslar);
  RUN(kesinti_ilk_saglam_olcumde_biter);
  RUN(kisa_duzelme_kesintiyi_bolmez);
  RUN(sebep_degisince_ayni_olay_surer);
  RUN(acik_olay_ortalamayi_bozmaz);
  RUN(farkli_hatalar_ayni_seriye_sayilir);
  RUN(kayit_dolunca_en_eski_silinir);
  RUN(millis_sifirlaninca_sure_bozulmaz);
  std::printf("%d kontrol, %d hata\n", checks, failures);
  return failures ? 1 : 0;
}
