CC = gcc
LD = ld
OBJCOPY = objcopy
CFLAGS = -std=c11 -O2 -Wall -Wextra -ffreestanding -fno-builtin -fno-stack-protector -fno-pie -fno-pic -m64 -mno-red-zone -mno-avx -msse2 -fno-asynchronous-unwind-tables -fno-unwind-tables
.PHONY: all test run clean train
all: build/aicore.img
build:
	mkdir -p $@
build/boot.o: src/boot.S | build
	$(CC) -m32 -c $< -o $@
build/boot.bin: build/boot.o
	$(LD) -m elf_i386 -Ttext 0x7c00 --oformat binary -o $@ $<
build/entry.o: src/entry.S | build
	$(CC) -m64 -c $< -o $@
build/kernel.o: src/kernel.c src/model.h src/weights.h src/q8.h src/cpu.h src/qwen.h src/qw_fixture.h src/rest.h src/pool.h src/smp.h src/tokenizer.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/q8.o: src/q8.c src/q8.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/qwen.o: src/qwen.c src/qwen.h src/q8.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/rest.o: src/rest.c src/rest.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/pool.o: src/pool.c src/pool.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/smp.o: src/smp.c src/smp.h src/pool.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/ap.o: src/ap.S | build
	$(CC) -m64 -c $< -o $@
build/tokenizer.o: src/tokenizer.c src/tokenizer.h src/rest.h | build
	$(CC) $(CFLAGS) -Os -c $< -o $@
build/kernel.elf: build/entry.o build/kernel.o build/q8.o build/qwen.o build/rest.o build/pool.o build/smp.o build/ap.o build/tokenizer.o src/link.ld
	$(LD) -m elf_x86_64 -T src/link.ld -o $@ build/entry.o build/kernel.o build/q8.o build/qwen.o build/rest.o build/pool.o build/smp.o build/ap.o build/tokenizer.o
build/kernel.bin: build/kernel.elf
	$(OBJCOPY) -O binary $< $@
build/aicore.img: build/boot.bin build/kernel.bin
	python3 tools/image.py $^
test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Isrc tools/test.c -o build/test
	./build/test
run: all
	qemu-system-x86_64 -machine pc -cpu qemu64 -m 64M -smp 1 -drive file=build/aicore.img,format=raw,if=ide -display none -serial stdio -monitor none -no-reboot
train:
	python3 tools/train.py
clean:
	rm -rf build

.PHONY: bench
bench: | build
	$(CC) -O3 -std=c11 -Wall -Wextra -Isrc tools/bench.c src/q8.c -o build/bench
	./build/bench
.PHONY: qwen-test
qwen-test: | build
	$(CC) -O2 -std=c11 -Wall -Wextra -fPIC -shared -Isrc src/qwen.c src/q8.c tools/test_dispatch.c -o build/libqw.so
	python3 tools/qwen_test.py

.PHONY: host-runner
host-runner: | build
	$(CC) -O3 -Wall -Wextra -Isrc tools/runner.c src/qwen.c src/q8.c src/pool.c -pthread -o build/qwen-run
.PHONY: vm-test
vm-test: all
	$(MAKE) qwen-test
	$(MAKE) all
	python3 tools/vm_test.py

.PHONY: native-guest-test
native-guest-test: all
	python3 tools/ram_payload.py build/fixture.aqw build/fixture.ram
	$(CC) -O2 -Wall -Wextra tools/native_guest_test.c -o build/native_guest_test
	./build/native_guest_test $$(nm build/kernel.elf | awk '$$3=="kmain"{print $$1}') $$(nm build/kernel.elf | awk '$$3=="__bss_start"{print $$1}')

.PHONY: rest-test run-rest
rest-test: all
	python3 tools/ram_payload.py build/fixture.aqw build/fixture.ram
	$(CC) -O2 -Wall -Wextra tools/native_rest_test.c -o build/native_rest_test
	python3 tools/rest_test.py
run-rest: all
	qemu-system-x86_64 -machine pc -cpu max -m 64M -smp 1 -drive file=build/aicore.img,format=raw,if=ide,snapshot=on -display none -serial stdio -chardev socket,id=api,host=127.0.0.1,port=8080,server=on,wait=off -serial chardev:api -monitor none -no-reboot -nic none

.PHONY: smp-bench
smp-bench: | build
	$(CC) -O3 -Wall -Wextra -Isrc tools/smp_bench.c src/pool.c src/q8.c -pthread -o build/smp-bench
	./build/smp-bench 1
	./build/smp-bench 2
	./build/smp-bench 4

.PHONY: chat-test
chat-test: all
	$(CC) -O2 -Wall -Wextra tools/native_rest_test.c -o build/native_rest_test
	python3 tools/chat_test.py
