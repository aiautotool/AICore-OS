FROM --platform=linux/amd64 ubuntu:24.04
ENV DEBIAN_FRONTEND=noninteractive PYTHONUNBUFFERED=1
RUN apt-get update && apt-get install -y --no-install-recommends \
    qemu-system-x86 gcc binutils make libc6-dev python3 python3-venv ca-certificates socat \
    && rm -rf /var/lib/apt/lists/*
RUN python3 -m venv /opt/aicore-venv \
    && /opt/aicore-venv/bin/pip install --no-cache-dir torch --index-url https://download.pytorch.org/whl/cpu \
    && /opt/aicore-venv/bin/pip install --no-cache-dir 'transformers>=4.51,<5' numpy safetensors huggingface_hub
ENV PATH="/opt/aicore-venv/bin:${PATH}"
WORKDIR /app
COPY . /app
RUN make all
ENTRYPOINT ["/app/tools/container-start.sh"]
