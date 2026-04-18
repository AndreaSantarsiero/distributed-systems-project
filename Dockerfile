# syntax=docker/dockerfile:1

# --- Builder stage ---
FROM ubuntu:24.04 AS builder

# Install build dependencies
RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential \
        wget \
        apt-transport-https \
        gnupg \
        ca-certificates \
        ninja-build \
        pkg-config \
        git \
        libboost-all-dev \
        libncursesw5-dev \
        libssl-dev \
        && rm -rf /var/lib/apt/lists/*

# Use Kitware's APT repository to get CMake 4.x
RUN wget -qO - https://apt.kitware.com/keys/kitware-archive-latest.asc \
        | gpg --dearmour -o /usr/share/keyrings/kitware-archive-keyring.gpg && \
    echo "deb [signed-by=/usr/share/keyrings/kitware-archive-keyring.gpg] https://apt.kitware.com/ubuntu/ jammy main" \
        > /etc/apt/sources.list.d/kitware.list && \
    apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends cmake && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /src

# Copy all sources and build
COPY . .

# Configure & build targets using BuildKit cache to avoid redownloading dependencies
RUN --mount=type=cache,target=/src/build \
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && \
    # cmake --build build --target client_demo_ui -- -j$(nproc) && \
    cmake --build build --target broker_app -- -j$(nproc) && \
    cmake --build build --target unit_tests -- -j$(nproc) && \
    mkdir -p /out/bin && \
    cp -r build/bin/* /out/bin/


# --- Runtime stage: client ---
FROM ubuntu:24.04 AS client

RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        libncursesw6 \
        ca-certificates \
        && rm -rf /var/lib/apt/lists/*

COPY --from=builder /out/bin/client_demo_ui /usr/local/bin/client_demo_ui

# Allow overriding the command
ENTRYPOINT ["/usr/local/bin/client_demo_ui"]


# --- Runtime stage: broker ---
FROM ubuntu:24.04 AS broker

RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        ca-certificates \
        && rm -rf /var/lib/apt/lists/*

COPY --from=builder /out/bin/broker_app /usr/local/bin/broker_app

ENTRYPOINT ["/usr/local/bin/broker_app"]


# --- Runtime stage: test runner ---
FROM ubuntu:24.04 AS test

RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        ca-certificates \
        && rm -rf /var/lib/apt/lists/*

COPY --from=builder /out/bin/unit_tests /usr/local/bin/unit_tests

ENTRYPOINT ["/usr/local/bin/unit_tests", "--gtest_color=yes"]

# --- Coverage stage ---
FROM builder AS coverage

RUN apt-get update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends gcovr && \
    rm -rf /var/lib/apt/lists/*

# Compile with coverage flags, run tests, and extract only coverage data
RUN --mount=type=cache,target=/src/build_cov \
    cmake -S . -B build_cov -DCMAKE_BUILD_TYPE=Debug -DRC_ENABLE_COVERAGE=ON && \
    cmake --build build_cov --target unit_tests -j$(nproc) && \
    ./build_cov/bin/unit_tests && \
    mkdir -p /coverage_data && \
    cd build_cov && \
    find . -type f \( -name "*.gcno" -o -name "*.gcda" \) ! -path "*/_deps/*" -exec cp --parents {} /coverage_data/ \;

# Output the coverage report to console
ENTRYPOINT ["gcovr", "-r", ".", "--object-directory", "/coverage_data", "-f", "src/.*", "--print-summary", "--decisions", "--gcov-ignore-errors=all"]
