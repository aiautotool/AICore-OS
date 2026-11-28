# Kiểm thử Qwen3-0.6B chính thức với AICore OS 0.3

Chỉ bổ sung công cụ kiểm thử phía host, không thay kernel. Chưa xác minh trọng số chính thức. Cần host x86-64, Python 3.11, GCC/make (native test), QEMU (VM test), khoảng 8 GB RAM host và 8 GB đĩa trống. Linux chỉ là host build/test, không có trong guest. VM chỉ 1 vCPU, RAM 1024 MiB, mapping tối đa 1 GiB. Có thể dùng WSL cho host native test trên Windows.

## 1. Chuẩn bị model

```
python3 -m pip install torch --index-url https://download.pytorch.org/whl/cpu
python3 -m pip install 'transformers>=4.51,<5' numpy safetensors huggingface_hub
python3 tools/qwen3_check.py prepare
make host-runner
```

`prepare` tải repo Qwen/Qwen3-0.6B về models/Qwen3-0.6B, pack thành build/qwen3.aqw, bọc thành build/qwen3.ram. Có thể dùng `prepare --local --model-dir /path/to/Qwen3-0.6B` khi đã có model. Để tái lập, chỉ định `--revision` là commit SHA chính thức của model. Không dùng GGUF trực tiếp. Chỉ dùng model đáng tin cậy.

## 2. Test engine native trước (không cần QEMU)

```
python3 tools/qwen3_check.py check --prompt 'Thủ đô Việt Nam là gì?' --tokens 16 --reference --report build/qwen3-vi.json
```

In kết quả text, input/output IDs, thời gian tổng và đối chiếu PyTorch FP32 greedy. Quantization có thể làm khác token; không phải so sánh Q8_0 bit-exact. `--require-exact` trả exit code 2 nếu không khớp toàn bộ; chỉ bật nếu cần tiêu chí khớp tuyệt đối. Mặc định cố định số token và không dừng EOS để so sánh cùng điều kiện. Không coi tỷ lệ output tokens / elapsed là decode throughput: gồm cả nạp model và prefill. Không có TTFT vì API không streaming.

## 3. Test REST trong VM (cần QEMU)

Terminal 1:
```
python3 tools/run_rest.py --memory 1024 --payload build/qwen3.ram
```
Có thể thêm `--kvm` trên Linux nếu có /dev/kvm. TCG có thể rất chậm. Chờ console hiện AQW model ready và REST ready. Terminal 2:
```
python3 tools/qwen3_check.py check --backend rest --prompt 'Thủ đô Việt Nam là gì?' --tokens 16 --reference --report build/qwen3-rest-vi.json
```
Nếu đã dùng model dir khác, truyền `--model-dir` vào check. Tokenizer nằm ngoài guest, engine chạy trong guest. API 128 input IDs/64 output IDs, không streaming. Chỉ loopback; không public. API không nhận dạng model chính thức: phải dùng đúng payload đã tạo, không dùng fixture. Boot QEMU và tải model chính thức chưa được thực nghiệm ở môi trường tạo gói này.

## 4. GitHub Actions

Đưa source lên repository có quyền chạy Actions, chọn Actions > Qwen3 official weights acceptance > Run workflow. Tải artifact qwen3-test-results sau khi job kết thúc. Workflow này test native engine thật trên host, không phải boot VM. Không tự chạy nếu chưa đưa lên GitHub. Có thể thất bại do lỗi engine, download, RAM hoặc CI. Không có báo cáo Qwen3 thật được tạo sẵn.

Smoke test thực hiện khi tạo gói: `python3 tools/qwen3_check.py check --aqw build/fixture.aqw --ids 3,7 --tokens 4` trả `[17,17,17,17]`; đây chỉ là fixture hai tầng. Xem build/qwen3-harness-smoke.json.
