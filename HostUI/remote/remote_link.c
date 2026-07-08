/**
 * @file remote_link.c
 *
 * Worker-thread TCP client for the device line protocol (see remote_link.h).
 *
 * Threading model:
 *   - LVGL thread calls connect/disconnect/submit -- all non-blocking, they
 *     only mutate queue/target state under a critical section and wake the
 *     worker via an event.
 *   - The worker owns the socket exclusively: connect + backoff-reconnect,
 *     one request in flight at a time (the device serializes commands),
 *     heartbeat PING when idle.
 *   - A recv timeout or send failure closes the socket and reconnects: a
 *     late response after a timeout would desync the request/response
 *     pairing, so the stream is reset instead.
 */

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <process.h>

#include <stdio.h>
#include <string.h>

#include "remote_link.h"

#define LINK_QUEUE_DEPTH        16U
#define LINK_LINE_MAX           256U
#define LINK_DEFAULT_TIMEOUT_MS 3000U
#define LINK_CONNECT_TIMEOUT_MS 4000U
#define LINK_HEARTBEAT_IDLE_MS  2000U
#define LINK_BACKOFF_MIN_MS     500U
#define LINK_BACKOFF_MAX_MS     5000U

typedef struct {
    uint8_t used;
    char line[LINK_LINE_MAX];
    uint32_t timeout_ms;
    remote_link_response_cb cb;
    void *ctx;
} link_request_t;

static CRITICAL_SECTION s_cs;
static HANDLE s_wake_event;
static HANDLE s_worker;
static bool s_init_done;

/* Guarded by s_cs. */
static bool s_desired;                 /* connection wanted */
static bool s_retarget;                /* host/port changed, reset socket */
static char s_target_host[64];
static uint16_t s_target_port;
static link_request_t s_queue[LINK_QUEUE_DEPTH];
static uint32_t s_q_head;
static uint32_t s_q_tail;
static volatile LONG s_state = REMOTE_LINK_DISCONNECTED;
static volatile LONG s_pending;
static SOCKET s_socket = INVALID_SOCKET; /* owned by worker; closed by
                                            disconnect to abort blocking IO */

/* ---- Init ------------------------------------------------------------------ */

static void link_init_once(void)
{
    if (s_init_done) return;
    s_init_done = true;

    WSADATA wsa;
    (void)WSAStartup(MAKEWORD(2, 2), &wsa);
    InitializeCriticalSection(&s_cs);
    s_wake_event = CreateEventW(NULL, FALSE, FALSE, NULL);
}

/* ---- Queue helpers (call under s_cs) ---------------------------------------- */

static link_request_t *queue_pop_locked(link_request_t *out)
{
    if (s_q_tail == s_q_head || !s_queue[s_q_tail].used) return NULL;
    *out = s_queue[s_q_tail];
    memset(&s_queue[s_q_tail], 0, sizeof(s_queue[s_q_tail]));
    s_q_tail = (s_q_tail + 1U) % LINK_QUEUE_DEPTH;
    return out;
}

/* Fail every queued request (link going down or disconnect requested). */
static void queue_flush(void)
{
    for (;;) {
        link_request_t req;
        EnterCriticalSection(&s_cs);
        bool have = queue_pop_locked(&req) != NULL;
        LeaveCriticalSection(&s_cs);
        if (!have) break;
        if (req.cb) req.cb(false, NULL, req.ctx);
        InterlockedDecrement(&s_pending);
    }
}

/* ---- Socket helpers (worker thread only) ------------------------------------ */

static void socket_close(void)
{
    EnterCriticalSection(&s_cs);
    SOCKET sock = s_socket;
    s_socket = INVALID_SOCKET;
    LeaveCriticalSection(&s_cs);
    if (sock != INVALID_SOCKET) {
        closesocket(sock);
    }
}

