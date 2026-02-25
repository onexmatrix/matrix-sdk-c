/**
 * matrix_client.h — C SDK for Matrix Controller
 *
 * Provides service registration, heartbeat keepalive and deregistration.
 *
 * Usage:
 *   matrix_client_t *c = matrix_client_create("127.0.0.1:13000");
 *   matrix_client_register(c, "c-svc-001", "my-c-service", "127.0.0.1:9090", "http");
 *   matrix_client_start_heartbeat(c, "c-svc-001", 10);
 *   // ... on shutdown:
 *   matrix_client_deregister(c, "c-svc-001");
 *   matrix_client_destroy(c);
 */

#ifndef MATRIX_CLIENT_H
#define MATRIX_CLIENT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/** Opaque handle to the Matrix gRPC client. */
typedef struct matrix_client matrix_client_t;

/**
 * Create a Matrix client and connect to matrix-controller.
 *
 * @param target  "host:port" of matrix-controller, e.g. "127.0.0.1:13000"
 * @return        Newly allocated client handle, or NULL on failure.
 *                Caller must call matrix_client_destroy() when done.
 */
matrix_client_t *matrix_client_create(const char *target);

/**
 * Register a service instance with matrix-controller.
 *
 * @param client        Client handle from matrix_client_create()
 * @param instance_id   Unique instance ID, e.g. "c-svc-001"
 * @param service_name  Logical service name, e.g. "my-service"
 * @param endpoint      Actual listen address, e.g. "192.168.1.1:9090"
 * @param protocol      "http" or "grpc"
 * @return              0 on success, non-zero on error
 */
int matrix_client_register(matrix_client_t *client,
                            const char *instance_id,
                            const char *service_name,
                            const char *endpoint,
                            const char *protocol);

/**
 * Send a single heartbeat for the given instance.
 *
 * @return 0 on success, non-zero on error
 */
int matrix_client_heartbeat(matrix_client_t *client, const char *instance_id);

/**
 * Start a background thread that sends heartbeats at a fixed interval.
 *
 * @param interval_seconds  Heartbeat interval in seconds
 */
void matrix_client_start_heartbeat(matrix_client_t *client,
                                   const char *instance_id,
                                   uint32_t interval_seconds);

/**
 * Stop the background heartbeat thread.
 */
void matrix_client_stop_heartbeat(matrix_client_t *client);

/**
 * Deregister the instance from matrix-controller.
 *
 * @return 0 on success, non-zero on error
 */
int matrix_client_deregister(matrix_client_t *client, const char *instance_id);

/**
 * Close the connection and free all resources.
 */
void matrix_client_destroy(matrix_client_t *client);

#ifdef __cplusplus
}
#endif

#endif /* MATRIX_CLIENT_H */
