/**
 * @file control_server.c
 *
 * WinSock line-protocol server (see control_server.h for the protocol).
 *
 * Threading: one background thread (accept + serve one client at a time).
 * SET/DRIFT only write the mutex-protected lcr_inject state; the actual
 * data-layer push happens on the LVGL thread (mock timer) — mirroring the
 * MCU's "backend thread writes, GUI thread reads" model. GET reads the
 * data layer directly, which is thread-safe by design (lcr_data uses the
 * ui_sync mutex, exactly like cross-thread access on the MCU).
 */

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <process.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "control_server.h"
#include "lcr_inject.h"

#include "data/lcr_data.h"

#define CTRL_LINE_MAX 512

/* ---- Protocol handling --------------------------------------------------- */

typedef struct {
    const char *name;
    size_t offset;   /* into lcr_inject_values_t */
} lcr_field_t;

static const lcr_field_t LCR_FIELDS[] = {
    { "primary", offsetof(lcr_inject_values_t, primary) },
    { "q",       offsetof(lcr_inject_values_t, q)       },
    { "d",       offsetof(lcr_inject_values_t, d)       },
    { "esr",     offsetof(lcr_inject_values_t, esr)     },
    { "z",       offsetof(lcr_inject_values_t, z)       },
    { "theta",   offsetof(lcr_inject_values_t, theta)   },
};

static bool handle_lcr_set(char *args, char *resp, size_t resp_size)
{
    /* Start from the current baseline so partial sets keep other fields. */
    lcr_inject_values_t v;
    lcr_inject_get(&v, NULL, NULL);

    bool any = false;
    char *ctx = NULL;
    for (char *tok = strtok_s(args, " \t", &ctx); tok != NULL;
         tok = strtok_s(NULL, " \t", &ctx)) {
        char *eq = strchr(tok, '=');
        if (eq == NULL) {
            snprintf(resp, resp_size, "ERR expected key=value: %s", tok);
            return false;
        }
        *eq = '\0';
        const char *key = tok;
        const char *val = eq + 1;

        float *field = NULL;
        for (size_t i = 0; i < sizeof(LCR_FIELDS) / sizeof(LCR_FIELDS[0]); i++) {
            if (_stricmp(key, LCR_FIELDS[i].name) == 0) {
                field = (float *)((char *)&v + LCR_FIELDS[i].offset);
                break;
            }
        }
        if (field == NULL) {
            snprintf(resp, resp_size, "ERR unknown key: %s", key);
            return false;
        }

        char *end = NULL;
        float f = strtof(val, &end);
        if (end == val || (end != NULL && *end != '\0')) {
            snprintf(resp, resp_size, "ERR bad value for %s: %s", key, val);
            return false;
        }
        *field = f;
        any = true;
    }

    if (!any) {
        snprintf(resp, resp_size, "ERR no fields given");
        return false;
    }

    lcr_inject_set_manual(&v);
    snprintf(resp, resp_size, "OK");
    return true;
}

static void handle_lcr_get(char *resp, size_t resp_size)
{
    /* What the UI displays right now... */
    lcr_state_t st;
    lcr_data_snapshot(&st);

    /* ...plus the injection config. */
    bool drift_on, manual;
    lcr_inject_get(NULL, &drift_on, &manual);

    snprintf(resp, resp_size,
             "primary=%.9g q=%.9g d=%.9g esr=%.9g z=%.9g theta=%.9g "
             "drift=%s mode=%s",
             (double)lcr_inject_primary_display_to_si(st.primary_value),
             (double)st.q_value, (double)st.d_value,
             (double)st.esr_ohm, (double)st.z_ohm, (double)st.theta_deg,
             drift_on ? "ON" : "OFF",
             manual ? "MANUAL" : "AUTO");
}

static void handle_line(char *line, char *resp, size_t resp_size)
{
    /* Strip trailing CR (lines are split on LF). */
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == ' ')) {
        line[--len] = '\0';
    }

    if (_stricmp(line, "PING") == 0) {
        snprintf(resp, resp_size, "PONG");
    } else if (_stricmp(line, "LCR:GET") == 0) {
        handle_lcr_get(resp, resp_size);
    } else if (_strnicmp(line, "LCR:DRIFT", 9) == 0) {
        const char *arg = line + 9;
        while (*arg == ' ' || *arg == '\t') arg++;
        if (_stricmp(arg, "ON") == 0) {
            lcr_inject_set_drift(true);
            snprintf(resp, resp_size, "OK");
        } else if (_stricmp(arg, "OFF") == 0) {
            lcr_inject_set_drift(false);
            snprintf(resp, resp_size, "OK");
        } else {
            snprintf(resp, resp_size, "ERR expected ON or OFF");
        }
    } else if (_strnicmp(line, "LCR:SET", 7) == 0) {
        char *args = line + 7;
        while (*args == ' ' || *args == '\t') args++;
        (void)handle_lcr_set(args, resp, resp_size);
    } else if (len == 0) {
        snprintf(resp, resp_size, "ERR empty line");
    } else {
        snprintf(resp, resp_size, "ERR unknown command");
    }
}

/* ---- Socket plumbing ------------------------------------------------------ */

static bool send_all(SOCKET s, const char *data, int len)
{
    while (len > 0) {
        int n = send(s, data, len, 0);
        if (n <= 0) return false;
        data += n;
        len -= n;
    }
    return true;
}

static void serve_client(SOCKET client)
{
    char buf[CTRL_LINE_MAX];
    size_t len = 0;

    for (;;) {
        int n = recv(client, buf + len, (int)(sizeof(buf) - 1 - len), 0);
        if (n <= 0) return;
        len += (size_t)n;
        buf[len] = '\0';

        char *nl;
        while ((nl = strchr(buf, '\n')) != NULL) {
            *nl = '\0';

            char resp[CTRL_LINE_MAX];
            handle_line(buf, resp, sizeof(resp) - 2);
            size_t rlen = strlen(resp);
            resp[rlen++] = '\n';
            resp[rlen] = '\0';
            if (!send_all(client, resp, (int)rlen)) return;

            size_t consumed = (size_t)(nl + 1 - buf);
            size_t rest = len - consumed;
            memmove(buf, nl + 1, rest + 1);
            len = rest;
        }

        if (len >= sizeof(buf) - 1) {
            /* Overlong line with no newline — reject and resync. */
            (void)send_all(client, "ERR line too long\n", 18);
            len = 0;
        }
    }
}

static unsigned int __stdcall control_server_thread(void *param)
{
    SOCKET listener = (SOCKET)(uintptr_t)param;

    for (;;) {
        SOCKET client = accept(listener, NULL, NULL);
        if (client == INVALID_SOCKET) {
            /* Listener died (e.g. WSACleanup at exit) — stop the thread. */
            return 0;
        }
        serve_client(client);
        closesocket(client);
    }
}

bool control_server_start(uint16_t port)
{
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return false;
    }

    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) {
        return false;
    }

    /* Loopback only — this is a local debug port, not a network service. */
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);

    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) != 0 ||
        listen(listener, 1) != 0) {
        closesocket(listener);
        return false;
    }

    uintptr_t th = _beginthreadex(NULL, 0, control_server_thread,
                                  (void *)(uintptr_t)listener, 0, NULL);
    if (th == 0) {
        closesocket(listener);
        return false;
    }
    CloseHandle((HANDLE)th);
    return true;
}
