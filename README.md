# AICore OS

AICore OS là hệ điều hành AI đang phát triển, với kernel freestanding, bộ suy luận CPU và giao diện framebuffer native cho x86-64 UEFI. Kernel, tokenizer, xử lý GGUF và mạng chạy trong guest; không cần Linux làm hệ điều hành guest hoặc runtime suy luận bên ngoài.

**Trạng thái: bản thử nghiệm v1.2, chưa phải bản phát hành cho máy thật.** Giao diện hiện vẫn ghi `v1.1`; ảnh và tính năng bên dưới mô tả bản code thực tế, không phải thiết kế mẫu. Việc boot USB trên phần cứng x86 UEFI thật và đo hiệu năng CPU x86 thật chưa được xác nhận.

## Giao diện native

Ảnh dưới đây được chụp trực tiếp từ QEMU/OVMF sau khi boot nhánh
`ade/window-controls-2.0`, với kernel x86-64 UEFI, 4 vCPU và RAM 2 GiB.
Các cửa sổ Home là surface native có thể focus, kéo và đóng; Files là workspace
FAT/USB read-only thật trong guest. Bản chụp này dùng image rỗng nên trạng thái
model được hiển thị là chưa nạp, không dùng dữ liệu mẫu.

| Home workspace | Launcher |
| --- | --- |
| ![Home workspace](docs/screenshots/home.png) | ![Native launcher](docs/screenshots/launcher.png) |
| **AI Chat** | **Files** |
| ![AI Chat](docs/screenshots/chat.png) | ![Files workspace](docs/screenshots/files.png) |
| **Terminal** | **AI API** |
| ![Terminal](docs/screenshots/terminal.png) | ![AI API](docs/screenshots/ai-api.png) |

Các ảnh này được tạo lại bằng `tests/uefi_vm_test.py --empty --cores 4
--gui-screenshots`; không phải mockup thiết kế. Các trang Model Manager,
Network, System Settings và About vẫn có trong source và sẽ được chụp lại khi
workflow tương ứng được kiểm thử trên nhánh này.

Giao diện hỗ trợ bàn phím và chuột PS/2 thử nghiệm. Chọn mục bằng phím mũi tên hoặc chuột; `Esc` trở về Home, `T` mở Terminal và lệnh `exit` trở lại giao diện. Một số tab chỉ mô tả chức năng chưa có. Model Store, nhập đầy đủ Unicode, USB HID và lưu lịch sử chat chưa hoàn thiện.

## Những gì đang có

- **AI local:** suy luận GGUF dense trên CPU, Qwen3 0.6B Q4_K_M, tokenizer/chat, load và unload một nguồn model. Image có thể khởi động không cần model.
- **Đa nhân thử nghiệm:** chia công việc GGUF trong QEMU; Q/K/V và gate/up được gom lượt phân công. Trên máy UEFI vật lý, phát hiện và khởi động nhiều nhân chưa được xác nhận.
- **Mạng thử nghiệm:** RTL8139 Ethernet, DHCP và DNS trong QEMU; không có driver quét/kết nối Wi-Fi hoàn chỉnh hoặc tải model HTTPS native.
- **API thử nghiệm:** HTTP cổng 8080, bao gồm `/health`, `/v1/models` và `/v1/chat/completions`. Mạng UEFI tắt mặc định. Khi bật, API guest **không có xác thực, TLS hay giới hạn truy cập**; chỉ dùng trên mạng thử nghiệm cách ly.
- **Quan sát hệ thống:** đồng hồ RTC và RAM do kernel quản lý; phần trăm CPU chưa có số đo đáng tin cậy. Nút tắt nguồn hiện chỉ hỗ trợ QEMU TCG, không phải ACPI tổng quát.
- **Profiler AI:** đo theo giai đoạn bằng bộ đếm thô, bật theo yêu cầu. Các kernel Q4_K integer dot mới là nguyên mẫu nghiên cứu, chưa dùng mặc định. Xem [hướng dẫn profiler](docs/AI-CPU-PROFILING.md).

## Lấy mã nguồn

```sh
git clone https://github.com/aiautotool/AICore-OS.git
cd AICore-OS
```

## Build và chạy giao diện x86 UEFI trên Linux

Ví dụ cho Debian/Ubuntu x86-64. Các lệnh build dùng GCC/binutils x86; trên Apple Silicon cần môi trường build x86-64 phù hợp hoặc container.

```sh
sudo apt-get update
sudo apt-get install -y gcc binutils clang lld make python3 python3-numpy python3-pil qemu-system-x86 ovmf

make all uefi gguf-chat-test
make usb-image
```

`make usb-image` tạo `build/aicore-uefi.img` không kèm model, không cần mạng khi tạo image hoặc khởi động. Để kèm Qwen3 0.6B, dùng `make usb-image-with-model`: model được tải về **máy build** nếu chưa có và kiểm tra kích thước, SHA-256. Có thể chỉ định model sẵn có bằng `make usb-image MODEL=/duong-dan/model.gguf`. OS chưa tự tải model. Các lệnh yêu cầu đường dẫn output chưa tồn tại; đổi tên bằng `USB_IMAGE=build/ten-moi.img` khi build lại.

Ví dụ QEMU với OVMF 4 MiB trên Ubuntu; điều chỉnh đường dẫn firmware nếu bản phân phối dùng tên khác:

