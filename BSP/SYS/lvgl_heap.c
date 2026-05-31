/**
 * @file lvgl_heap.c
 * @brief LVGL CUSTOM stdlib backend — TLSF pool sized at link time.
 *
 * Activated by LV_USE_STDLIB_MALLOC = LV_STDLIB_CUSTOM in lv_conf.h. Replaces
 * the default lv_mem_core_builtin.c (which forces a fixed LV_MEM_SIZE static
 * array) and lets the LVGL heap live in a dedicated linker section.
 *
 * The linker script exports _lvgl_heap_start / _lvgl_heap_end pointing at a
 * 256 KiB ._lvgl_heap section in internal RAM (was .EXTRAM tail; moved
 * because HyperRAM is Non-Cacheable for the LTDC framebuffer's sake, and
 * having LVGL's heap there meant every widget/style/dirty-list access hit
 * XSPI HyperBus with no D-cache benefit). Feeding that range to LVGL's own
 * TLSF allocator gives proper free/realloc/coalesce — same behavior as
 * builtin, just with the pool sized by the linker rather than baked into
 * a #define. The 256 KiB cap traps overflow at link time rather than at
 * runtime.
 *
 * Bookkeeping uses TLSF's own block_size measurement (with internal overhead)
 * so cur_used/max_used reflect actual pool consumption — what determines
 * whether the next malloc fits. Earlier version tracked requested size only
 * and never subtracted on free, so cur_used was a meaningless monotonically-
 * increasing counter (saw 2.26 GB after 5 minutes during cursor drag testing).
 */

#include "lvgl.h"

/* lv_tlsf.h forward-declares its API but is gated under LV_USE_STDLIB_MALLOC
 * == LV_STDLIB_BUILTIN, so we can't include it directly. The functions
 * themselves are still compiled (lv_tlsf.c is unconditional), so just declare
 * the bits we need here. Signatures must match lv_tlsf.h / lv_tlsf.c exactly
 * — return-type mismatches compile but quietly drop the value (ARM ABI puts
 * return in r0, caller discards if declared void). */
typedef void * lv_tlsf_t;
typedef void * lv_pool_t;
extern lv_tlsf_t lv_tlsf_create_with_pool(void * mem, size_t bytes);
extern void      lv_tlsf_destroy(lv_tlsf_t tlsf);
extern void *    lv_tlsf_malloc(lv_tlsf_t tlsf, size_t bytes);
extern void *    lv_tlsf_realloc(lv_tlsf_t tlsf, void * ptr, size_t size);
/* lv_tlsf_free returns the freed block size (incl. TLSF overhead).
 * lv_tlsf_block_size queries the same metric for an allocated pointer. */
extern size_t    lv_tlsf_free(lv_tlsf_t tlsf, const void * ptr);
extern size_t    lv_tlsf_block_size(void * ptr);
extern int       lv_tlsf_check(lv_tlsf_t tlsf);

extern uint8_t _lvgl_heap_start[];
extern uint8_t _lvgl_heap_end[];

static lv_tlsf_t lv_heap_tlsf;
static size_t    lv_heap_total;
static size_t    lv_heap_cur_used;
static size_t    lv_heap_max_used;

void lv_mem_init(void)
{
    lv_heap_total = (size_t)(_lvgl_heap_end - _lvgl_heap_start);
    lv_heap_tlsf  = lv_tlsf_create_with_pool(_lvgl_heap_start, lv_heap_total);
    lv_heap_cur_used = 0;
    lv_heap_max_used = 0;
}

void lv_mem_deinit(void)
{
    lv_tlsf_destroy(lv_heap_tlsf);
    lv_heap_tlsf = NULL;
}

void * lv_malloc_core(size_t size)
{
    void * p = lv_tlsf_malloc(lv_heap_tlsf, size);
    if (p) {
        lv_heap_cur_used += lv_tlsf_block_size(p);
        if (lv_heap_cur_used > lv_heap_max_used) lv_heap_max_used = lv_heap_cur_used;
    }
    return p;
}

void * lv_realloc_core(void * p, size_t new_size)
{
    /* Subtract old block first; TLSF may relocate the block, so query
     * before the call. If realloc returns the same pointer, block size
     * may still change (TLSF can grow/shrink in place). */
    size_t old_block = (p != NULL) ? lv_tlsf_block_size(p) : 0;
    void * np = lv_tlsf_realloc(lv_heap_tlsf, p, new_size);
    if (np != NULL) {
        lv_heap_cur_used -= old_block;
        lv_heap_cur_used += lv_tlsf_block_size(np);
        if (lv_heap_cur_used > lv_heap_max_used) lv_heap_max_used = lv_heap_cur_used;
    } else if (new_size == 0 && p != NULL) {
        /* realloc(p, 0) is equivalent to free(p) per LVGL semantics. */
        lv_heap_cur_used -= old_block;
    }
    /* On allocation failure (np == NULL && new_size > 0), the original
     * block survives, so cur_used stays as-is. */
    return np;
}

void lv_free_core(void * p)
{
    if (p == NULL) return;
    /* lv_tlsf_block_size 走 block_size() 屏蔽掉 free/prev_free flag bits,
     * lv_tlsf_free 的返回值是 block->size 原始字段(带 flag bits,大 1-2 B).
     * 用 block_size 才能和 lv_malloc_core 里加进去的值精确匹配,否则每次
     * free 多减 1-2 字节,跑几分钟会让 lv_heap_cur_used 下溢到 0xFFFFFFFE. */
    size_t freed = lv_tlsf_block_size(p);
    lv_tlsf_free(lv_heap_tlsf, p);
    lv_heap_cur_used -= freed;
}

void lv_mem_monitor_core(lv_mem_monitor_t * mon_p)
{
    lv_memzero(mon_p, sizeof(lv_mem_monitor_t));
    mon_p->total_size = lv_heap_total;
    mon_p->used_cnt   = (uint32_t)lv_heap_cur_used;
    mon_p->max_used   = (uint32_t)lv_heap_max_used;
    mon_p->free_size  = lv_heap_total > lv_heap_cur_used
                       ? (uint32_t)(lv_heap_total - lv_heap_cur_used) : 0;
}

lv_result_t lv_mem_test_core(void)
{
    return lv_tlsf_check(lv_heap_tlsf) ? LV_RESULT_INVALID : LV_RESULT_OK;
}
