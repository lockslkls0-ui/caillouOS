/* mm/heap.c - Allocateur freestanding kmalloc / kfree (2 Mo) */
#include "types.h"

#define HEAP_SIZE (2U * 1024U * 1024U)
typedef struct heap_block { size_t size; int free; struct heap_block* next; } heap_block_t;

static uint8_t heap_buf[HEAP_SIZE] __attribute__((aligned(16)));
static heap_block_t* heap_head = NULL;

static int ptr_in_heap(const void* p) {
    uint32_t addr = (uint32_t)p;
    uint32_t start = (uint32_t)heap_buf;
    uint32_t end = start + HEAP_SIZE;
    return (addr >= start && addr < end);
}

void heap_init(void) {
    heap_head = (heap_block_t*)heap_buf;
    heap_head->size = HEAP_SIZE - sizeof(heap_block_t);
    heap_head->free = 1;
    heap_head->next = NULL;
}

void* kmalloc(size_t size) {
    if (size == 0 || size > HEAP_SIZE - sizeof(heap_block_t) - 16U) return NULL;
    size = (size + 15U) & ~15U;
    for (heap_block_t* cur = heap_head; cur && ptr_in_heap(cur); cur = cur->next) {
        if (cur->free && cur->size >= size) {
            if (cur->size >= size + sizeof(heap_block_t) + 16U) {
                heap_block_t* s = (heap_block_t*)((uint8_t*)cur + sizeof(heap_block_t) + size);
                if (!ptr_in_heap(s)) return NULL;
                s->size = cur->size - size - sizeof(heap_block_t);
                s->free = 1; s->next = cur->next;
                cur->size = size; cur->next = s;
            }
            cur->free = 0;
            return (void*)((uint8_t*)cur + sizeof(heap_block_t));
        }
    }
    return NULL;
}

void kfree(void* ptr) {
    if (!ptr) return;
    heap_block_t* blk = (heap_block_t*)((uint8_t*)ptr - sizeof(heap_block_t));
    if (!ptr_in_heap(blk) || blk->free) return;
    blk->free = 1;
    for (heap_block_t* c = heap_head; c && c->next; ) {
        if (!ptr_in_heap(c->next)) { c->next = NULL; break; }
        if (c->free && c->next->free) {
            c->size += sizeof(heap_block_t) + c->next->size;
            c->next = c->next->next;
        } else {
            c = c->next;
        }
    }
}

size_t heap_used_bytes(void) {
    size_t u = 0;
    for (heap_block_t* c = heap_head; c && ptr_in_heap(c); c = c->next) {
        if (!c->free) u += c->size;
    }
    return u;
}
