# NOVA Core

**[v1.6.0 · Debian 13 · Sürüm notları / Release notes](CHANGELOG.md)**

## İncelemeye devam et / Resume a checklist

**Kanıt özeti → Kontrol listesi** ekranında tamamladığın adımları işaretle ve **İlerlemeyi kaydet** ile ayrı bir `.nova-progress` dosyası oluştur. Yeniden başlattığında aynı JSON bağlamını veya eşdeğer vaka ZIP’ini açıp **Kaydı aç** düğmesini kullan. Otomatik kayıt yoktur. Dosyayı kapatmadan önce değişikliklerini kaydet.

Kayıt, listeye ait bir özet değeri ile tamamlanan adım numaralarını içerir. Dosyayı elle düzenleme. Başka kanıta veya değişmiş adımlara ait kayıt reddedilir. Aynı girdilerden oluşturulan eşdeğer listeler aynı kaydı kullanabilir.

Progress is stored separately from the original evidence. The reader checks the sorted set of evidence IDs and the exact generated checklist. Matching counts alone are insufficient. Loading a file from a different review leaves the current marks intact. The file is unsigned and cannot establish who completed the steps.

```sh
nova-desktop --checklist context.json --progress inceleme.nova-progress
nova-desktop --checklist tulpar-vaka.zip --progress inceleme.nova-progress > review.md
```

## Kontrol listesi / Review checklist

**Kanıt özeti** ile JSON veya vaka ZIP dosyasını aç. **Kontrol listesi** sekmesinde tamamladığın adımları işaretle. **Markdown kopyala** ile güncel listeyi panoya al. Kaydetmediğin işaretler pencere kapanınca kaybolur.

Liste çevrimdışı oluşturulur. Birden fazla analiz varsa eşleşen analizlerin sayısı gösterilir. Adımlar bir olayın gerçekleştiğini kanıtlamaz. Eşleşme yoksa veri kapsamını kontrol et.

The same reader validates the input before generating a list in the desktop or terminal. Rules use fixed labels and deduplicated reports. They never sum counts across overlapping analyses. The optional model prompt includes only the active tab. Checkmarks copied to the clipboard may remain there after closing the app.

```sh
nova-desktop --checklist context.json
nova-desktop --checklist tulpar-vaka.zip > review.md
```

## Vaka inceleme / Case review

**Kanıt özeti** ekranında JSON bağlamını veya vaka ZIP dosyasını aç. **Öncekiyle kıyasla** her iki biçimi de kabul eder. ZIP içindeki PDF görüntülenmez. Dosyalar diske çıkarılmaz. İsteğe bağlı model istemine yalnızca açık olan sekmenin metni girer.

The native reader accepts Store or Deflate case archives up to 7 MiB with exactly four members. It checks the three payload hashes against `SHA256SUMS`, cross-checks tool names, sources and findings between `workspace.json` and `context.json`, then checks the evidence IDs. Each JSON is limited to 1 MiB and `report.pdf` to 4 MiB. This detects inconsistencies. It does not establish authorship or verify the PDF's meaning. Raw JSON review still works.

```sh
nova-desktop --review-file case.zip
nova-desktop --compare-contexts previous.json case.zip
```

Builds on Debian 13 need `libzip-dev`. APT installs the runtime dependency with the desktop package.

**Yerel Ollama** penceresinden model seç, metni kontrol et ve gönder. Open the optional Ollama dialog to choose a model and send a prompt.

[MIT License](LICENSE) · Türkçe / English

## Masaüstü / Qt 6 desktop

Çok satırlı metin girerek en sık geçen beş sözcüğü canlı grafikte izle. İstatistikleri çıkar, boşlukları düzenle, sonucu kopyala veya TXT olarak kaydet. Sınır UTF-8 olarak 16 KiB. İşlemler yerel C++ işlevleriyle yürütülür ve dil modeli gerektirmez.

The Turkish desktop shares the C++ modules with the CLI. History starts off. If enabled, SQLite stores results, which can include your entire compacted text. The list shows the 50 newest matches. Disabling history keeps existing records. **Tümünü sil** asks for confirmation before deleting all desktop records, including those outside the filter. The editor, clipboard and exported files remain separate.

Masaüstü geçmişi varsayılan olarak kapalıdır. Açarsan sonuçlar genellikle `~/.local/share/nova-core/nova.sqlite` dosyasında tutulur. Komut satırının veritabanı ayrıdır.

### Debian 13 · Derleme ve kurulum / Build and install

~~~sh
sudo apt install build-essential pkg-config qt6-base-dev python3 libsqlite3-dev libzip-dev
make
make test
build/nova-desktop
~~~

Menü kısayoluyla kurmak istersen aşağıdaki komutları depo kökünde çalıştır. / Optional native package with an application menu entry, built from the repository root.

~~~sh
make deb
sudo apt install ./dist/nova-desktop_1.6.0_$(dpkg --print-architecture).deb
~~~

