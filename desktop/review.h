#pragma once
#include "assistant.h"
#include "checklist.h"
#include <QClipboard>
#include <QListWidget>
#include <QSignalBlocker>
#include "ui.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QTabWidget>

inline void reviewEvidence(const evidence::Review &review,
                           QWidget *owner = nullptr,
                           const QString &snapshot = {}) {
  QDialog dialog(owner);
  dialog.setWindowTitle("NOVA · Kanıt özeti");
  dialog.resize(825, 620);
  auto layout = new QVBoxLayout(&dialog);
  layout->setContentsMargins(24, 22, 24, 22);
  layout->setSpacing(14);
  layout->addLayout(ui::header("NOVA", "Kanıt özeti", "N"));
  if (review.fromPackage)
    layout->addWidget(ui::label("✓  Vaka paketi    ·    3 dosya eşleşti    ·    PDF açılmadı",
                                "background:#19332f;color:#89e1c5;padding:10px;border-radius:6px"));
  auto note = ui::label(
      "Kayıt özetleri eşleşti. Kaynakların gerçekliği doğrulanmadı. "
      "Aynı analiz yalnızca bir kez gösterilir. Bu ekran geçmişe yazılmaz.",
      "color:#a9bbd4");
  note->setWordWrap(true);
  layout->addWidget(note);
  auto output = new QPlainTextEdit;
  output->setReadOnly(true);
  output->setPlainText(review.summary);
  output->setAccessibleName("Kanıt sayaçları");
  auto tabs = new QTabWidget;
  tabs->setStyleSheet(
      "QTabBar::tab{background:#202632;color:#afbbc9;padding:9px 18px} "
      "QTabBar::tab:selected{color:#f1c77e;border-bottom:2px solid #f1c77e} "
      "QTabWidget::pane{border:0}");
  tabs->addTab(output, "Özet");
  auto delta = new QPlainTextEdit;
  delta->setReadOnly(true);
  delta->setAccessibleName("Önceki bağlamla farklar");
  tabs->addTab(delta, "Farklar");
  tabs->setTabEnabled(1, false);
  auto pane = new QWidget;
  auto checksLayout = new QVBoxLayout(pane);
  checksLayout->setContentsMargins(0, 10, 0, 0);
  auto tools = new QHBoxLayout;
  auto progress = ui::label("", "color:#94dacf");
  auto copy = ui::button("Markdown kopyala");
  tools->addWidget(progress, 1);
  tools->addWidget(copy);
  checksLayout->addLayout(tools);
  const auto steps = evidence::checks(review);
  auto list = new QListWidget;
  list->setAccessibleName("İnceleme adımları");
  list->setStyleSheet("QListWidget::indicator{width:16px;height:16px}"
                     "QListWidget::indicator:unchecked{border:1px solid #8796ac;"
                     "border-radius:4px;background:#171c25}");
  list->setWordWrap(true);
  list->setTextElideMode(Qt::ElideNone);
  list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  for (const auto &step : steps) {
    auto item = new QListWidgetItem(step, list);
    item->setCheckState(Qt::Unchecked);
  }
  checksLayout->addWidget(list);
  tabs->addTab(pane, "Kontrol listesi");
  QSet<int> done;
  auto refresh = [&] {
    done.clear();
    for (int i = 0; i < list->count(); ++i)
      if (list->item(i)->checkState() == Qt::Checked)
        done.insert(i);
    progress->setText(QString("%1 / %2 tamamlandı  ·  İşaretler bu oturumda kalır.")
                      .arg(done.size()).arg(list->count()));
    copy->setText("Markdown kopyala");
  };
  refresh();
  QObject::connect(list, &QListWidget::itemChanged, &dialog, [&](QListWidgetItem *item) {
    const QSignalBlocker blocker(list);
    item->setForeground(QColor(item->checkState() == Qt::Checked ? "#94dacf" : "#e6ebf3"));
    refresh();
  });
  QObject::connect(copy, &QPushButton::clicked, &dialog, [&] {
    QApplication::clipboard()->setText(evidence::markdown(steps, done));
    copy->setText("Kopyalandı");
  });
  layout->addWidget(tabs, 1);
  auto compare = ui::button("Öncekiyle kıyasla");
  auto buttons = new QHBoxLayout;
  auto ask = ui::button("Yerel modelle incele", true);
  auto close = ui::button("Kapat");
  const auto prompt = evidence::prompt(review.summary);
  ask->setEnabled(prompt.toUtf8().size() <= 16384);
  auto hint = ui::label(ask->isEnabled()
                            ? "İstemi görüp onaylayana kadar veri gönderilmez."
                            : "Özet çok uzun. Daha az rapor seç.",
                        "color:#94dacf");
  hint->setWordWrap(true);
  buttons->addWidget(hint, 1);
  buttons->addWidget(compare);
  buttons->addWidget(ask);
  buttons->addWidget(close);
  layout->addLayout(buttons);
  auto selectedPrompt = [&] {
    if (tabs->currentWidget() == pane)
      return evidence::prompt(evidence::markdown(steps, done));
    return evidence::prompt(tabs->currentIndex() == 0 ? review.summary
                                                      : delta->toPlainText());
  };
  QObject::connect(tabs, &QTabWidget::currentChanged, &dialog, [&] {
    ask->setEnabled(selectedPrompt().toUtf8().size() <= 16384);
    hint->setText(ask->isEnabled()
                      ? "Yalnızca açık sekmenin metni isteme eklenir."
                      : "Metin çok uzun. Daha az kayıt seç.");
  });
  QObject::connect(compare, &QPushButton::clicked, &dialog, [&] {
    const auto path = QFileDialog::getOpenFileName(
        &dialog, "Önceki kanıt veya vaka paketi", {}, "Kanıt (*.json *.zip)");
    if (path.isEmpty())
      return;
    tabs->setCurrentIndex(0);
    delta->clear();
    tabs->setTabEnabled(1, false);
    try {
      delta->setPlainText(evidence::compare(evidence::load(path), review));
      tabs->setTabEnabled(1, true);
      tabs->setCurrentIndex(1);
    } catch (const std::invalid_argument &) {
      QMessageBox::warning(
          &dialog, "Karşılaştırma",
          "Önceki bağlam doğrulanamadı. Güncel özet korunuyor.");
    }
  });
  QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
  QObject::connect(ask, &QPushButton::clicked, &dialog, [&] {
    Assistant assistant(selectedPrompt(), &dialog);
    assistant.exec();
  });
  if (!snapshot.isEmpty()) {
    dialog.show();
    QApplication::processEvents();
    evidence::require(dialog.grab().save(snapshot));
    tabs->setCurrentWidget(pane);
    list->item(0)->setCheckState(Qt::Checked);
    QApplication::processEvents();
    evidence::require(done.size() == 1 && selectedPrompt().contains("- [x] "));
    list->item(0)->setCheckState(Qt::Unchecked);
    evidence::require(done.isEmpty() && !selectedPrompt().contains("- [x] "));
    list->item(0)->setCheckState(Qt::Checked);
    QApplication::processEvents();
    const auto path = qEnvironmentVariable("NOVA_CHECKLIST_SCREENSHOT");
    if (!path.isEmpty())
      evidence::require(dialog.grab().save(path));
    return;
  }
  dialog.exec();
}
