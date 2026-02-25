/**
 * examples/basic.c — C SDK basic usage example.
 *
 * Build:
 *   mkdir build && cd build
 *   cmake .. && make
 *   ./matrix_example
 */

#include <matrix_client.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static volatile int g_running = 1;
static matrix_client_t *g_client = NULL;

static void handle_signal(int sig) {
  (void)sig;
  g_running = 0;
}

int main(void) {
  signal(SIGINT, handle_signal);
  signal(SIGTERM, handle_signal);

  /* 1. Connect to matrix-controller */
  g_client = matrix_client_create("127.0.0.1:13000");
  if (!g_client) {
    fprintf(stderr, "Failed to connect to matrix-controller\n");
    return EXIT_FAILURE;
  }

  /* 2. Register this C service */
  matrix_client_register(g_client, "c-svc-001", "my-c-service",
                         "127.0.0.1:9090", "http");

  /* 3. Start heartbeat every 10 seconds */
  matrix_client_start_heartbeat(g_client, "c-svc-001", 10);

  printf("Service running. Press Ctrl+C to stop.\n");

  while (g_running) {
    sleep(1);
  }

  /* 4. Graceful shutdown */
  matrix_client_stop_heartbeat(g_client);
  matrix_client_deregister(g_client, "c-svc-001");
  matrix_client_destroy(g_client);

  printf("Deregistered. Bye!\n");
  return EXIT_SUCCESS;
}
