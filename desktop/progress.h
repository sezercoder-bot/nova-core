#pragma once
#include "checklist.h"
#include <QSaveFile>
#include <algorithm>

namespace evidence {
// Bind completion to the same set of unique reports and the exact rules
// displayed. A JSON context and its corresponding ZIP share one key.
inline QString checklistKey(const Review &review, const QStringList &steps) {
  QStringList ids;
  for (const auto &group : review.records)
    ids.append(group.keys());
  ids.sort();
  const auto body = ids.join('\n') + "\n\n" + markdown(steps);
  return QString::fromLatin1(QCryptographicHash::hash(body.toUtf8(), QCryptographicHash::Sha256).toHex());
}

inline QByteArray progressBytes(const QString &key, const QSet<int> &done) {
  QJsonArray numbers;
  auto rows = done.values();
  std::sort(rows.begin(), rows.end());
  for (const int row : rows)
    numbers.append(row + 1);
  const QJsonObject obj{{"schema_version", 1}, {"checklist_id", key}, {"done", numbers}};
  return QJsonDocument(obj).toJson(QJsonDocument::Compact) + '\n';
}

inline bool saveProgress(const QString &path, const QString &key, const QSet<int> &done) {
  if (!path.endsWith(".nova-progress") || QFileInfo(path).isSymLink())
    return false;
  const auto data = progressBytes(key, done);
  QSaveFile output(path);
  return output.open(QIODevice::WriteOnly) && output.write(data) == data.size() && output.commit();
}

inline QSet<int> loadProgress(const QString &path, const QString &key, int count) {
  constexpr int maxBytes = 4096;
  QFile file(path);
  require(QFileInfo(path).isFile() && file.open(QIODevice::ReadOnly));
  const auto data = file.read(maxBytes + 1);
  require(data.size() <= maxBytes && file.atEnd() && file.error() == QFileDevice::NoError);
  const auto obj = QJsonDocument::fromJson(data).object();
  require(obj.size() == 3 && obj.value("schema_version").toInt() == 1 &&
          obj.value("checklist_id") == key && obj.value("done").isArray());
  QSet<int> result;
  for (const auto &value : obj.value("done").toArray()) {
    const int number = value.toInt();
    require(number >= 1 && number <= count && !result.contains(number - 1));
    result.insert(number - 1);
  }
  // This is an application-generated file. Reject duplicate keys and
  // ambiguous encodings instead of silently restoring partial progress.
  require(data == progressBytes(key, result));
  return result;
}
} // namespace evidence
