CXXFLAGS ?= -O2 -Wall -Wextra
.PHONY: all test test-python clean deb
all: kernel build/nova-desktop build/ask.py
build/ask.py: ask.py
	mkdir -p build
	cp ask.py $@
kernel: kernel.cpp modules.h
	$(CXX) $(CXXFLAGS) -std=c++17 $< -o $@
build/nova-desktop: desktop/main.cpp modules.h desktop/ui.h desktop/assistant.h desktop/evidence.h desktop/package_reader.h desktop/review.h desktop/checklist.h desktop/progress.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -std=c++17 -fPIC $< -o $@ $(shell pkg-config --cflags --libs Qt6Widgets sqlite3 libzip)
test-python: kernel build/ask.py
	python3 -m unittest discover -v
test: all
	QT_QPA_PLATFORM=offscreen build/nova-desktop --test
	python3 -m unittest discover -v
	python3 desktop/test_ollama.py

clean:
	rm -rf build dist kernel

deb: all
	bash desktop/package.sh
