#pragma once
#include <QClipboard>
#include "ui.h"
#include <QComboBox>
#include <QDialog>
#include <QPlainTextEdit>
#include <QProcess>
#include <QTimer>

// Keep prompts and answers separate from the persistent analysis history.
class Assistant final : public QDialog {
  QProcess client;
  QTimer timeout;
  QComboBox models;
  QPlainTextEdit prompt, reply;
  QLabel *status;
  QPushButton *scan, *send, *cancel, *copy;
  enum State { Idle, Listing, Generating, Cancelled, Expired };
  State state = Idle;

  void updateButtons() {
    bool ready = state == Idle;
    scan->setEnabled(ready);
    models.setEnabled(ready);
    prompt.setReadOnly(!ready);
    send->setEnabled(ready && models.count() > 0);
    cancel->setEnabled(!ready);
    copy->setEnabled(ready && !reply.toPlainText().isEmpty());
  }

  void finish() {
    if (state == Idle)
      return;
    timeout.stop();
    auto task = state;
    state = Idle;
    const QString text =
        QString::fromUtf8(client.readAllStandardOutput()).trimmed();
    client.readAllStandardError();
    if (task == Cancelled || task == Expired)
      status->setText(task == Cancelled ? "İstek iptal edildi."
                                        : "Zaman sınırı aşıldı.");
    else if (client.exitStatus() != QProcess::NormalExit)
      status->setText("Yerel istemci beklenmedik şekilde kapandı.");
    else if (client.exitCode() == 3) {
      models.clear();
      status->setText("Seçili model artık kullanılamıyor. Listeyi yenile.");
    } else if (client.exitCode() == 4)
      status->setText("Yerel istek zaman aşımına uğradı.");
    else if (client.exitCode() == 5)
      status->setText("Ollama hizmetine ulaşılamadı. Yerel hizmeti kontrol et.");
    else if (client.exitCode() == 6)
      status->setText("İstek veya yerel yanıt geçersiz. Metni ve modeli kontrol et.");
    else if (client.exitCode() != 0)
      status->setText("Yerel istemci çalıştırılamadı.");
    else if (task == Listing) {
      models.addItems(text.split('\n', Qt::SkipEmptyParts));
      if (models.count()) models.setCurrentIndex(0);
      status->setText(models.count() ? "Model seç ve metnini kontrol et."
                                     : "Yerel model bulunamadı.");
    } else {
      reply.setPlainText(text);
      status->setText(text.isEmpty() ? "Yanıt boş."
                                     : "Yanıt hazır · Geçmişe kaydedilmedi.");
    }
    updateButtons();
  }

  void start(State task) {
    if (state != Idle)
      return;
    QStringList args{"-I", "-X", "utf8",
                     QCoreApplication::applicationDirPath() + "/ask.py"};
    if (task == Listing) {
      models.clear();
      args << "--list";
    } else {
      const auto input = prompt.toPlainText();
      if (models.currentText().isEmpty() || input.trimmed().isEmpty() ||
          input.toUtf8().size() > 16384) {
        status->setText("Bir model seç ve 16 KiB sınırında metin gir.");
        return;
      }
      args << "--model" << models.currentText() << "--tokens" << "512";
      reply.clear();
    }
    state = task;
    updateButtons();
    status->setText(task == Listing ? "Modeller aranıyor…"
                                    : "Yanıt bekleniyor…");
    timeout.start(task == Listing ? 10000 : 125000);
    client.start("/usr/bin/python3", args);
  }

public:
  explicit Assistant(const QString &input, QWidget *parent = nullptr)
      : QDialog(parent) {
    setWindowTitle("NOVA · Yerel Ollama");
    resize(720, 570);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);
    layout->addLayout(ui::header("NOVA", "Yerel Ollama", "N"));
    auto line = new QHBoxLayout;
    scan = ui::button("Modelleri bul");
    models.setPlaceholderText("Kurulu model");
    models.setAccessibleName("Model seç");
    line->addWidget(scan);
    line->addWidget(&models, 1);
    layout->addLayout(line);
    auto note =
        ui::label("Metin yalnızca Gönder ile 127.0.0.1:11434 adresindeki "
                  "Ollama hizmetine iletilir. Modelin yerel çalıştığını "
                  "kontrol et. NOVA sohbeti saklamaz.");
    note->setWordWrap(true);
    layout->addWidget(note);
    prompt.setAccessibleName("İstem");
    prompt.setPlainText(input);
    layout->addWidget(&prompt);
    auto actions = new QHBoxLayout;
    send = ui::button("Gönder", true);
    cancel = ui::button("İptal");
    copy = ui::button("Yanıtı kopyala");
    actions->addWidget(send);
    actions->addWidget(cancel);
    actions->addStretch();
    actions->addWidget(copy);
    for (auto b : {send, cancel, scan, copy})
      b->setAutoDefault(false);
    layout->addLayout(actions);
    reply.setReadOnly(true);
    reply.setAccessibleName("Yanıt");
    reply.setPlaceholderText("Modelin yanıtı burada görünür.");
    layout->addWidget(&reply);
    status = ui::label("Başlamak için modelleri bul.", "color:#7fd9be");
    layout->addWidget(status);
    timeout.setSingleShot(true);
    connect(scan, &QPushButton::clicked, this, [this] { start(Listing); });
    connect(send, &QPushButton::clicked, this, [this] { start(Generating); });
    connect(copy, &QPushButton::clicked, this, [this] {
      QApplication::clipboard()->setText(reply.toPlainText());
    });
    connect(cancel, &QPushButton::clicked, this, [this] {
      state = Cancelled;
      client.kill();
    });
    connect(&timeout, &QTimer::timeout, this, [this] {
      state = Expired;
      client.kill();
    });
    connect(&client, &QProcess::started, this, [this] {
      if (state == Generating)
        client.write(prompt.toPlainText().toUtf8());
      client.closeWriteChannel();
    });
    connect(&client, &QProcess::finished, this, [this] { finish(); });
    connect(&client, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
              if (error == QProcess::FailedToStart) {
                timeout.stop();
                state = Idle;
                updateButtons();
                status->setText("Python başlatılamadı.");
              }
            });
    updateButtons();
  }
  ~Assistant() override {
    client.disconnect(this);
    if (client.state() != QProcess::NotRunning) {
      client.kill();
      client.waitForFinished(1000);
    }
  }

  bool fixtureTest() {
    if (send->isEnabled())
      return false;
    scan->click();
    if (!client.waitForFinished(5000) || models.currentText() != "fixture:1")
      return false;
    send->click();
    return client.waitForFinished(5000) &&
           reply.toPlainText() == "örnek yanıt" && copy->isEnabled();
  }
};
