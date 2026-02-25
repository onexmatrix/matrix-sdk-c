# matrix-sdk-c

<p align="center">
  <img src="https://img.shields.io/badge/Matrix-SDK%20C-555555?style=for-the-badge" alt="C SDK">
  <img src="https://img.shields.io/badge/C-C11-00599C?style=for-the-badge&logo=c" alt="C11">
  <img src="https://img.shields.io/badge/gRPC--C-1.63-00ADD8?style=for-the-badge" alt="gRPC-C">
  <img src="https://img.shields.io/badge/License-MIT-green?style=for-the-badge" alt="License">
</p>

> **Matrix 生态的 C SDK** — 使用 gRPC-C 底层 API 实现，适配嵌入式系统、IoT 设备及对 Linux 内核模块的集成场景。

---

## 架构设计

```
你的 C 程序 / IoT 固件 / Linux 守护进程
        │
        │ #include <matrix_client.h>
        ▼
┌────────────────────────────────────────────────────┐
│               matrix-sdk-c                          │
│                                                    │
│  matrix_client_create("127.0.0.1:13000")           │
│  matrix_client_register(c, id, svc, ep, proto)     │ ─→ gRPC-C
│  matrix_client_start_heartbeat(c, id, interval)    │ ─→ pthread  matrix-controller
│  matrix_client_deregister(c, id)                   │ ─→ gRPC-C  :13000
│  matrix_client_destroy(c)                          │
│                                                    │
│  内部实现: grpc/grpc.h + pthread + 手动 protobuf   │
└────────────────────────────────────────────────────┘
```

### 心跳机制

C SDK 使用 **POSIX pthread** 实现后台心跳线程，与主线程完全独立，适配裸机和 RTOS 环境。`matrix_client_stop_heartbeat()` 通过 `volatile int hb_running` 标志安全停止线程。

---

## 功能特性

- 🔩 **无运行时依赖**：除 gRPC-C 和 protobuf 外，仅依赖 `pthread` 和标准 C 库
- 📦 **静态库**：CMake 构建产出 `libmatrix_sdk.a`，可直接链接进任意 C/C++ 目标
- 💓 **pthread 心跳**：后台线程定期发送心跳，`matrix_client_stop_heartbeat()` 可随时停止
- 🔒 **C89/C11 兼容**：代码风格兼容严格 C 标准，可交叉编译到 ARM/MIPS/RISC-V
- 🛠 **CMake 构建**：自动链接 gRPC-C 和 protobuf，一条命令完成编译

---

## 目录结构

```
matrix-sdk-c/
├── CMakeLists.txt             # 构建系统
├── include/
│   └── matrix_client.h       # 公开 API 头文件
├── src/
│   └── matrix_client.c       # 实现（gRPC-C 底层调用）
└── examples/
    └── basic.c               # 使用示例
```

---

## 快速开始

### 前置依赖

```bash
# macOS
brew install grpc protobuf

# Ubuntu/Debian
sudo apt install -y libgrpc-dev libprotobuf-dev protobuf-compiler cmake
```

### 编译

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

### 运行示例

```bash
./matrix_example
```

### API 参考

```c
#include <matrix_client.h>

// 创建客户端
matrix_client_t *c = matrix_client_create("127.0.0.1:13000");

// 注册服务实例
matrix_client_register(c, "c-svc-001", "my-c-service", "127.0.0.1:9090", "http");

// 启动后台心跳（每 10 秒）
matrix_client_start_heartbeat(c, "c-svc-001", 10);

// ... 运行业务逻辑 ...

// 停止心跳
matrix_client_stop_heartbeat(c);

// 注销实例
matrix_client_deregister(c, "c-svc-001");

// 释放资源
matrix_client_destroy(c);
```

### 交叉编译到 ARM（树莓派）

```bash
cmake .. \
  -DCMAKE_C_COMPILER=arm-linux-gnueabihf-gcc \
  -DCMAKE_SYSTEM_NAME=Linux \
  -DCMAKE_SYSTEM_PROCESSOR=arm
make
```

---

## 与其他 SDK 的区别

| SDK | 语言 | 心跳实现 | 适合场景 |
|:---|:---|:---|:---|
| `matrix-sdk-go` | Go | goroutine | Go 微服务 |
| `matrix-sdk-java` | Java | `ScheduledExecutorService` | JVM 服务 |
| `matrix-sdk-python` | Python | `threading.Thread` | Python 服务、ML 推理服务 |
| `matrix-sdk-rust` | Rust | `tokio::spawn` | 高性能异步服务 |
| `matrix-sdk-c` | C | `pthread` | IoT / 嵌入式 / 系统级程序 |

---

## License

MIT © OneX Matrix
