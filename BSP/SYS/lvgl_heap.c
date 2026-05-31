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
 */

#include "lvgl.h"

/* lv_tlsf.h forward-declares its API but is gated under LV_USE_STDLIB_MALLOC
 * == LV_STDLIB_BUILTIN, so we can't include it directly. The functions
 * themselves are still compiled (lv_tlsf.c is unconditional), so just declare
 * the bits we need here. Signatures must match lv_tlsf.h exactly. */
typedef void * lv_tlsf_t;
typedef void * lv_pool_t;
extern lv_tlsf_t lv_tlsf_create_with_pool(void * mem, size_t bytes);
extern void      lv_tlsf_destroy(lv_tlsf_t tlsf);
extern void *    lv_tlsf_malloc(lv_tlsf_t tlsf, size_t bytes);
extern void *    lv_tlsf_realloc(lv_tlsf_t tlsf, void * ptr, size_t size);
extern void      lv_tlsf_free(lv_tlsf_t tlsf, void * ptr);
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
        lv_heap_cur_used += size;
        if (lv_heap_cur_used > lv_heap_max_used) lv_heap_max_used = lv_heap_cur_used;
    }
    return p;
}

void * lv_realloc_core(void * p, size_t new_size)
{
    return lv_tlsf_realloc(lv_heap_tlsf, p, new_size);
}

void lv_free_core(void * p)
{
    lv_tlsf_free(lv_heap_tlsf, p);
}

void lv_mem_monitor_core(lv_mem_monitor_t * mon_p)
{
    /* Best-effort: TLSF doesn't expose total free in O(1); report what we
     * track. cur_used/max_used grow on malloc but we don't subtract on free
     * (TLSF doesn't tell us the freed block size cheaply), so cur_used is
     * an upper bound. Good enough for "is heap getting near full" telemetry. */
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
