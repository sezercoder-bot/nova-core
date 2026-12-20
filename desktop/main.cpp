#include "../modules.h"
#include "assistant.h"
#include "review.h"
#include "ui.h"
#include <QCheckBox>
#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QShortcut>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <iostream>
#include <memory>
#include <sqlite3.h>
#include <stdexcept>

class History {
  sqlite3 *db = nullptr;
  using Statement = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;
  void check(int code) {
    if (code != SQLITE_OK)
      throw std::runtime_error("Database unavailable");
  }
  Statement prepare(const char *sql) {
    sqlite3_stmt *raw = nullptr;
    check(sqlite3_prepare_v2(db, sql, -1, &raw, nullptr));
    return Statement(raw, sqlite3_finalize);
  }
  void bind(sqlite3_stmt *statement, int index, const QString &value) {
    auto bytes = value.toUtf8();
    check(sqlite3_bind_text(statement, index, bytes.constData(), bytes.size(),
                            SQLITE_TRANSIENT));
  }

public:
  explicit History(const QString &path) {
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
      throw std::runtime_error("Cannot create folder");
    try {
      check(sqlite3_open_v2(path.toUtf8().constData(), &db,
                            SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                            nullptr));
      check(
          sqlite3_exec(db,
                       "PRAGMA trusted_schema=OFF; CREATE TABLE IF NOT EXISTS "
                       "tasks (id INTEGER PRIMARY KEY,module TEXT,result TEXT)",
                       nullptr, nullptr, nullptr));
    } catch (...) {
      sqlite3_close(db);
      throw;
    }
  }
  ~History() { sqlite3_close(db); }
  History(const History &) = delete;
  History &operator=(const History &) = delete;
  void clear() {
    check(sqlite3_exec(db, "DELETE FROM tasks", nullptr, nullptr, nullptr));
  }
  void save(const QString &module, const QString &result) {
    auto statement = prepare("INSERT INTO tasks(module,result) VALUES (?,?)");
    bind(statement.get(), 1, module);
    bind(statement.get(), 2, result);
    if (sqlite3_step(statement.get()) != SQLITE_DONE)
      throw std::runtime_error("Save failed");
  }
  QList<QPair<QString, QString>> rows(QString query) {
    auto stmt = prepare("SELECT module,result FROM tasks WHERE "
                        "instr(result,?)>0 ORDER BY id DESC LIMIT 50");
    bind(stmt.get(), 1, query);
    QList<QPair<QString, QString>> data;
    int state;
    while ((state = sqlite3_step(stmt.get())) == SQLITE_ROW) {
      auto field = [&](int i) {
        return QString::fromUtf8(
            reinterpret_cast<const char *>(sqlite3_column_text(stmt.get(), i)),
            sqlite3_column_bytes(stmt.get(), i));
      };
      data.append(qMakePair(field(0), field(1)));
    }
    if (state != SQLITE_DONE)
      throw std::runtime_error("Read failed");
    return data;
  }
};

class Histogram : public QWidget {
public:
  Counts words;
  Histogram() { setMinimumHeight(165); }
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#181e28"));
    p.drawRoundedRect(rect(), 10, 10);
    p.setPen(QColor("#a7b7cb"));
    p.drawText(14, 25, "En sık geçen sözcükler");
    if (words.empty()) {
      p.drawText(14, 60, "Metin bekleniyor…");
      return;
    }
    int i = 0;
    for (const auto &entry : words) {
      int y = 38 + i * (height() - 44) / 5;
      p.setPen(QColor("#eef3f9"));
      p.drawText(14, y + 13,
                 p.fontMetrics().elidedText(QString::fromStdString(entry.first),
                                            Qt::ElideRight, width() / 3 - 16));
      p.drawText(width() - 49, y + 13,
                 QString::number(qulonglong(entry.second)));
      p.setPen(Qt::NoPen);
      p.setBrush(QColor(i ? "#79d4c0" : "#f1c77e"));
      int w =
          (width() - width() / 3 - 65) * entry.second / words.front().second;
      p.drawRoundedRect(width() / 3 + 2, y + 4, std::max(2, w), 9, 4, 4);
      ++i;
    }
  }
};

