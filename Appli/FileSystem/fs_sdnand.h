#ifndef FS_SDNAND_H
#define FS_SDNAND_H

#include <stdint.h>
#include "ff.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FS_SDNAND_PATH "1:"

FRESULT fs_sdnand_mount(uint8_t mount_now);
FRESULT fs_sdnand_unmount(void);
FRESULT fs_sdnand_format(void);
FRESULT fs_sdnand_get_free_kb(uint32_t *total_kb, uint32_t *free_kb);
FATFS *fs_sdnand_get_fs(void);

#ifdef __cplusplus
}
#endif

#endif
