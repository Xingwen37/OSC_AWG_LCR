#include "fs_sdnand_test.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ff.h"
#include "fs_sdnand.h"

#ifndef FS_SDNAND_STARTUP_FORMAT_ON_FAIL
#define FS_SDNAND_STARTUP_FORMAT_ON_FAIL 0
#endif

#define FS_SDNAND_TEST_FILE FS_SDNAND_PATH "/awg_osc_fs_test.txt"

static const uint8_t k_fs_sdnand_test_magic[] = "AWG_OSC_SD_NAND_FS_TEST_V1\r\n";

volatile uint32_t g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_IDLE;
volatile uint32_t g_fs_sdnand_test_result = FS_SDNAND_TEST_RESULT_NOT_RUN;
volatile uint32_t g_fs_sdnand_test_fresult = FR_OK;
volatile uint32_t g_fs_sdnand_test_total_kb = 0;
volatile uint32_t g_fs_sdnand_test_free_kb = 0;
volatile uint32_t g_fs_sdnand_test_bytes_written = 0;
volatile uint32_t g_fs_sdnand_test_bytes_read = 0;

static void fs_sdnand_test_fail(FRESULT res)
{
    g_fs_sdnand_test_fresult = (uint32_t)res;
    g_fs_sdnand_test_result = FS_SDNAND_TEST_RESULT_FAIL;
}

void fs_sdnand_startup_test(void)
{
    FIL file;
    FRESULT res;
    UINT bytes_written = 0;
    UINT bytes_read = 0;
    uint8_t read_buf[sizeof(k_fs_sdnand_test_magic)] = {0};

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_MOUNT;
    g_fs_sdnand_test_result = FS_SDNAND_TEST_RESULT_NOT_RUN;
    g_fs_sdnand_test_fresult = FR_OK;
    g_fs_sdnand_test_total_kb = 0;
    g_fs_sdnand_test_free_kb = 0;
    g_fs_sdnand_test_bytes_written = 0;
    g_fs_sdnand_test_bytes_read = 0;

    res = fs_sdnand_mount(1);
#if FS_SDNAND_STARTUP_FORMAT_ON_FAIL
    if (res == FR_NO_FILESYSTEM) {
        g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_FORMAT;
        res = fs_sdnand_format();
        if (res != FR_OK) {
            fs_sdnand_test_fail(res);
            return;
        }

        g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_MOUNT;
        res = fs_sdnand_mount(1);
    }
#endif
    if (res != FR_OK) {
        fs_sdnand_test_fail(res);
        return;
    }

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_GET_FREE;
    res = fs_sdnand_get_free_kb((uint32_t *)&g_fs_sdnand_test_total_kb,
                                (uint32_t *)&g_fs_sdnand_test_free_kb);
    if (res != FR_OK) {
        fs_sdnand_test_fail(res);
        return;
    }

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_OPEN_WRITE;
    res = f_open(&file, FS_SDNAND_TEST_FILE, FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK) {
        fs_sdnand_test_fail(res);
        return;
    }

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_WRITE;
    res = f_write(&file, k_fs_sdnand_test_magic,
                  (UINT)(sizeof(k_fs_sdnand_test_magic) - 1U),
                  &bytes_written);
    g_fs_sdnand_test_bytes_written = (uint32_t)bytes_written;
    if ((res != FR_OK) || (bytes_written != (sizeof(k_fs_sdnand_test_magic) - 1U))) {
        (void)f_close(&file);
        fs_sdnand_test_fail(res);
        return;
    }

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_CLOSE_WRITE;
    res = f_close(&file);
    if (res != FR_OK) {
        fs_sdnand_test_fail(res);
        return;
    }

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_OPEN_READ;
    res = f_open(&file, FS_SDNAND_TEST_FILE, FA_READ | FA_OPEN_EXISTING);
    if (res != FR_OK) {
        fs_sdnand_test_fail(res);
        return;
    }

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_READ;
    res = f_read(&file, read_buf, (UINT)(sizeof(k_fs_sdnand_test_magic) - 1U), &bytes_read);
    g_fs_sdnand_test_bytes_read = (uint32_t)bytes_read;
    (void)f_close(&file);
    if ((res != FR_OK) || (bytes_read != (sizeof(k_fs_sdnand_test_magic) - 1U))) {
        fs_sdnand_test_fail(res);
        return;
    }

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_COMPARE;
    if (memcmp(read_buf, k_fs_sdnand_test_magic, sizeof(k_fs_sdnand_test_magic) - 1U) != 0) {
        fs_sdnand_test_fail(FR_INVALID_OBJECT);
        return;
    }

    g_fs_sdnand_test_phase = FS_SDNAND_TEST_PHASE_DONE;
    g_fs_sdnand_test_fresult = FR_OK;
    g_fs_sdnand_test_result = FS_SDNAND_TEST_RESULT_PASS;
}