static bool socket_connect(const char *host, uint16_t port)
{
    char port_str[8];
    (void)snprintf(port_str, sizeof(port_str), "%u", (unsigned)port);

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    struct addrinfo *info = NULL;
    if (getaddrinfo(host, port_str, &hints, &info) != 0 || info == NULL) {
        return false;
    }

    SOCKET sock = socket(info->ai_family, info->ai_socktype, info->ai_protocol);
    bool ok = false;
    if (sock != INVALID_SOCKET) {
        DWORD tmo = LINK_CONNECT_TIMEOUT_MS;
        (void)setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tmo, sizeof(tmo));
        (void)setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tmo, sizeof(tmo));
        BOOL nodelay = TRUE;
        (void)setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char *)&nodelay, sizeof(nodelay));
        ok = connect(sock, info->ai_addr, (int)info->ai_addrlen) == 0;
    }
    freeaddrinfo(info);

    if (!ok) {
        if (sock != INVALID_SOCKET) closesocket(sock);
        return false;
    }

    EnterCriticalSection(&s_cs);
    s_socket = sock;
    LeaveCriticalSection(&s_cs);
    return true;
}

static bool socket_send_line(SOCKET sock, const char *line)
{
    char buf[LINK_LINE_MAX + 2];
    int len = snprintf(buf, sizeof(buf), "%s\n", line);
    if (len <= 0) return false;

    const char *p = buf;
    while (len > 0) {
        int n = send(sock, p, len, 0);
        if (n <= 0) return false;
        p += n;
        len -= n;
    }
    return true;
}

/* Read one LF-terminated line. Residual bytes between calls are impossible
 * by protocol (strictly one response per request), so no carry buffer. */
static bool socket_recv_line(SOCKET sock, char *out, size_t out_size, uint32_t timeout_ms)
{
    DWORD tmo = timeout_ms;
    (void)setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tmo, sizeof(tmo));

    size_t len = 0;
    while (len + 1U < out_size) {
        char c;
        int n = recv(sock, &c, 1, 0);
        if (n <= 0) return false;
        if (c == '\n') {
            while (len > 0 && out[len - 1U] == '\r') len--;
            out[len] = '\0';
            return true;
        }
        out[len++] = c;
    }
    return false; /* overlong response */
}

/* ---- Worker ----------------------------------------------------------------- */

static unsigned int __stdcall link_worker(void *param)
{
    (void)param;
    uint32_t backoff_ms = LINK_BACKOFF_MIN_MS;
    uint32_t last_io_ms = 0;

    for (;;) {
        EnterCriticalSection(&s_cs);
        bool desired = s_desired;
        bool retarget = s_retarget;
        s_retarget = false;
        char host[sizeof(s_target_host)];
        memcpy(host, s_target_host, sizeof(host));
        uint16_t port = s_target_port;
        SOCKET sock = s_socket;
        LeaveCriticalSection(&s_cs);

        if (!desired) {
            socket_close();
            InterlockedExchange(&s_state, REMOTE_LINK_DISCONNECTED);
            queue_flush();
            /* Sleep until connect() wakes us again. */
            WaitForSingleObject(s_wake_event, INFINITE);
            backoff_ms = LINK_BACKOFF_MIN_MS;
            continue;
        }

        if (retarget) {
            socket_close();
            sock = INVALID_SOCKET;
        }

        if (sock == INVALID_SOCKET) {
            InterlockedExchange(&s_state, REMOTE_LINK_CONNECTING);
            if (!socket_connect(host, port)) {
                InterlockedExchange(&s_state, REMOTE_LINK_ERROR);
                queue_flush();
                WaitForSingleObject(s_wake_event, backoff_ms);
                backoff_ms *= 2U;
                if (backoff_ms > LINK_BACKOFF_MAX_MS) backoff_ms = LINK_BACKOFF_MAX_MS;
                continue;
            }
            InterlockedExchange(&s_state, REMOTE_LINK_CONNECTED);
            backoff_ms = LINK_BACKOFF_MIN_MS;
            last_io_ms = GetTickCount();
            EnterCriticalSection(&s_cs);
            sock = s_socket;
            LeaveCriticalSection(&s_cs);
        }

        /* Serve one request if queued. */
        link_request_t req;
        EnterCriticalSection(&s_cs);
        bool have = queue_pop_locked(&req) != NULL;
        LeaveCriticalSection(&s_cs);

        if (have) {
            char response[LINK_LINE_MAX];
            bool ok = socket_send_line(sock, req.line) &&
                      socket_recv_line(sock, response, sizeof(response),
                                       req.timeout_ms ? req.timeout_ms
                                                      : LINK_DEFAULT_TIMEOUT_MS);
            if (req.cb) req.cb(ok, ok ? response : NULL, req.ctx);
            InterlockedDecrement(&s_pending);
            if (!ok) {
                /* Failed exchange leaves the stream in an unknown state --
                 * reset and reconnect. */
                socket_close();
                InterlockedExchange(&s_state, REMOTE_LINK_ERROR);
            }
            last_io_ms = GetTickCount();
            continue;
        }

        /* Idle: heartbeat, then wait for work. */
        if ((GetTickCount() - last_io_ms) >= LINK_HEARTBEAT_IDLE_MS) {
            char response[LINK_LINE_MAX];
            bool ok = socket_send_line(sock, "PING") &&
                      socket_recv_line(sock, response, sizeof(response),
                                       LINK_DEFAULT_TIMEOUT_MS);
            last_io_ms = GetTickCount();
            if (!ok) {
                socket_close();
                InterlockedExchange(&s_state, REMOTE_LINK_ERROR);
                continue;
            }
        }
        WaitForSingleObject(s_wake_event, 100);
    }
    /* not reached */
    return 0;
}

