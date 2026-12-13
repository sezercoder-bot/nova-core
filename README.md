# NOVA Core

[MIT License](LICENSE) · Türkçe / English

C++17 görev çekirdeği ve Python 3.10+ istemcisi. İlk sürüm iki deterministik metin modülüyle istek yönlendirmeyi ve kalıcı görev geçmişini örnekler.

A local task runner for experimenting with a future assistant architecture. The Python client sends a module name, tab and one line to a fixed C++ handler registry. The response starts with OK or ERR. This version uses deterministic functions.

```sh
g++ -std=c++17 -O2 kernel.cpp -o kernel
python3 nova.py stats "Merhaba dünya"
python3 nova.py compact "one    two   three"
python3 nova.py history
```

`stats` counts words and bytes. `compact` collapses whitespace. Successful results including compacted text are kept in `nova.sqlite` in the current directory. Use `--db PATH` for a separate session. History displays the newest ten tasks.

Yeni bir modül için çekirdeğin işlev tablosuna bir işleyici ve Python komut seçeneklerine aynı adı ekle. Örnek metinleri kendi bilgisayarında çalıştır.

## Testler / Tests

Önce çekirdeği derle. / Compile the kernel first.

```sh
python3 -m unittest -v
```
