#include "fs_sdnand.h"

#include <stddef.h>

static FATFS s_sdnand_fs;

FRESULT fs_sdnand_mount(uint8_t mount_now)
{
    return f_mount(&s_sdnand_fs, FS_SDNAND_PATH, mount_now);
}

FRESULT fs_sdnand_unmount(void)
{
    return f_mount(NULL, FS_SDNAND_PATH, 0);
}

FRESULT fs_sdnand_format(void)
{
    static uint8_t work[FF_MAX_SS];
    MKFS_PARM opt = {
        .fmt = FM_ANY,
        .n_fat = 0,
        .align = 0,
        .n_root = 0,
        .au_size = 0,
    };

    return f_mkfs(FS_SDNAND_PATH, &opt, work, sizeof(work));
}

FRESULT fs_sdnand_get_free_kb(uint32_t *total_kb, uint32_t *free_kb)
{
    DWORD free_clusters;
    FATFS *fs;
    FRESULT res;

    if ((total_kb == NULL) || (free_kb == NULL)) {
        return FR_INVALID_PARAMETER;
    }

    res = f_getfree(FS_SDNAND_PATH, &free_clusters, &fs);
    if (res != FR_OK) {
        return res;
    }

    *total_kb = (uint32_t)(((uint64_t)(fs->n_fatent - 2U) * fs->csize) / 2U);
    *free_kb = (uint32_t)(((uint64_t)free_clusters * fs->csize) / 2U);

    return FR_OK;
}

FATFS *fs_sdnand_get_fs(void)
{
    return &s_sdnand_fs;
}
