/**
 * matrix_client.c — C SDK for Matrix Controller (implementation)
 *
 * Uses gRPC-C (grpc/grpc.h) with plain C protobuf descriptors generated
 * by protoc-c (protobuf-c).  The generated stubs live in controller.pb-c.{h,c}.
 *
 * NOTE: This file implements the public API declared in
 * include/matrix_client.h. Build with CMake (see CMakeLists.txt).
 */

#include "matrix_client.h"
#include <grpc/grpc.h>
#include <grpc/support/log.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ───────────────────────────── Internal types ──────────────────────────────
 */

struct matrix_client {
  grpc_channel *channel; /**< gRPC channel to matrix-controller */
  char target[256];      /**< Stored for logging */

  /* Heartbeat thread */
  pthread_t hb_thread;
  volatile int hb_running;
  char hb_instance_id[256];
  uint32_t hb_interval;
};

/* ───────────────────────────── Helper: RPC call ────────────────────────────
 */

/**
 * execute_unary_rpc — perform a simple unary gRPC call.
 *
 * This is a minimal synchronous wrapper using the low-level grpc_call API.
 * In production you may prefer grpc++ or grpc-c++ code-generated stubs.
 *
 * @param client   Matrix client handle
 * @param method   Full gRPC method path, e.g. "/v1.Registry/RegisterInstance"
 * @param payload  Serialised request bytes (protobuf-c output)
 * @param len      Length of payload
 * @return         0 on success
 */
static int execute_unary_rpc(matrix_client_t *client, const char *method,
                             const uint8_t *payload, size_t len) {
  grpc_call *call;
  grpc_completion_queue *cq;
  grpc_op ops[6];
  grpc_op *op;
  grpc_metadata_array initial_metadata;
  grpc_metadata_array trailing_metadata;
  grpc_status_code status;
  grpc_slice details;
  grpc_byte_buffer *response = NULL;
  int ret = -1;

  gpr_timespec deadline = gpr_time_add(gpr_now(GPR_CLOCK_REALTIME),
                                       gpr_time_from_seconds(5, GPR_TIMESPAN));

  cq = grpc_completion_queue_create_for_next(NULL);
  call = grpc_channel_create_call(
      client->channel, NULL, GRPC_PROPAGATE_DEFAULTS, cq,
      grpc_slice_from_static_string(method), NULL, deadline, NULL);

  grpc_metadata_array_init(&initial_metadata);
  grpc_metadata_array_init(&trailing_metadata);

  /* --- Send: SEND_INITIAL_METADATA + SEND_MESSAGE + SEND_CLOSE_FROM_CLIENT */
  memset(ops, 0, sizeof(ops));
  op = ops;

  op->op = GRPC_OP_SEND_INITIAL_METADATA;
  op->data.send_initial_metadata.count = 0;
  op++;

  grpc_slice req_slice =
      grpc_slice_from_copied_buffer((const char *)payload, len);
  grpc_byte_buffer *req_buf = grpc_raw_byte_buffer_create(&req_slice, 1);
  op->op = GRPC_OP_SEND_MESSAGE;
  op->data.send_message.send_message = req_buf;
  op++;

  op->op = GRPC_OP_SEND_CLOSE_FROM_CLIENT;
  op++;

  op->op = GRPC_OP_RECV_INITIAL_METADATA;
  op->data.recv_initial_metadata.recv_initial_metadata = &initial_metadata;
  op++;

  op->op = GRPC_OP_RECV_MESSAGE;
  op->data.recv_message.recv_message = &response;
  op++;

  op->op = GRPC_OP_RECV_STATUS_ON_CLIENT;
  op->data.recv_status_on_client.trailing_metadata = &trailing_metadata;
  op->data.recv_status_on_client.status = &status;
  op->data.recv_status_on_client.status_details = &details;
  op++;

  grpc_call_error err =
      grpc_call_start_batch(call, ops, (size_t)(op - ops), (void *)1, NULL);
  if (err != GRPC_CALL_OK) {
    fprintf(stderr, "[matrix_sdk] grpc_call_start_batch error: %d\n", err);
    goto cleanup;
  }

  grpc_event event = grpc_completion_queue_next(cq, deadline, NULL);
  if (event.type == GRPC_OP_COMPLETE && status == GRPC_STATUS_OK) {
    ret = 0;
  } else {
    fprintf(stderr, "[matrix_sdk] RPC %s failed: status=%d\n", method, status);
  }

cleanup:
  grpc_slice_unref(req_slice);
  grpc_byte_buffer_destroy(req_buf);
  if (response)
    grpc_byte_buffer_destroy(response);
  grpc_metadata_array_destroy(&initial_metadata);
  grpc_metadata_array_destroy(&trailing_metadata);
  grpc_slice_unref(details);
  grpc_call_unref(call);
  grpc_completion_queue_destroy(cq);
  return ret;
}

/* ─────────────────────────── Public API ─────────────────────────────────── */

matrix_client_t *matrix_client_create(const char *target) {
  grpc_init();

  matrix_client_t *c = calloc(1, sizeof(*c));
  if (!c)
    return NULL;

  strncpy(c->target, target, sizeof(c->target) - 1);
  c->channel = grpc_insecure_channel_create(target, NULL, NULL);
  if (!c->channel) {
    free(c);
    return NULL;
  }
  printf("[matrix_sdk] Connected to matrix-controller at %s\n", target);
  return c;
}

