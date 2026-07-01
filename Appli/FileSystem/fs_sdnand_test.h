#ifndef FS_SDNAND_TEST_H
#define FS_SDNAND_TEST_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FS_SDNAND_TEST_PHASE_IDLE = 0,
    FS_SDNAND_TEST_PHASE_MOUNT,
    FS_SDNAND_TEST_PHASE_GET_FREE,
    FS_SDNAND_TEST_PHASE_OPEN_WRITE,
    FS_SDNAND_TEST_PHASE_WRITE,
    FS_SDNAND_TEST_PHASE_CLOSE_WRITE,
    FS_SDNAND_TEST_PHASE_OPEN_READ,
    FS_SDNAND_TEST_PHASE_READ,
    FS_SDNAND_TEST_PHASE_COMPARE,
    FS_SDNAND_TEST_PHASE_FORMAT,
    FS_SDNAND_TEST_PHASE_DONE,
};

enum {
    FS_SDNAND_TEST_RESULT_NOT_RUN = 0,
    FS_SDNAND_TEST_RESULT_PASS = 1,
    FS_SDNAND_TEST_RESULT_FAIL = 2,
};

extern volatile uint32_t g_fs_sdnand_test_phase;
extern volatile uint32_t g_fs_sdnand_test_result;
extern volatile uint32_t g_fs_sdnand_test_fresult;
extern volatile uint32_t g_fs_sdnand_test_total_kb;
extern volatile uint32_t g_fs_sdnand_test_free_kb;
extern volatile uint32_t g_fs_sdnand_test_bytes_written;
extern volatile uint32_t g_fs_sdnand_test_bytes_read;

void fs_sdnand_startup_test(void);

#ifdef __cplusplus
}
#endif

#endif
