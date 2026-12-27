CC ?= cc
WARN = -Wall -Wextra -Werror
CFLAGS = -std=c11 -Isrc $(WARN)
CORE = src/bms.c src/afe.c
MCU = $(CORE) src/app.c src/stm32.c src/start.c
HEADERS = $(wildcard src/*.h src/*.inc)
ARM = python3 -m ziglang cc -target thumb-freestanding-eabihf -mcpu=cortex_m4
FLAGS = $(CFLAGS) -fno-inline -fno-lto -g -Os -ffreestanding -fno-builtin -ffunction-sections -fdata-sections -nostdlib -Wl,--gc-sections -T l452.ld
.PHONY: all test monitor bench clean
all: test monitor
build:
	mkdir -p build
test: | build
	$(CC) $(CFLAGS) -O2 -DBENCH=1 $(CORE) test/test.c -lm -o build/test
	./build/test
	$(CC) $(CFLAGS) -O2 -DBENCH=0 $(CORE) test/test.c -lm -o build/test-safe
	./build/test-safe
	python3 test/tools_test.py
monitor: build/monitor.bin
bench: build/bench.bin
build/%.bin: build/%.elf
	python3 tools/image.py $<
build/monitor.elf: $(MCU) $(HEADERS) l452.ld | build
	$(ARM) $(FLAGS) -DBENCH=0 $(MCU) -o $@
build/bench.elf: $(MCU) $(HEADERS) l452.ld | build
	$(ARM) $(FLAGS) -DBENCH=1 $(MCU) -o $@
clean:
	rm -rf build

.PHONY: emulate sanitizer
emulate: monitor bench
	python3 -u test/arm.py
	python3 test/port.py
sanitizer: | build
	$(CC) $(CFLAGS) -DBENCH=1 -O1 -g -fsanitize=undefined,address -fno-sanitize-recover=all -no-pie $(CORE) test/test.c -lm -o build/sanitized
	./build/sanitized