/* ---- Public API (LVGL thread) ------------------------------------------------ */

bool remote_link_connect(const char *host, uint16_t port)
{
    if (host == NULL || host[0] == '\0' || port == 0U) return false;
    link_init_once();

    EnterCriticalSection(&s_cs);
    (void)snprintf(s_target_host, sizeof(s_target_host), "%s", host);
    s_target_port = port;
    s_desired = true;
    s_retarget = true;
    LeaveCriticalSection(&s_cs);

    if (s_worker == NULL) {
        uintptr_t th = _beginthreadex(NULL, 0, link_worker, NULL, 0, NULL);
        if (th == 0) return false;
        s_worker = (HANDLE)th;
    }
    SetEvent(s_wake_event);
    return true;
}

void remote_link_disconnect(void)
{
    if (!s_init_done) return;
    EnterCriticalSection(&s_cs);
    s_desired = false;
    LeaveCriticalSection(&s_cs);
    /* Abort any blocking recv so the worker notices promptly. */
    socket_close();
    SetEvent(s_wake_event);
}

remote_link_state_t remote_link_state(void)
{
    return (remote_link_state_t)s_state;
}

bool remote_link_is_connected(void)
{
    return remote_link_state() == REMOTE_LINK_CONNECTED;
}

void remote_link_get_target(char *buf, uint32_t buf_size)
{
    if (buf == NULL || buf_size == 0U) return;
    if (!s_init_done) {
        buf[0] = '\0';
        return;
    }
    EnterCriticalSection(&s_cs);
    if (s_target_host[0] != '\0') {
        (void)snprintf(buf, buf_size, "%s:%u", s_target_host, (unsigned)s_target_port);
    } else {
        buf[0] = '\0';
    }
    LeaveCriticalSection(&s_cs);
}

bool remote_link_submit(const char *line,
                        uint32_t timeout_ms,
                        remote_link_response_cb cb,
                        void *ctx)
{
    if (!s_init_done || line == NULL) return false;

    EnterCriticalSection(&s_cs);
    bool ok = false;
    if (s_desired) {
        uint32_t next = (s_q_head + 1U) % LINK_QUEUE_DEPTH;
        if (next != s_q_tail) {
            link_request_t *slot = &s_queue[s_q_head];
            slot->used = 1;
            (void)snprintf(slot->line, sizeof(slot->line), "%s", line);
            slot->timeout_ms = timeout_ms;
            slot->cb = cb;
            slot->ctx = ctx;
            s_q_head = next;
            ok = true;
        }
    }
    LeaveCriticalSection(&s_cs);

    if (ok) {
        InterlockedIncrement(&s_pending);
        SetEvent(s_wake_event);
    }
    return ok;
}

uint32_t remote_link_pending(void)
{
    return (uint32_t)s_pending;
}
