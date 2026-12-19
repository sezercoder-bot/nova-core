#pragma once
#include <QByteArray>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <memory>
#include <stdexcept>
#include <zip.h>

namespace evidence::package {
constexpr qsizetype mib = 1024 * 1024;
constexpr qsizetype maxArchive = 7 * mib;
inline void check(bool condition) {
  if (!condition)
    throw std::invalid_argument("Invalid case package");
}

// Read by fixed name, never extract or render. Ask for one extra byte to
// check end of stream and enforce the declared length on bounded buffers.
inline QByteArray member(zip_t *archive, const char *name, qsizetype limit) {
  zip_stat_t stat;
  zip_stat_init(&stat);
  constexpr auto fields = ZIP_STAT_SIZE | ZIP_STAT_INDEX |
                          ZIP_STAT_ENCRYPTION_METHOD | ZIP_STAT_COMP_METHOD;
  check(zip_stat(archive, name, 0, &stat) == 0 && (stat.valid & fields) == fields &&
        stat.encryption_method == ZIP_EM_NONE &&
        (stat.comp_method == ZIP_CM_STORE || stat.comp_method == ZIP_CM_DEFLATE) &&
        stat.size > 0 && stat.size <= static_cast<zip_uint64_t>(limit));
  std::unique_ptr<zip_file_t, decltype(&zip_fclose)> file(
      zip_fopen_index(archive, stat.index, 0), zip_fclose);
  check(bool(file));
  QByteArray bytes(static_cast<qsizetype>(stat.size), Qt::Uninitialized);
  qsizetype used = 0;
  while (used < bytes.size()) {
    const auto n = zip_fread(file.get(), bytes.data() + used, bytes.size() - used);
    check(n > 0);
    used += n;
  }
  char extra;
  check(zip_fread(file.get(), &extra, 1) == 0 && zip_fclose(file.release()) == 0);
  return bytes;
}

inline QByteArray context(const QByteArray &bytes) {
  check(bytes.size() <= maxArchive);
  auto *source = zip_source_buffer_create(bytes.constData(), bytes.size(), 0, nullptr);
  check(source);
  std::unique_ptr<zip_t, decltype(&zip_discard)> archive(
      zip_open_from_source(source, ZIP_RDONLY | ZIP_CHECKCONS, nullptr), zip_discard);
  if (!archive) {
    zip_source_free(source);
    throw std::invalid_argument("Invalid case package");
  }
  check(zip_get_num_entries(archive.get(), 0) == 4);
  QByteArray manifest;
  auto read = [&](const char *name, qsizetype limit) {
    const auto data = member(archive.get(), name, limit);
    manifest += QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex()
                + "  " + name + "\n";
    return data;
  };
  const auto ctx = read("context.json", mib);
  const auto workspace = read("workspace.json", mib);
  const auto pdf = read("report.pdf", 4 * mib);
  check(pdf.startsWith("%PDF-") && manifest == member(archive.get(), "SHA256SUMS", 512));

  // Bind exactly the fields consumed by the reviewer. Other workspace
  // metadata (including the timeline) never reaches the summary or prompt.
  const auto root = QJsonDocument::fromJson(workspace).object();
  check(root.value("tool") == "workspace-report" && root.value("schema_version").toInt() == 1);
  const auto reports = root.value("reports").toArray();
  const auto items = QJsonDocument::fromJson(ctx).object().value("reports").toArray();
  check(!reports.isEmpty() && reports.size() <= 100 && reports.size() == items.size());
  for (qsizetype i = 0; i < reports.size(); ++i) {
    auto report = reports.at(i).toObject();
    const auto item = items.at(i).toObject();
    for (auto key : {"tool", "source", "findings"})
      check(report.value(key) == item.value(key));
  }
  return ctx;
}
} // namespace evidence::package
