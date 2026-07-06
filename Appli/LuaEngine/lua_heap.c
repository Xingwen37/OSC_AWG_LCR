#include "lua_heap.h"

#include <stdint.h>
#include <string.h>

typedef void *lv_tlsf_t;
extern lv_tlsf_t lv_tlsf_create_with_pool(void *mem, size_t bytes);
extern void *lv_tlsf_malloc(lv_tlsf_t tlsf, size_t bytes);
extern void *lv_tlsf_realloc(lv_tlsf_t tlsf, void *ptr, size_t size);
extern size_t lv_tlsf_free(lv_tlsf_t tlsf, const void *ptr);
extern size_t lv_tlsf_block_size(void *ptr);
extern int lv_tlsf_check(lv_tlsf_t tlsf);

extern uint8_t _lua_heap_start[];
extern uint8_t _lua_heap_end[];

static lv_tlsf_t s_lua_tlsf;
static size_t s_lua_heap_total;
static size_t s_lua_heap_used;
static size_t s_lua_heap_max_used;

void lua_heap_init(void)
{
    s_lua_heap_total = (size_t)(_lua_heap_end - _lua_heap_start);
    memset(_lua_heap_start, 0, s_lua_heap_total);
    s_lua_tlsf = lv_tlsf_create_with_pool(_lua_heap_start, s_lua_heap_total);
    s_lua_heap_used = 0U;
    s_lua_heap_max_used = 0U;
}

void *lua_heap_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
    (void)ud;
    (void)osize;

    if (s_lua_tlsf == NULL) {
        return NULL;
    }

    if (nsize == 0U) {
        if (ptr != NULL) {
            size_t old_block = lv_tlsf_block_size(ptr);
            lv_tlsf_free(s_lua_tlsf, ptr);
            s_lua_heap_used -= old_block;
        }
        return NULL;
    }

    if (ptr == NULL) {
        void *new_ptr = lv_tlsf_malloc(s_lua_tlsf, nsize);
        if (new_ptr != NULL) {
            s_lua_heap_used += lv_tlsf_block_size(new_ptr);
            if (s_lua_heap_used > s_lua_heap_max_used) {
                s_lua_heap_max_used = s_lua_heap_used;
            }
        }
        return new_ptr;
    }

    size_t old_block = lv_tlsf_block_size(ptr);
    void *new_ptr = lv_tlsf_realloc(s_lua_tlsf, ptr, nsize);
    if (new_ptr != NULL) {
        s_lua_heap_used -= old_block;
        s_lua_heap_used += lv_tlsf_block_size(new_ptr);
        if (s_lua_heap_used > s_lua_heap_max_used) {
            s_lua_heap_max_used = s_lua_heap_used;
        }
    }
    return new_ptr;
}

size_t lua_heap_total(void)
{
    return s_lua_heap_total;
}

size_t lua_heap_used(void)
{
    return s_lua_heap_used;
}

size_t lua_heap_free(void)
{
    return (s_lua_heap_total > s_lua_heap_used) ? (s_lua_heap_total - s_lua_heap_used) : 0U;
}

size_t lua_heap_max_used(void)
{
    return s_lua_heap_max_used;
}

int lua_heap_check(void)
{
    return (s_lua_tlsf == NULL) ? -1 : lv_tlsf_check(s_lua_tlsf);
}
