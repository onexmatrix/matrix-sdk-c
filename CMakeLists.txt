cmake_minimum_required(VERSION 3.16)
project(matrix_sdk_c C)

set(CMAKE_C_STANDARD 11)

# ─── Dependencies (via pkg-config or FindPackage) ────────────────────────────
find_package(PkgConfig REQUIRED)
pkg_check_modules(GRPC REQUIRED grpc)
pkg_check_modules(PROTOBUF REQUIRED protobuf)

# ─── Protobuf / gRPC generated sources ────────────────────────────────────────
# Run `scripts/generate_proto.sh` to produce these files:
#   src/controller.pb-c.c  src/controller.pb-c.h  (via protoc-c)
set(PROTO_SRCS src/controller.pb-c.c)

# ─── Library ──────────────────────────────────────────────────────────────────
add_library(matrix_sdk STATIC
    src/matrix_client.c
    ${PROTO_SRCS}
)

target_include_directories(matrix_sdk PUBLIC include src)
target_link_libraries(matrix_sdk
    ${GRPC_LIBRARIES}
    ${PROTOBUF_LIBRARIES}
    pthread
)

# ─── Example Executable ───────────────────────────────────────────────────────
add_executable(matrix_example examples/basic.c)
target_link_libraries(matrix_example matrix_sdk)

# ─── Install ──────────────────────────────────────────────────────────────────
install(TARGETS matrix_sdk ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)