```sh
cp /usr/share/OVMF/OVMF_VARS_4M.fd build/ovmf-vars.fd
qemu-system-x86_64 \
  -machine q35 -accel tcg,thread=multi -cpu max -m 2048 -smp 4 \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd \
  -drive if=pflash,format=raw,file=build/ovmf-vars.fd \
  -device qemu-xhci,id=xhci \
  -drive if=none,id=usbdisk,format=raw,file=build/aicore-uefi.img,snapshot=on \
  -device usb-storage,drive=usbdisk,bus=xhci.0,bootindex=1 \
  -nic none -display gtk -serial stdio -no-reboot
```

Truyền `--network` cho `tools/uefi_usb.py` và gắn RTL8139/QEMU user network nếu cần thử Ethernet hoặc API. Điều này bật API không xác thực trong guest; hãy đọc [giới hạn mạng](docs/V1.2-HARDWARE-STATUS.md) trước khi dùng.

## macOS Apple Silicon

Bản Mac dùng bộ điều khiển chạy trên macOS và guest ARM64 qua QEMU/HVF; WebUI không phải giao diện GOP x86 trong các ảnh trên. Boot AICore trực tiếp trên phần cứng Apple Silicon chưa được hỗ trợ.

```sh
./aicore.sh setup
./aicore.sh rebuild --cores 4 --ram-gib 4 --payload /absolute/path/model.gguf
./aicore.sh health
./aicore.sh open
```

Dùng `./aicore.sh ui` để mở Mac Dev Control; nếu cổng 8080 đã bận, chỉ định cổng khác bằng `--port`. Xem [hướng dẫn Mac](RUN-MAC.md) để quản lý tiến trình và các giới hạn. Một lần chạy ARM64/HVF với Qwen3 0.6B đã qua health/self-test trên Mac; chưa có benchmark hiệu năng được nghiệm thu.

## Image USB x86-64

Image GPT/FAT32 tạo bằng `make usb-image` hoặc `make usb-image-empty` có thể được dùng làm đầu vào cho công cụ ghi ảnh raw như Rufus hoặc Balena Etcher. **Chưa xác nhận boot trên máy vật lý hoặc quy trình ghi bằng hai công cụ này.** Ghi image sẽ xóa dữ liệu USB; kiểm tra chính xác thiết bị trước khi ghi. Xem [hướng dẫn UEFI](RUN-BARE-METAL.md) và [trạng thái phần cứng](docs/V1.2-HARDWARE-STATUS.md).

## Kiểm thử

```sh
make gguf-test gguf-chat-test gguf-smp-test
python3 tests/uefi_image_test.py
python3 tests/uefi_vm_test.py --empty
python3 tests/uefi_vm_test.py --cores 4 --gui-screenshots
make gguf-q4k-bench
```

`uefi_vm_test.py` cần QEMU và OVMF; ảnh tạo trong `build/` cần được xem trực tiếp để đánh giá giao diện. Các benchmark tổng hợp và QEMU TCG không đại diện cho hiệu năng CPU x86 vật lý. Xem thêm [GGUF](RUN-GGUF.md), [mạng](RUN-NET.md) và [lưu trữ](RUN-STORAGE.md).

## Kiến trúc và trạng thái phát triển

Xem [kiến trúc hiện tại](docs/architecture/SYSTEM_ARCHITECTURE.md), [ma trận chức năng](docs/roadmap/FEATURE_MATRIX.md), [lộ trình](docs/roadmap/MASTER_ROADMAP.md) và [trạng thái phiên phát triển](PROJECT_STATE.md). Các kết quả QEMU không thay thế kiểm thử phần cứng thật.

### Experimental local document workspace (QEMU)

Open Files with `F`, then press `D` to mount a dedicated GPT/FAT32 primary
slave ATA disk containing a `DOCS` directory, in QEMU TCG only. Enter opens a
folder or TXT/MD/LOG preview; Backspace navigates back, `/` filters, `R`
refreshes and `U` returns to the boot snapshot. No writes or AI ingestion.
Run `python3 tests/files_workspace_test.py` after `make uefi` to exercise the
real guest with a disposable data disk. This is not physical USB support.

The read-only document workspace supports validated FAT long filenames,
including precomposed Vietnamese. Names are limited to 255 UTF-8 bytes per
component; short aliases remain usable. Unicode case folding and normalization
are not yet supported. No LFN creation or modification is available.

In the local document workspace, use `P`/`N` or the page buttons to move
between document chunks, Up/Down to scroll and Esc to return. UTF-8 text is
validated; the byte range shows progress. The existing FAT chain budget
still limits document size. Editing and writes remain unavailable.

An experimental transactional AICore text workspace disk can be created
with `python3 tools/workspace_disk.py new-workspace.img`. The command refuses
existing paths. The dedicated format is not FAT or a system disk; its initial
limits are eight records, 63 ASCII filename characters and 1975 ASCII text
bytes per record. Run `make workspace-test` for fault-injection coverage.

Open Files (`F`) then `W` in QEMU TCG with a dedicated ACWORK1 disk as
primary slave. Use N to create, Tab to change name/body, Left/Right to move
within text, Ctrl+S to persist, Enter to edit, R to rename, C to copy, D to
trash, T to switch the trash view, Enter to restore and D in trash to purge
(with confirmation). Escape twice discards drafts. FAT remains read-only.
`python3 tests/writable_workspace_vm_test.py` exercises a real guest and
checks the persisted bank bytes after reboot. No physical writes enabled.

The experimental writable workspace supports UTF-8 names and contents.
Toggle basic Vietnamese Telex with Ctrl+Space or the EN/VI button while
editing, use Tab to switch name/body, and Ctrl+S to persist. Limits remain
63 UTF-8 filename bytes and 1975 document bytes; exact non-ASCII comparison,
no complete IME or Unicode normalization, no physical disk writes.