/**
 * Minimal protobuf-c manual serialisation for RegisterInstanceRequest.
 *
 * Field layout (proto3, all string fields use field tags):
 *   message Instance { 1:id 2:service_name 3:endpoint 4:protocol 5:weight
 * 6:status } message RegisterInstanceRequest { 1:instance }
 *
 * For a production SDK, use protoc-c generated code for full correctness.
 */
static size_t encode_register_request(uint8_t *buf, size_t bufsz,
                                      const char *id, const char *svc,
                                      const char *ep, const char *proto) {
  /* Very small hand-rolled varint / length-delimited encoder.
   * Suitable for ASCII strings up to 127 bytes each. */
  uint8_t *p = buf;
  uint8_t *end = buf + bufsz;

#define WRITE_STR(tag, s)                                                      \
  do {                                                                         \
    size_t slen = strlen(s);                                                   \
    if (p + 2 + slen >= end)                                                   \
      return 0;                                                                \
    *p++ = (uint8_t)((tag) << 3 | 2); /* wire type 2 = length-delimited */     \
    *p++ = (uint8_t)slen;                                                      \
    memcpy(p, s, slen);                                                        \
    p += slen;                                                                 \
  } while (0)

  /* Encode inner Instance message into a temp buffer */
  uint8_t inst[1024];
  uint8_t *q = inst;
  size_t qmax = sizeof(inst);
#undef WRITE_STR
#define WRITE_STR_TO(tag, s, dst, dmax)                                        \
  do {                                                                         \
    size_t slen = strlen(s);                                                   \
    *dst++ = (uint8_t)((tag) << 3 | 2);                                        \
    *dst++ = (uint8_t)slen;                                                    \
    memcpy(dst, s, slen);                                                      \
    dst += slen;                                                               \
  } while (0)

  WRITE_STR_TO(1, id, q, qmax);    /* id */
  WRITE_STR_TO(2, svc, q, qmax);   /* service_name */
  WRITE_STR_TO(3, ep, q, qmax);    /* endpoint */
  WRITE_STR_TO(4, proto, q, qmax); /* protocol */

  size_t inst_len = (size_t)(q - inst);

  /* Wrap into RegisterInstanceRequest.instance (field 1, length-delimited) */
  *p++ = (1 << 3) | 2;
  *p++ = (uint8_t)inst_len;
  memcpy(p, inst, inst_len);
  p += inst_len;

  return (size_t)(p - buf);
}

int matrix_client_register(matrix_client_t *client, const char *instance_id,
                           const char *service_name, const char *endpoint,
                           const char *protocol) {
  uint8_t buf[2048];
  size_t len = encode_register_request(buf, sizeof(buf), instance_id,
                                       service_name, endpoint, protocol);
  if (len == 0)
    return -1;

  int ret =
      execute_unary_rpc(client, "/v1.Registry/RegisterInstance", buf, len);
  if (ret == 0)
    printf("[matrix_sdk] Registered %s (%s) at %s\n", service_name, instance_id,
           endpoint);
  return ret;
}

int matrix_client_heartbeat(matrix_client_t *client, const char *instance_id) {
  /* HeartbeatRequest { 1: instance_id string } */
  uint8_t buf[512];
  size_t idlen = strlen(instance_id);
  buf[0] = (1 << 3) | 2;
  buf[1] = (uint8_t)idlen;
  memcpy(buf + 2, instance_id, idlen);
  return execute_unary_rpc(client, "/v1.Registry/Heartbeat", buf, 2 + idlen);
}

int matrix_client_deregister(matrix_client_t *client, const char *instance_id) {
  /* DeregisterInstanceRequest { 1: instance_id string } */
  uint8_t buf[512];
  size_t idlen = strlen(instance_id);
  buf[0] = (1 << 3) | 2;
  buf[1] = (uint8_t)idlen;
  memcpy(buf + 2, instance_id, idlen);
  int ret = execute_unary_rpc(client, "/v1.Registry/DeregisterInstance", buf,
                              2 + idlen);
  if (ret == 0)
    printf("[matrix_sdk] Deregistered %s\n", instance_id);
  return ret;
}

/* ─── Heartbeat background thread ────────────────────────────────────────── */

typedef struct {
  matrix_client_t *client;
  char instance_id[256];
  uint32_t interval;
} hb_args_t;

static void *heartbeat_thread_fn(void *arg) {
  hb_args_t *a = (hb_args_t *)arg;
  while (a->client->hb_running) {
    sleep(a->interval);
    if (!a->client->hb_running)
      break;
    matrix_client_heartbeat(a->client, a->instance_id);
  }
  free(a);
  return NULL;
}

void matrix_client_start_heartbeat(matrix_client_t *client,
                                   const char *instance_id,
                                   uint32_t interval_seconds) {
  client->hb_running = 1;
  hb_args_t *args = malloc(sizeof(*args));
  args->client = client;
  args->interval = interval_seconds;
  strncpy(args->instance_id, instance_id, sizeof(args->instance_id) - 1);
  pthread_create(&client->hb_thread, NULL, heartbeat_thread_fn, args);
  printf("[matrix_sdk] Heartbeat started for %s every %us\n", instance_id,
         interval_seconds);
}

void matrix_client_stop_heartbeat(matrix_client_t *client) {
  client->hb_running = 0;
  pthread_join(client->hb_thread, NULL);
}

void matrix_client_destroy(matrix_client_t *client) {
  if (!client)
    return;
  client->hb_running = 0;
  if (client->channel)
    grpc_channel_destroy(client->channel);
  free(client);
  grpc_shutdown();
}
