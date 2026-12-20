# NOVA Core 1.6.0 · 2026-12-20

**Kanıt özeti → Kontrol listesi** ekranında tamamladığın adımları işaretle ve **İlerlemeyi kaydet** ile ayrı bir `.nova-progress` dosyası oluştur. Yeniden başlattığında aynı JSON bağlamını veya eşdeğer vaka ZIP’ini açıp **Kaydı aç** düğmesini kullan. Otomatik kayıt yoktur. Dosyayı kapatmadan önce değişikliklerini kaydet.

Kayıt, listeye ait bir özet değeri ile tamamlanan adım numaralarını içerir. Dosyayı elle düzenleme. Başka kanıta veya değişmiş adımlara ait kayıt reddedilir. Aynı girdilerden oluşturulan eşdeğer listeler aynı kaydı kullanabilir.

Progress is stored separately from the original evidence. The reader checks the sorted set of evidence IDs and the exact generated checklist. Matching counts alone are insufficient. Loading a file from a different review leaves the current marks intact. The file is unsigned and cannot establish who completed the steps.

```sh
nova-desktop --checklist context.json --progress inceleme.nova-progress
nova-desktop --checklist tulpar-vaka.zip --progress inceleme.nova-progress > review.md
```

# NOVA Core 1.5.0 · 2026-12-20

**Kanıt özeti** ile JSON veya vaka ZIP dosyasını aç. **Kontrol listesi** sekmesinde tamamladığın adımları işaretle. **Markdown kopyala** ile güncel listeyi panoya al. İşaretler yalnızca pencere açıkken korunur.

Liste çevrimdışı oluşturulur. Birden fazla analiz varsa eşleşen analizlerin sayısı gösterilir. Adımlar bir olayın gerçekleştiğini kanıtlamaz. Eşleşme yoksa veri kapsamını kontrol et.

The same reader validates the input before generating a list in the desktop or terminal. Rules use fixed labels and deduplicated reports. They never sum counts across overlapping analyses. The optional model prompt includes only the active tab. Checkmarks copied to the clipboard may remain there after closing the app.

```sh
nova-desktop --checklist context.json
nova-desktop --checklist tulpar-vaka.zip > review.md
```

# NOVA Core 1.4.0 · 2026-12-19

**Kanıt özeti** ekranında JSON bağlamını veya vaka ZIP dosyasını aç. **Öncekiyle kıyasla** her iki biçimi de kabul eder. ZIP içindeki PDF görüntülenmez. Dosyalar diske çıkarılmaz. Yalnızca ayıklanmış özet veya açık farklar sekmesi isteğe bağlı model istemine girer.

The native reader accepts Store or Deflate case archives up to 7 MiB with exactly four members. It checks the three payload hashes against `SHA256SUMS`, cross-checks tool names, sources and findings between `workspace.json` and `context.json`, then checks the evidence IDs. Each JSON is limited to 1 MiB and `report.pdf` to 4 MiB. This detects inconsistencies. It does not establish authorship or verify the PDF's meaning. Raw JSON review still works.

```sh
nova-desktop --review-file case.zip
nova-desktop --compare-contexts previous.json case.zip
```

Builds on Debian 13 need `libzip-dev`. APT installs the runtime dependency with the desktop package.

# NOVA Core 1.3.0 · 2026-12-14

**Kanıt özeti** ile güncel TULPAR bağlamını aç. **Öncekiyle kıyasla** ile eski bağlamı seç. **Farklar** sekmesi eklenen ve kaybolan analizleri, kaynak özeti değişimlerini ve sayaç farklarını gösterir. Yerel model için yalnızca açık sekmedeki metin hazırlanır.

Use two exported `ai-context` files in chronological order. Both inputs pass the same structure and digest checks. Identical records count once. Changed groups with multiple possible matches are marked ambiguous. Compare inputs from equivalent sources and time windows. The CLI needs no model.

```sh
nova-desktop --compare-contexts previous.json current.json
```

# NOVA Core 1.2.0 · 2026-12-14

**Kanıt özeti** ile ayıklanmış JSON kayıtlarını aç. Uygulama sabit alanları ve kayıt kimliklerini denetler, tekrarlanan kayıtları tek kez gösterir. Bu pencere metin geçmişine yazmaz. İstersen **Yerel modelle incele** ile istemi gözden geçirip kendin gönderebilirsin.

The C++ reader accepts bounded version 1 evidence contexts. The summary includes fixed labels and counters. Integrity checks cannot establish authorship. Use `make test deb` and run `python3 desktop/test_ollama.py` with port 11434 free to exercise both synthetic request types.

# NOVA Core 1.1.0 · 2026-12-14

**Sözcük çiftleri** düğmesi yan yana geçen en sık beş çifti gösterir. Masaüstü ve komut satırı aynı C++ modül listesini kullanır. Yerel model silindiğinde listeyi yenilemek için **Modelleri bul** düğmesine bas. Uygulama bağlantı, zaman aşımı ve bozuk yanıt hatalarını ayrı gösterir.

The native kernel bounds each request and recovers after oversized input. Run `./kernel --modules` for the installed command names after building. Use `make test` and `make deb`. Ollama integration tests use synthetic responses.

# NOVA Core 1.0.0 · 2026-12-14

## İlk sürüm

- C++ metin araçları, canlı sözcük grafiği, TXT kaydı ve isteğe bağlı SQLite geçmişi tek pencerede.
- **Yerel Ollama** düzenleyicinin içeriğini ayrı bir pencereye kopyalar. **Modelleri bul** yalnızca etiket listesini ister. İstemi gözden geçirip **Gönder** düğmesine bas.
- İstem en fazla 16 KiB, üretim bütçesi 512 token. **İptal** yerel istemciyi kapatır. Model hizmeti bir süre daha çalışabilir.
- Ollama yanıtları düz metindir. NOVA bunları çalıştırmaz ve geçmişe kaydetmez. Normal metin işlemleri için açtığın kayıt seçeneği ayrı çalışır.

## Desktop acceptance check

Run `make test` and `make deb` on Debian 13. Text analysis works without Ollama. For model requests the application calls the bundled Python helper on the local machine, using 127.0.0.1 port 11434. It downloads no models. Check the actual runtime configuration before sending sensitive text. The tag filter alone cannot guarantee how a third-party runtime handles data.

For a model-free integration check use `python3 desktop/test_ollama.py` with port 11434 free. The test binds only the loopback interface, serves a synthetic tag and reply, and checks the complete window-to-helper request path. It will fail to bind if Ollama is already running.