class Studio : public QWidget {
  Histogram histogram;
  QString path;
  QPlainTextEdit editor, output;
  QLineEdit query;
  QListWidget list;
  QCheckBox remember{"Sonuçları bu cihazda sakla"};
  QLabel *meter, *status;
  std::unique_ptr<History> history;
  QPushButton *copy, *save;
  const QString sample = "motor sensör motor hız sensör motor";
  void refresh() {
    list.clear();
    if (!history)
      return;
    try {
      for (auto entry : history->rows(query.text())) {
        auto item = new QListWidgetItem(
            entry.first + "\n" + entry.second.simplified().left(46), &list);
        item->setData(Qt::UserRole, entry.second);
      }
    } catch (const std::exception &) {
      status->setText("Geçmiş okunamadı.");
    }
  }
  void showResult(QString value) {
    output.setPlainText(value);
    copy->setEnabled(!value.isEmpty());
    save->setEnabled(!value.isEmpty());
  }
  void run(QString key) {
    const auto text = editor.toPlainText();
    const std::string bytes = text.toStdString();
    if (text.trimmed().isEmpty() || bytes.size() > nova::maxTextBytes) {
      showResult("");
      status->setText("1–16.384 bayt aralığında dolu bir metin girin.");
      return;
    }
    const auto *module = nova::find(key.toStdString());
    if (!module) {
      showResult("");
      status->setText("Bilinmeyen işlem.");
      return;
    }
    const auto value = QString::fromStdString(module->localized(bytes));
    if (value.isEmpty()) {
      showResult("");
      status->setText("Bu işlem için en az iki sözcük girin.");
      return;
    }
    showResult(value);
    if (!history) {
      status->setText("Özel oturum  ·  Geçmişe yazılmadı.");
      return;
    }
    try {
      history->save(key, value);
      refresh();
      status->setText("Sonuç yerel geçmişe kaydedildi.");
    } catch (const std::exception &) {
      status->setText("Sonuç hazır. Geçmişe kaydedilemedi.");
    }
  }

public:
  explicit Studio(QString dbPath) : path(std::move(dbPath)) {
    setWindowTitle("NOVA Core · Metin atölyesi");
    resize(1000, 645);
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(18);
    auto head = ui::header("NOVA", "Metin atölyesi · 1.6", "N");
    auto review = ui::button("Kanıt özeti");
    head->addWidget(review);
    connect(review, &QPushButton::clicked, this, [this] {
      const auto file = QFileDialog::getOpenFileName(this, "Kanıt veya vaka paketi aç", {}, "Kanıt (*.json *.zip)");
      if (file.isEmpty())
        return;
      try {
        reviewEvidence(evidence::load(file), this);
      } catch (const std::invalid_argument &) {
        status->setText("Kanıt okunamadı. JSON kimliklerini veya ZIP içeriklerini ve sağlama toplamlarını kontrol et.");
      }
    });
    auto assistant = ui::button("Yerel Ollama");
    head->addWidget(assistant);
    connect(assistant, &QPushButton::clicked, this, [this] {
      Assistant dialog(editor.toPlainText(), this);
      dialog.exec();
    });
    head->addWidget(&remember);
    root->addLayout(head);
    auto columns = new QHBoxLayout;
    columns->setSpacing(24);
    root->addLayout(columns, 1);
    auto work = new QVBoxLayout;
    work->setSpacing(12);
    columns->addLayout(work, 2);
    auto row = new QHBoxLayout;
    row->addWidget(ui::label("Metin", "font:bold 17px"));
    row->addStretch();
    meter = ui::label("", "color:#a8b2c3");
    row->addWidget(meter);
    auto demo = ui::button("Örnek");
    auto clear = ui::button("Temizle");
    row->addWidget(demo);
    row->addWidget(clear);
    work->addLayout(row);
    editor.setPlaceholderText("Metni buraya yapıştırın…");
    editor.setAccessibleName("Girdi");
    output.setReadOnly(true);
    output.setAccessibleName("Sonuç");
    output.setPlaceholderText("Bir işlem seçin.");
    work->addWidget(&editor, 3);
    auto actions = new QHBoxLayout;
    for (const auto &module : nova::modules) {
      const auto key = QString::fromLatin1(module.id);
      auto b = ui::button(QString::fromUtf8(module.title), key == "frequent");
      actions->addWidget(b);
      connect(b, &QPushButton::clicked, this, [this, key] { run(key); });
    }
    work->addLayout(actions);
    auto controls = new QHBoxLayout;
    controls->addWidget(ui::label("Sonuç", "font:bold 17px"));
    controls->addStretch();
    copy = ui::button("Kopyala");
    save = ui::button("TXT kaydet");
    controls->addWidget(copy);
    controls->addWidget(save);
    work->addLayout(controls);
    work->addWidget(&output, 2);
    auto side = new QVBoxLayout;
    side->setSpacing(12);
    columns->addLayout(side, 1);
    side->addWidget(&histogram);
    auto historyRow = new QHBoxLayout;
    historyRow->addWidget(ui::label("Yerel geçmiş", "font:bold 17px"));
    historyRow->addStretch();
    auto erase = ui::button("Tümünü sil");
    erase->setEnabled(false);
    historyRow->addWidget(erase);
    side->addLayout(historyRow);
    connect(&remember, &QCheckBox::toggled, erase, &QPushButton::setEnabled);
    connect(erase, &QPushButton::clicked, this, [this] {
      if (!history)
        return;
      QMessageBox confirm(QMessageBox::Warning, "Yerel geçmişi sil",
                          "Arama dışında kalanlar dahil tüm masaüstü kayıtları "
                          "silinecek. Bu işlem geri alınamaz.",
                          QMessageBox::NoButton, this);
      auto remove =
          confirm.addButton("Tümünü sil", QMessageBox::DestructiveRole);
      auto cancel = confirm.addButton("Vazgeç", QMessageBox::RejectRole);
      confirm.setDefaultButton(cancel);
      confirm.exec();
      if (confirm.clickedButton() != remove)
        return;
      try {
        history->clear();
        query.clear();
        list.clear();
        showResult("");
        status->setText("Yerel geçmiş silindi. Yeni sonuçlar kaydedilecek.");
      } catch (const std::exception &) {
        status->setText("Geçmiş silinemedi.");
      }
    });
    query.setPlaceholderText("Sonuçlarda ara…");
    query.setClearButtonEnabled(true);
    query.setEnabled(false);
    side->addWidget(&query);
    list.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    side->addWidget(&list, 1);
    auto help =
        ui::label("Kayıt isteğe bağlıdır. Etkinleştirince son 50 sonucu "
                  "görebilirsin. Kapatmak eski kayıtları silmez.",
                  "color:#a6b2c3");
    help->setWordWrap(true);
    side->addWidget(help);
    status = ui::label("", "color:#7fd9be");
    root->addWidget(status);
    connect(&editor, &QPlainTextEdit::textChanged, this, [this] {
      auto bytes = editor.toPlainText().toUtf8().size();
      histogram.words = bytes > 16384
                            ? Counts{}
                            : topWords(editor.toPlainText().toStdString());
      histogram.update();
      meter->setText(QString("%1 / 16.384 bayt").arg(bytes));
      showResult("");
      status->setText(bytes > 16384 ? "Metin sınırı aşıldı." : "İşlem seçin.");
    });
    connect(clear, &QPushButton::clicked, this, [this] {
      editor.clear();
      showResult("");
      editor.setFocus();
    });
    connect(demo, &QPushButton::clicked, this,
            [this] { editor.setPlainText(sample); });
    connect(copy, &QPushButton::clicked, this, [this] {
      QApplication::clipboard()->setText(output.toPlainText());
      status->setText("Sonuç panoya kopyalandı.");
    });
    connect(save, &QPushButton::clicked, this, [this] {
      auto file = QFileDialog::getSaveFileName(this, "Sonucu kaydet",
                                               "nova.txt", "Metin (*.txt)");
      if (!file.isEmpty())
        status->setText(QFileInfo(file).absoluteFilePath() !=
                                    QFileInfo(path).absoluteFilePath() &&
                                (!QFileInfo::exists(file) ||
                                 QFileInfo(file) != QFileInfo(path)) &&
                                ui::write(file, output.toPlainText().toUtf8())
                            ? "Dosya kaydedildi."
                            : "Başka bir dosya seçin.");
    });
    connect(&remember, &QCheckBox::toggled, this, [this](bool on) {
      if (on) {
        try {
          history = std::make_unique<History>(path);
        } catch (const std::exception &) {
          remember.setChecked(false);
          status->setText("Geçmiş açılamadı. Özel oturum sürüyor.");
          return;
        }
      } else {
        history.reset();
      }
      query.setEnabled(on);
      query.clear();
      refresh();
      status->setText(
          on ? "Kayıt açık  ·  İşlem sonuçları metnin tamamını içerebilir."
             : "Özel oturum  ·  Geçmiş kapalı.");
    });
    connect(&query, &QLineEdit::textChanged, this, [this] { refresh(); });
    connect(&list, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
              showResult(item->data(Qt::UserRole).toString());
              status->setText("Geçmişten seçilen sonuç.");
            });
    editor.setPlainText(sample);
    run("frequent");
  }
  bool test(QString screen) {
    QApplication::processEvents();
    if (histogram.words.size() != 3 || histogram.words.front().second != 3)
      return false;
    if (!output.toPlainText().contains("motor (3)") || QFileInfo::exists(path))
      return false;
    if (!screen.isEmpty() && !grab().save(screen))
      return false;
    editor.setPlainText("çay demle çay demle");
    run("bigrams");
    if (output.toPlainText() != "çay demle (2) | demle çay (1)" || QFileInfo::exists(path))
      return false;
    run("stats");
    if (!output.toPlainText().startsWith("4 sözcük, "))
      return false;
    remember.setChecked(true);
    editor.setPlainText("iki\n çay");
    run("compact");
    if (output.toPlainText() != "iki çay" || list.count() != 1)
      return false;
    query.setText("%");
    if (list.count() != 0)
      return false;
    query.setText("çay");
    if (list.count() != 1)
      return false;
    remember.setChecked(false);
    editor.setPlainText("secret");
    run("compact");
    if (list.count() != 0 || History(path).rows("").size() != 1)
      return false;
    remember.setChecked(true);
    history->clear();
    refresh();
    if (list.count() != 0 || !History(path).rows("").isEmpty())
      return false;
    remember.setChecked(false);
    editor.setPlainText(QString(8193, QChar(0x00e7)));
    run("stats");
    return output.toPlainText().isEmpty();
  }
};
int main(int argc, char **argv) {
  const bool checklist = argc > 1 && std::string_view(argv[1]) == "--checklist";
  const bool resume = checklist && argc == 5 && std::string_view(argv[3]) == "--progress";
  if (checklist && argc != 3 && !resume) {
    std::cerr << "Usage: nova-desktop --checklist FILE [--progress FILE]" << std::endl;
    return 2;
  }
  if (checklist || (argc == 3 && std::string_view(argv[1]) == "--review-file")) {
    try {
      const auto review = evidence::load(QString::fromLocal8Bit(argv[2]));
      QString result = review.summary;
      if (checklist) {
        const auto steps = evidence::checks(review);
        QSet<int> done;
        if (resume)
          done = evidence::loadProgress(QString::fromLocal8Bit(argv[4]),
                                        evidence::checklistKey(review, steps), steps.size());
        result = evidence::markdown(steps, done);
      }
      std::cout << result.toStdString() << std::endl;
      return 0;
    } catch (const std::invalid_argument &) {
      std::cerr << (resume ? "Invalid evidence or progress file" : "Invalid evidence file") << std::endl;
      return 1;
    }
  }
  if (argc == 4 && std::string_view(argv[1]) == "--compare-contexts") {
    try {
      const auto previous = evidence::load(QString::fromLocal8Bit(argv[2]));
      const auto current = evidence::load(QString::fromLocal8Bit(argv[3]));
      std::cout << evidence::compare(previous, current).toStdString() << std::endl;
      return 0;
    } catch (const std::invalid_argument &) {
      std::cerr << "Invalid evidence context" << std::endl;
      return 1;
    }
  }
  if (argc == 2 && std::string_view(argv[1]) == "--review-json") {
    try {
      QFile input;
      evidence::require(input.open(stdin, QIODevice::ReadOnly));
      std::cout << evidence::summarize(input.read(evidence::maxInput + 1)).summary.toStdString()
                << std::endl;
      return 0;
    } catch (const std::invalid_argument &) {
      std::cerr << "Invalid evidence context" << std::endl;
      return 1;
    }
  }
  QApplication app(argc, argv);
  app.setApplicationName("nova-core");
  app.setDesktopFileName("nova-desktop");
  ui::theme(app);
  app.setApplicationVersion("1.6.0");
  if (app.arguments().contains("--version")) {
    std::cout << "NOVA Core 1.6.0\n";
    return 0;
  }
  if (app.arguments().value(1) == "--test-package" && app.arguments().size() == 4) {
    try {
      const auto review = evidence::load(app.arguments().at(2));
      evidence::require(review.fromPackage && !app.arguments().at(3).isEmpty());
      reviewEvidence(review, nullptr, app.arguments().at(3));
      return 0;
    } catch (const std::invalid_argument &) {
      return 1;
    }
  }
  if (app.arguments().value(1) == "--review-stdin" ||
      app.arguments().value(1) == "--test-review") {
    try {
      QFile input;
      evidence::require(input.open(stdin, QIODevice::ReadOnly));
      const auto summary = evidence::summarize(input.read(evidence::maxInput + 1));
      const auto snapshot = app.arguments().value(1) == "--test-review"
                                ? app.arguments().value(2) : QString();
      if (app.arguments().value(1) == "--test-review" && snapshot.isEmpty())
        return 2;
      reviewEvidence(summary, nullptr, snapshot);
      return 0;
    } catch (const std::invalid_argument &) {
      std::cerr << "Invalid evidence context" << std::endl;
      return 1;
    }
  }
  if (app.arguments().value(1) == "--test-ollama-summary") {
    // Fixed synthetic input only. Normal evidence review never auto-sends.
    Assistant dialog(evidence::prompt("Örnek rapor · Olay 6"));
    dialog.show();
    return dialog.fixtureTest() ? 0 : 1;
  }
  if (app.arguments().value(1) == "--test-ollama") {
    Assistant dialog("örnek soru");
    dialog.show();
    return dialog.fixtureTest() ? 0 : 1;
  }
  if (app.arguments().value(1) == "--test") {
    QTemporaryDir tmp;
    if (!tmp.isValid())
      return 1;
    Studio w(tmp.filePath("test.sqlite"));
    w.show();
    return w.test(app.arguments().value(2)) ? 0 : 1;
  }
  Studio w(
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
      "/nova.sqlite");
  w.show();
  return app.exec();
}
