#pragma once
#include "assistant.h"
#include "evidence.h"
#include "ui.h"

inline void reviewEvidence(const QString &summary, QWidget *owner = nullptr,
                           const QString &snapshot = {}) {
  QDialog dialog(owner);
  dialog.setWindowTitle("NOVA · Kanıt özeti");
  dialog.resize(825, 620);
  auto layout = new QVBoxLayout(&dialog);
  layout->setContentsMargins(24, 22, 24, 22);
  layout->setSpacing(14);
  layout->addLayout(ui::header("NOVA", "Kanıt özeti", "N"));
  auto note = ui::label(
      "Kayıt özetleri eşleşti. Kaynakların gerçekliği doğrulanmadı. "
      "Aynı analiz yalnızca bir kez gösterilir. Bu ekran geçmişe yazılmaz.",
      "color:#a9bbd4");
  note->setWordWrap(true);
  layout->addWidget(note);
  auto output = new QPlainTextEdit;
  output->setReadOnly(true);
  output->setPlainText(summary);
  output->setAccessibleName("Kanıt sayaçları");
  layout->addWidget(output);
  auto buttons = new QHBoxLayout;
  auto ask = ui::button("Yerel modelle incele", true);
  auto close = ui::button("Kapat");
  const auto prompt = evidence::prompt(summary);
  ask->setEnabled(prompt.toUtf8().size() <= 16384);
  auto hint = ui::label(ask->isEnabled()
                            ? "İstemi görüp onaylayana kadar veri gönderilmez."
                            : "Özet çok uzun. Daha az rapor seç.",
                        "color:#94dacf");
  hint->setWordWrap(true);
  buttons->addWidget(hint, 1);
  buttons->addWidget(ask);
  buttons->addWidget(close);
  layout->addLayout(buttons);
  QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
  QObject::connect(ask, &QPushButton::clicked, &dialog, [&] {
    Assistant assistant(prompt, &dialog);
    assistant.exec();
  });
  if (!snapshot.isEmpty()) {
    dialog.show();
    QApplication::processEvents();
    evidence::require(dialog.grab().save(snapshot));
    return;
  }
  dialog.exec();
}