## Komut satırı / CLI

C++17 görev çekirdeği ve Python 3.10+ istemcisi. Dört deterministik metin modülüyle istek yönlendirmeyi ve kalıcı görev geçmişini örnekler.

A local task runner for experimenting with a future assistant architecture. The Python client sends a module name, tab and one line to a fixed C++ handler registry. The response starts with OK or ERR. This version uses deterministic functions.

```sh
g++ -std=c++17 -O2 kernel.cpp -o kernel
./kernel --modules
python3 nova.py bigrams "motor hız motor hız" --private
python3 nova.py stats "Merhaba dünya"
python3 nova.py compact "one    two   three"
python3 nova.py history
```

`stats` counts words and bytes. `compact` collapses whitespace. Successful results including compacted text are kept in `nova.sqlite` in the current directory. Use `--db PATH` for a separate session. History displays the newest ten tasks.

Yeni modülü `modules.h` içindeki `nova::modules` tablosuna ekle. Komut satırı seçenekleri derlenmiş çekirdekten okunur. Masaüstünde **Sözcük çiftleri** art arda gelen ikilileri sayar. Örnekte `motor hız` iki kez geçer.

The GUI and kernel use one module table. The Python client discovers it with `--modules`. The `bigrams` command ranks overlapping whitespace-separated pairs, with bytewise tie breaking. Rebuild both binaries after changing the table. The helper excludes ambiguous local and remote tags and accepts up to 512 model entries.

## Testler / Tests

Önce çekirdeği derle. / Compile the kernel first.

```sh
python3 -m unittest -v
```

## Metin sıklığı ve geçmiş / Frequency and history

~~~sh
python3 nova.py frequent "motor sensör motor hız sensör motor"
python3 nova.py history --find motor --limit 5
python3 nova.py compact "local    draft" --private
~~~

Sıklık modülü boşluklarla ayrılmış sözcükleri sayar. Özel mod NOVA geçmişine yazmaz. Komut satırı girdileri kabuk geçmişinde kalabilir.

The C++ module returns the top five exact tokens. Ties use byte order. Punctuation and case are preserved. History searches literal result text with a limit of 1–100. Private mode skips SQLite entirely. Shell history and process arguments can still contain your text.

## İsteğe bağlı Ollama / Ask from stdin

~~~sh
python3 ask.py --list
echo 'Bir C++ vektörünü iki cümleyle açıkla.' | python3 ask.py --model qwen2.5-coder:7b --tokens 128
python3 -m unittest test_ask
~~~

Listede görünen kurulu etiketi kullan. Bu komut yalnızca standart girdiyi okur, yanıtı terminale yazar ve NOVA geçmişine kaydetmez. Masaüstü uygulaması bağımsız çalışır.

The optional CLI calls 127.0.0.1:11434 directly with no redirects. It filters tags marked remote or cloud, never pulls models and never runs output. Verify your own Ollama runtime and model before entering sensitive data. The 120-second socket timeout applies per operation. Tests simulate the service.

## Kanıt özeti / Evidence review

**Kanıt özeti** ile sürüm 1 biçimindeki ayıklanmış bağlam dosyasını aç. Ham olay kayıtları bu ekran için uygun değildir. Kimlikler ve alanlar doğrulanır. Özet geçmişe yazılmaz. **Yerel modelle incele** düğmesi düzenlenebilir bir istem açar. Modeli kontrol edip **Gönder** düğmesine basana kadar istem aktarılmaz.

~~~sh
build/nova-desktop --review-json < context.json
build/nova-desktop --review-stdin < context.json
~~~

The first command prints a Turkish summary without loading the GUI or a model. The second opens the review window. Both accept a UTF-8 JSON object with `schema_version` 1, `tool` set to `ai-context`, `trust` set to `untrusted_evidence`, and 1–100 reports up to 1 MiB in total. Each report carries a SHA-256 evidence ID over compact sorted JSON without the ID. Field order within each findings array matters. The reader accepts only known schemas, fixed labels, supported statuses and bounded counters. See `test_evidence.py` for a synthetic example. A valid hash cannot prove the data is authentic. The optional prompt includes text from the active tab only and is limited to 16 KiB.

## Kanıt karşılaştırma / Evidence comparison

**Kanıt özeti** ile güncel TULPAR bağlamını aç. **Öncekiyle kıyasla** ile eski bağlamı seç. **Farklar** sekmesi eklenen ve kaybolan analizleri, kaynak özeti değişimlerini ve sayaç farklarını gösterir. Yerel model için yalnızca açık sekmedeki metin hazırlanır.

Use two exported `ai-context` files in chronological order. Both inputs pass the same structure and digest checks. Identical records count once. Changed groups with multiple possible matches are marked ambiguous. Compare inputs from equivalent sources and time windows. The CLI needs no model.

```sh
nova-desktop --compare-contexts previous.json current.json
```
