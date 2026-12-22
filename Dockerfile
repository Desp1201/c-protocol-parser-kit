FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates \
    clang \
    cmake \
    cppcheck \
    gcc \
    git \
    libc6-dev \
    ninja-build \
    python3 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
COPY . /workspace

CMD ["bash", "-lc", "cmake -S . -B build -G Ninja -DPROTO_ENABLE_SANITIZERS=ON && cmake --build build && ctest --test-dir build --output-on-failure && cppcheck --enable=warning,style,performance,portability --error-exitcode=1 -I include src/ && python3 tools/frame_tool.py self-test"]
