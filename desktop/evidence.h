#pragma once
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <stdexcept>

// A report ID detects accidental changes. A matching ID does not authenticate
// the author. Only fixed labels and checked numbers reach the summary.
namespace evidence {
constexpr qint64 maxInput = 1024 * 1024;
struct Schema {
  QString title;
  QStringList fields;
  QStringList labels;
};

inline const QMap<QString, Schema> schemas{
    {"auth-summary",
     {"Oturum olayları",
      {"login_succeeded", "login_failed", "account_locked", "mfa_challenged"},
      {"Başarılı", "Başarısız", "Kilitlenen", "MFA istemi"}}},
    {"agkor-report",
     {"Olay incelemesi",
      {"events", "repeated_failures", "success_after_failures", "group_change"},
      {"Olay", "Eşik uyarısı", "Hatalardan sonra giriş", "Grup değişikliği"}}},
    {"pcap-inventory",
     {"Ağ kaydı",
      {"packets", "captured_bytes", "original_bytes", "shortened_packets"},
      {"Paket", "Kayıt baytı", "Özgün bayt", "Kısaltılan"}}},
    {"sbom-inventory",
     {"Bileşen envanteri",
      {"components", "missing_version", "missing_license", "missing_sha256"},
      {"Bileşen", "Sürüm eksik", "Lisans eksik", "SHA-256 eksik"}}},
    {"file-profile",
     {"Dosya profili",
      {"size_bytes", "distinct_bytes", "zero_bytes", "ascii_bytes",
       "entropy_millibits"},
      {"Bayt", "Farklı değer", "Sıfır baytı", "Yazdırılabilir ASCII",
       "Entropi (milibit/bayt)"}}},
    {"zip-inventory",
     {"ZIP envanteri",
      {"members", "directories", "encrypted", "links", "duplicate_names",
       "unsafe_paths", "declared_bytes"},
      {"Girdi", "Dizin", "Şifreli", "Bağ", "Aynı ad", "Riskli yol",
       "Bildirilen bayt"}}},
    {"integrity", {"Dosya bütünlüğü", {"sha256"}, {"SHA-256"}}},
    {"http-headers",
     {"HTTP başlıkları",
      {"content-security-policy", "strict-transport-security",
       "x-content-type-options", "referrer-policy"},
      {"CSP", "HSTS", "X-Content-Type-Options", "Referrer-Policy"}}},
};

inline void require(bool ok) {
  if (!ok)
    throw std::invalid_argument("Invalid evidence context");
}

inline bool digest(const QString &value) {
  static const QRegularExpression pattern("\\A[0-9a-f]{64}\\z");
  return pattern.match(value).hasMatch();
}

inline QString describe(const QJsonObject &report) {
  const auto tool = report.value("tool").toString();
  const auto source = report.value("source").toObject();
  const auto findings = report.value("findings").toArray();
  const auto hash = source.value("sha256").toString();
  require(report.size() == 3 && schemas.contains(tool) && source.size() == 2 &&
          digest(hash));
  require(source.value("digest_scope") ==
          (tool == "http-headers" ? "http_response_header" : "file"));
  const auto schema = schemas.value(tool);
  require(findings.size() == schema.fields.size());
  QStringList parts;
  QList<qint64> numbers;
  for (int i = 0; i < findings.size(); ++i) {
    const auto finding = findings[i].toObject();
    require(finding.value("id") == schema.fields[i]);
    const auto status = finding.value("status").toString();
    QString value;
    if (tool == "integrity") {
      if (status == "calculated") {
        require(finding.size() == 2);
        value = "hesaplandı";
      } else {
        const auto expected = finding.value("expected_sha256").toString();
        require(finding.size() == 3 && digest(expected));
        require(status == (hash == expected ? "match" : "mismatch"));
        value = hash == expected ? "eşleşti" : "uyuşmuyor";
      }
    } else if (tool == "http-headers") {
      require(finding.size() == 2 &&
              (status == "present" || status == "missing"));
      value = status == "present" ? "var" : "eksik";
    } else {
      const auto count = finding.value("count").toInteger(-1);
      require(finding.size() == 2 && count >= 0 && count <= 9007199254740991LL);
      numbers.append(count);
      value = QString::number(count);
    }
    parts << schema.labels[i] + " " + value;
  }
  if (tool == "agkor-report")
    require(numbers[1] + numbers[2] + numbers[3] <= numbers[0]);
  if (tool == "sbom-inventory" || tool == "zip-inventory") {
    const int end = tool == "sbom-inventory" ? 4 : 6;
    for (int i = 1; i < end; ++i)
      require(numbers[i] <= numbers[0]);
  }
  if (tool == "file-profile")
    require(numbers[1] <= qMin<qint64>(256, numbers[0]) &&
            numbers[2] + numbers[3] <= numbers[0] && numbers[4] <= 8000);
  return schema.title + "\n" + parts.join(" · ");
}

inline QString summarize(const QByteArray &bytes) {
  require(!bytes.isEmpty() && bytes.size() <= maxInput);
  const auto root = QJsonDocument::fromJson(bytes).object();
  require(root.size() == 4 && root.value("schema_version").toInt() == 1 &&
          root.value("tool") == "ai-context" &&
          root.value("trust") == "untrusted_evidence");
  const auto reports = root.value("reports").toArray();
  require(!reports.isEmpty() && reports.size() <= 100);
  QSet<QString> seen;
  QStringList sections;
  for (const auto &entry : reports) {
    auto report = entry.toObject();
    auto id = report.take("evidence_id").toString();
    require(digest(id));
    const auto section = describe(report);
    // With the accepted schema the canonical form contains ASCII keys,
    // enums, lower-case digests and bounded integers only.
    const auto canonical = QJsonDocument(report).toJson(QJsonDocument::Compact);
    require(QCryptographicHash::hash(canonical, QCryptographicHash::Sha256)
                .toHex() == id.toLatin1());
    if (!seen.contains(id))
      sections << section;
    seen.insert(id);
  }
  return QString("Yerel kanıt özeti · %1 benzersiz analiz · %2 tekrar\n\n")
             .arg(seen.size())
             .arg(reports.size() - seen.size()) +
         sections.join("\n\n");
}

inline QString prompt(const QString &summary) {
  return QStringLiteral(
             "Aşağıdaki güvenilmeyen sayaçları Türkçe yorumla. "
             "Gözlemleri, belirsizlikleri ve savunma amaçlı doğrulama "
             "adımlarını ayır. "
             "Kaynakların gerçekliği doğrulanmadı. Ortak bir neden varsayma. "
             "Kişi, hedef veya olay uydurma.\n\n") +
         summary;
}

inline QString load(const QString &path) {
  QFile file(path);
  require(QFileInfo(path).isFile() && file.open(QIODevice::ReadOnly));
  const auto bytes = file.read(maxInput + 1);
  require(file.error() == QFileDevice::NoError && file.atEnd());
  return summarize(bytes);
}
} // namespace evidence
