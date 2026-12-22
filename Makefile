FORK ?= $(HOME)/.local/share/cutefish-compositor-fork
CPPFLAGS += -Isrc -isystem /usr/include/cutefish-toolkit -isystem /usr/include/cutefish-toolkit-base
CFLAGS += -std=c17 -O2 -Wall -Wextra -Wpedantic
CXXFLAGS += -std=c++20 -O2 -Wall -Wextra
.PHONY: all check test clean
all: build/cute-preview build/cutefish-compositor
build:
	mkdir -p build
build/%.o: src/%.c src/preview.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
build/settings.o: src/settings.cpp src/preview.h | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
build/cute-preview: build/main.o build/preview.o build/settings.o
	$(CXX) $^ -lcutefish-toolkit -lcutefish-toolkit-base -o $@
.PHONY: identify
identify: | build
	python3 packaging/identify.py "$(FORK)"
build/cutefish-compositor: build/preview.o src/dock.cpp src/dock_preview.h dock.patch new-window.patch link.py | identify
	python3 link.py "$(FORK)"
build/settings-test: tests/settings.cpp src/settings.cpp build/preview.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< build/preview.o -lcutefish-toolkit -lcutefish-toolkit-base -o $@
build/core-test: tests/core.c build/preview.o
	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -lm -o $@
build/dock-test: build/cutefish-compositor tests/dock.cpp
	python3 link.py "$(FORK)" test
check: all build/settings-test build/core-test build/dock-test
	desktop-file-validate data/cute-preview.desktop
	build/core-test
	build/settings-test
	XDG_CONFIG_HOME="$(CURDIR)/build/test-config" build/cute-preview --render build/settings.png
	XDG_CONFIG_HOME="$(CURDIR)/build/test-config" LIBGL_ALWAYS_SOFTWARE=1 build/dock-test --gtest_filter='ShellComponentsTest.CutePreview*'
test: check
	sha256sum build/targets build/cute-preview build/cutefish-compositor data/cute-preview.* > build/tested.sha256
	sh tests/install.sh "$(FORK)/build/cutefish-compositor"
clean:
	$(RM) -r build

.PHONY: regression
regression: test
	XDG_CONFIG_HOME="$(CURDIR)/build/test-config" LIBGL_ALWAYS_SOFTWARE=1 dbus-run-session -- build/dock-test
	dbus-run-session -- sh tests/headless.sh
	dbus-run-session -- python3 tests/windows.py

.PHONY: package
package: test
	cp "$(FORK)"/src/LICENSE.* build/
	tar -czf build/CutePreview-Cutefish-1.0-amd64.tar.gz \
	    --transform='s,^,CutePreview/,' \
	    README.md LICENSE LICENSES NOTICE.md docs/screenshots \
	    install.sh uninstall.sh build-stock.sh Makefile link.py dock.patch new-window.patch \
	    src tests data packaging/*.sh packaging/*.py packaging/targets packaging/stock-deps packaging/autobuild build/targets build/tested.sha256 build/cutefish-compositor build/cute-preview build/LICENSE.*

.PHONY: autobuild
autobuild: | build
	python3 -B tests/autobuild.py
	python3 -B packaging/autobuild/package.py
