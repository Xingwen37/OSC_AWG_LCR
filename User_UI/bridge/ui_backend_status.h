#ifndef UI_BACKEND_STATUS_H
#define UI_BACKEND_STATUS_H

#include <stdint.h>

typedef enum {
    UI_BACKEND_OK = 0,
    UI_BACKEND_ERR_INVALID_ARG,
    UI_BACKEND_ERR_QUEUE_FULL,
    UI_BACKEND_ERR_NOT_FOUND,
    UI_BACKEND_ERR_REJECTED,
    UI_BACKEND_ERR_TIMEOUT
} ui_backend_result_t;

typedef enum {
    UI_BACKEND_CMD_IDLE = 0,
    UI_BACKEND_CMD_PENDING,
    UI_BACKEND_CMD_ACKED,
    UI_BACKEND_CMD_REJECTED,
    UI_BACKEND_CMD_TIMED_OUT
} ui_backend_cmd_state_t;

typedef struct {
    uint32_t seq;
    ui_backend_cmd_state_t state;
    ui_backend_result_t result;
    int32_t backend_code;
    float actual_value;
    uint32_t updated_ms;
} ui_backend_cmd_status_t;

#endif /* UI_BACKEND_STATUS_H */
