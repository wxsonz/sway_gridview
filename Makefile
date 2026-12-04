# Makefile: a thin wrapper over CMake (APP-9). make check = build with
# -Werror (gcc and clang), every test, the sanitizer run, qmllint (when the
# GUI is built), the column check.
JOBS ?= $(shell nproc)
PREFIX ?= $(HOME)/.local
GUI ?= ON
QMLLINT ?= $(or $(wildcard $(shell qmake6 -query QT_HOST_BINS 2>/dev/null)/qmllint),qmllint)

.PHONY: build install test clang asan lint columns check clean

build:
	cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DWITH_GUI=$(GUI) \
		-DCMAKE_EXPORT_COMPILE_COMMANDS=ON
	cmake --build build -j $(JOBS)

install: build
	cmake --install build --prefix $(PREFIX)

test: build
	ctest --test-dir build --output-on-failure -j $(JOBS)

# the C again with clang (C-1); the GUI is C++ and built once, above
clang:
	CC=clang cmake -S . -B build-clang -DWITH_GUI=OFF
	cmake --build build-clang -j $(JOBS)

asan:
	cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DGV_ASAN=ON \
		-DWITH_GUI=OFF
	cmake --build build-asan -j $(JOBS)
	ctest --test-dir build-asan --output-on-failure -j $(JOBS)

lint:
	@if [ "$(GUI)" = ON ]; then $(QMLLINT) -W 0 gui/qml/*.qml; \
	else echo "lint: no GUI built, nothing to lint"; fi

# CODE-10: at most 80 columns, a tab counted as 4
columns:
	@bad=$$(find core sys cli lib gui tests -name '*.[ch]' -o -name '*.cpp' \
		-o -name '*.h' | while read -r f; do expand -t4 "$$f" | \
		awk -v f="$$f" 'length > 80 { print f ":" NR ": " length }'; done); \
	if [ -n "$$bad" ]; then echo "$$bad"; echo "columns: FAIL"; exit 1; fi; \
	echo "columns: pass"

check: test clang asan lint columns

clean:
	rm -rf build build-clang build-asan
