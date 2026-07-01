/*
 * FatFs low-level block I/O for the onboard SD NAND connected to SDMMC2.
 *
 * The Alientek 39_FatFs example exposes the SD NAND as logical drive 1
 * because drive 0 is reserved for a removable SD card. This project only
 * wires SDMMC2 SD NAND, but keeps the same drive number so paths such as
 * "1:" match the reference project.
 */

#include "ff.h"
#include "diskio.h"
#include "sd_nand.h"

#define SD_NAND_PDRV 1U

DSTATUS disk_status(BYTE pdrv)
{
    return (pdrv == SD_NAND_PDRV) ? RES_OK : STA_NOINIT;
}

DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv != SD_NAND_PDRV) {
        return STA_NOINIT;
    }

    return (sd_nand_init() == 0U) ? RES_OK : STA_NOINIT;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    if ((pdrv != SD_NAND_PDRV) || (buff == NULL) || (count == 0U)) {
        return RES_PARERR;
    }

    return (sd_nand_read_disk(buff, (uint32_t)sector, (uint32_t)count) == 0U)
        ? RES_OK
        : RES_ERROR;
}

#if FF_FS_READONLY == 0
DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    if ((pdrv != SD_NAND_PDRV) || (buff == NULL) || (count == 0U)) {
        return RES_PARERR;
    }

    return (sd_nand_write_disk((uint8_t *)buff, (uint32_t)sector, (uint32_t)count) == 0U)
        ? RES_OK
        : RES_ERROR;
}
#endif

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    if (pdrv != SD_NAND_PDRV) {
        return RES_PARERR;
    }

    switch (cmd) {
    case CTRL_SYNC:
        return RES_OK;

    case GET_SECTOR_SIZE:
        if (buff == NULL) {
            return RES_PARERR;
        }
        *(WORD *)buff = 512U;
        return RES_OK;

    case GET_BLOCK_SIZE:
        if (buff == NULL) {
            return RES_PARERR;
        }
        *(DWORD *)buff = g_sd_nand_info_struct.LogBlockSize;
        return RES_OK;

    case GET_SECTOR_COUNT:
        if (buff == NULL) {
            return RES_PARERR;
        }
        if (g_sd_nand_info_struct.LogBlockNbr > SD_NAND_FONT_BLK_NUM) {
            *(LBA_t *)buff = (LBA_t)(g_sd_nand_info_struct.LogBlockNbr - SD_NAND_FONT_BLK_NUM);
        } else {
            *(LBA_t *)buff = (LBA_t)g_sd_nand_info_struct.LogBlockNbr;
        }
        return RES_OK;

    default:
        return RES_PARERR;
    }
}
