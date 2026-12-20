#pragma once
#include "evidence.h"

namespace evidence {
// Use only validated, deduplicated records. Never add event counts from
// different sources, which may overlap or refer to different time ranges.
inline QStringList checks(const Review &review) {
  struct Rule {
    QString tool, field, condition, action;
  };
  static const Rule rules[] = {
      {"integrity", "sha256", "mismatch", "Dosyayı kullanmadan önce beklenen özeti ve kaynağı doğrula."},
      {"zip-inventory", "unsafe_paths", "+", "Arşivi açmadan önce hedef dizin dışına çıkan yolları incele."},
      {"zip-inventory", "links", "+", "Arşivdeki bağların hedeflerini denetle."},
      {"zip-inventory", "duplicate_names", "+", "Çakışan dosya adlarını ve üzerine yazma riskini incele."},
      {"agkor-report", "group_change", "+", "Grup üyeliği değişikliklerini onay kayıtlarıyla eşleştir."},
      {"agkor-report", "success_after_failures", "+", "İlgili girişleri olay zaman çizelgesinde doğrula."},
      {"agkor-report", "repeated_failures", "+", "Giriş eşiğini ve denemelerin zaman aralığını kontrol et."},
      {"auth-summary", "account_locked", "+", "Hesap kilitlerini destek kayıtlarıyla karşılaştır."},
      {"auth-summary", "login_failed", "+", "Başarısız girişleri olağan yoğunlukla karşılaştır."},
      {"http-headers", "*", "missing", "Başlığın bu yanıt için gerekli olup olmadığını incele."},
      {"sbom-inventory", "missing_version", "+", "Eksik sürümleri bağımlılık kayıtlarından doğrula."},
      {"sbom-inventory", "missing_license", "+", "Lisans bilgilerini bileşenlerin kaynaklarıyla karşılaştır."},
      {"sbom-inventory", "missing_sha256", "+", "Bileşen özetlerini güvenilir dağıtım kayıtlarından tamamla."},
      {"pcap-inventory", "shortened_packets", "+", "Paket uzunluğu sınırını ve kayıttaki eksikleri belgele."},
      {"integrity", "sha256", "calculated", "Hesaplanan değeri güvenilir bir referansla karşılaştır."},
      {"file-profile", "size_bytes", "zero", "Boş dosyanın beklenen çıktı olduğunu doğrula."},
  };
  QStringList steps;
  for (const auto &rule : rules) {
    const auto records = review.records.value(rule.tool);
    if (records.isEmpty())
      continue;
    const auto schema = schemas.value(rule.tool);
    for (int i = 0; i < schema.fields.size(); ++i) {
      if (rule.field != "*" && rule.field != schema.fields[i])
        continue;
      int matched = 0;
      QString value;
      for (const auto &record : records) {
        const auto f = record.value("findings").toArray().at(i).toObject();
        const auto count = f.value("count").toInteger(-1);
        const auto state = f.value("status").toString();
        if ((rule.condition == "+" && count > 0) ||
            (rule.condition == "zero" && count == 0) || state == rule.condition) {
          ++matched;
          value = displayValue(f);
        }
      }
      if (matched) {
        const auto scope = records.size() == 1 ? value
            : QString("%1/%2 analiz").arg(matched).arg(records.size());
        steps << QString("%1 · %2 (%3)\n%4").arg(schema.title, schema.labels[i], scope, rule.action);
      }
    }
  }
  if (steps.isEmpty())
    steps << "Kapsam kontrolü · Ek kural eşleşmedi\nKaynakların eksiksizliğini ve inceleme aralığını doğrula.";
  return steps;
}

inline QString markdown(const QStringList &steps, const QSet<int> &done = {}) {
  QStringList lines{"# Kontrol listesi", "", "Sayaçlar tek başına bir olayı veya güvenliği kanıtlamaz.", ""};
  for (int i = 0; i < steps.size(); ++i)
    lines << (done.contains(i) ? "- [x] " : "- [ ] ") +
             QString(steps[i]).replace("\n", " — ");
  return lines.join('\n');
}
} // namespace evidence
