/**
 * @file remote_link.h
 *
 * Remote-device connection layer.
 *
 * Maintains one TCP connection to the instrument's Ai-WB2 WiFi line-protocol
 * service (default port 5000, BSP/AiWB2/aiwb2_lua_service.c — the RC:* /
 * LUA:* / PING command surface). A dedicated worker thread owns the socket:
 *
 *   - connects and auto-reconnects with exponential backoff while a
 *     connection is desired (remote_link_connect .. remote_link_disconnect)
 *   - sends one queued request line at a time and reads the single-line
 *     response (the device processes commands serially)
 *   - sends a heartbeat PING when idle and drops to reconnect on failure
 *
 * All public functions are non-blocking and callable from the LVGL thread.
 * Response callbacks fire ON THE WORKER THREAD — callees must only touch
 * thread-safe state (ui_backend_cmd ack/reject and ui_backend_data_set_*
 * are safe: their UI_LOCK is an SRWLOCK on PC).
 */
#ifndef REMOTE_LINK_H
#define REMOTE_LINK_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    REMOTE_LINK_DISCONNECTED = 0,
    REMOTE_LINK_CONNECTING,
    REMOTE_LINK_CONNECTED,
    REMOTE_LINK_ERROR
} remote_link_state_t;

/* Response callback. Runs on the worker thread.
 * ok=false means link failure/timeout; `response` is then NULL. */
typedef void (*remote_link_response_cb)(bool ok, const char *response, void *ctx);

/* Start (or retarget) the connection. Non-blocking: spawns/updates the
 * worker, which connects and keeps reconnecting until disconnect. */
bool remote_link_connect(const char *host, uint16_t port);

/* Drop the connection and stop reconnecting. Pending requests fail. */
void remote_link_disconnect(void);

remote_link_state_t remote_link_state(void);
bool remote_link_is_connected(void);

/* Target "host:port" for UI display (empty string when never connected). */
void remote_link_get_target(char *buf, uint32_t buf_size);

/* Queue one protocol line (no trailing newline). The callback fires with
 * the one-line response, or ok=false on failure. Returns false if the
 * queue is full or no connection is desired. */
bool remote_link_submit(const char *line,
                        uint32_t timeout_ms,
                        remote_link_response_cb cb,
                        void *ctx);

/* Number of requests waiting or in flight (for poll pacing). */
uint32_t remote_link_pending(void);

#endif /* REMOTE_LINK_H */
