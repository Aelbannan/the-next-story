#include "PowerPC_EABI_Support/MSL_C/MSL_Common/alloc.h"

typedef struct Block {
    struct Block* prev;
    struct Block* next;
    unsigned long max_size;
    unsigned long size;
} Block;

typedef struct SubBlock {
    unsigned long size;
    Block* block;
    struct SubBlock* prev;
    struct SubBlock* next;
} SubBlock;

struct FixSubBlock;

typedef struct FixBlock {
    struct FixBlock* prev_;
    struct FixBlock* next_;
    unsigned long client_size_;
    struct FixSubBlock* start_;
    unsigned long n_allocated_;
} FixBlock;

typedef struct FixSubBlock {
    FixBlock* block_;
    struct FixSubBlock* next_;
} FixSubBlock;

typedef struct FixStart {
    FixBlock* tail_;
    FixBlock* head_;
} FixStart;

typedef struct __mem_pool_obj {
    Block* start_;
    FixStart fix_start[6];
} __mem_pool_obj;

typedef struct __mem_pool {
    void* reserved[14];
} __mem_pool;

typedef signed long tag_word;

typedef struct block_header {
    tag_word tag;
    struct block_header* prev;
    struct block_header* next;
} block_header;

typedef struct list_header {
    block_header* rover;
    block_header header;
} list_header;

typedef struct heap_header {
    struct heap_header* prev;
    struct heap_header* next;
} heap_header;

struct mem_pool_obj;
typedef void* (*sys_alloc_ptr)(unsigned long, struct mem_pool_obj*);
typedef void (*sys_free_ptr)(void*, struct mem_pool_obj*);

typedef struct pool_options {
    sys_alloc_ptr sys_alloc_func;
    sys_free_ptr sys_free_func;
    unsigned long min_heap_size;
    int always_search_first;
} pool_options;

typedef struct mem_pool_obj {
    list_header free_list;
    pool_options options;
    heap_header* heap_list;
    void* userData;

} mem_pool_obj;

//not present in the retail binary (dead-stripped); kept commented out for reference
//mem_pool_obj __malloc_pool;
void Block_link(Block*, SubBlock*);
static SubBlock* SubBlock_merge_prev(SubBlock*, SubBlock**);
static void SubBlock_merge_next(SubBlock*, SubBlock**);

static const unsigned long fix_pool_sizes[] = {4, 12, 20, 36, 52, 68};

#define BLOCK_SIZE_MASK 0xFFFFFFF8 // size field low 3 bits hold flags
#define SubBlock_size(ths) ((ths)->size & BLOCK_SIZE_MASK)
#define SubBlock_block(ths) ((Block*)((unsigned long)((ths)->block) & ~0x1))
#define Block_size(ths) ((ths)->size & BLOCK_SIZE_MASK)
#define Block_start(ths) (*(SubBlock**)((char*)(ths) + Block_size((ths)) - sizeof(unsigned long)))

#define SubBlock_set_free(ths)                                                                                                             \
    unsigned long this_size = SubBlock_size((ths));                                                                                        \
    (ths)->size &= ~0x2;                                                                                                                   \
    *(unsigned long*)((char*)(ths) + this_size) &= ~0x4;                                                                                   \
    *(unsigned long*)((char*)(ths) + this_size - sizeof(unsigned long)) = this_size

#define SubBlock_set_alloc(ths)                                                                                                            \
    unsigned long this_size = SubBlock_size((ths));                                                                                        \
    (ths)->size |= 0x2;                                                                                                                    \
    *(unsigned long*)((char*)(ths) + this_size) |= 0x4

#define SubBlock_is_free(ths) !((ths)->size & 2)
#define SubBlock_is_prev_alloc(ths) ((ths)->size & 4)
#define SubBlock_set_size(ths, sz)                                                                                                         \
    (ths)->size &= ~BLOCK_SIZE_MASK;                                                                                                            \
    (ths)->size |= (sz) & BLOCK_SIZE_MASK;                                                                                                      \
    if(SubBlock_is_free((ths))) *(unsigned long*)((char*)(ths) + (sz) - sizeof(unsigned long)) = (sz)

#define SubBlock_from_pointer(ptr) ((SubBlock*)((char*)(ptr) - 8))
#define FixSubBlock_from_pointer(ptr) ((FixSubBlock*)((char*)(ptr) - 4))

#define FixBlock_client_size(ths) ((ths)->client_size_)
#define FixSubBlock_size(ths) (FixBlock_client_size((ths)->block_))

#define classify(ptr) (*(unsigned long*)((char*)(ptr) - sizeof(unsigned long)) & 1)
#define __msize_inline(ptr)                                                                                                                \
    (!classify(ptr) ? FixSubBlock_size(FixSubBlock_from_pointer(ptr)) : SubBlock_size(SubBlock_from_pointer(ptr)) - 8)

#define Block_empty(ths) (_sb = (SubBlock*)((Block*)(ths) + 1)), SubBlock_is_free(_sb) && SubBlock_size(_sb) == Block_size((ths)) - 24

static void SubBlock_construct(SubBlock* ths, unsigned long size, Block* bp, int prev_alloc, int this_alloc) {
    ths->block = (Block*)((unsigned long)bp | 0x1);
    ths->size = size;

    if(prev_alloc) ths->size |= 0x4;

    if(this_alloc) {
        ths->size |= 0x2;
        *(unsigned long*)((char*)ths + size) |= 0x4;
    } else {
        *(unsigned long*)((char*)ths + size - sizeof(unsigned long)) = size;
    }
}

static SubBlock* SubBlock_split(SubBlock* ths, unsigned long sz) {
    unsigned long origsize = SubBlock_size(ths);
    int isfree = SubBlock_is_free(ths);
    int isprevalloc = SubBlock_is_prev_alloc(ths);
    SubBlock* np = (SubBlock*)((char*)ths + sz);
    Block* bp = SubBlock_block(ths);

    SubBlock_construct(ths, sz, bp, isprevalloc, !isfree);
    SubBlock_construct(np, origsize - sz, bp, !isfree, !isfree);

    if(isfree) {
        np->next = ths->next;
        np->next->prev = np;
        np->prev = ths;
        ths->next = np;
    }

    return np;
}

static void Block_construct(Block* ths, unsigned long size) {
    SubBlock* sb;

    ths->size = size | 3;
    *(unsigned long*)((char*)ths + size - 2 * sizeof(unsigned long)) = ths->size;

    sb = (SubBlock*)((char*)ths + sizeof(Block));
    SubBlock_construct(sb, size - sizeof(Block) - 2 * sizeof(unsigned long), ths, 0, 0);

    ths->max_size = size - sizeof(Block) - 2 * sizeof(unsigned long);
    Block_start(ths) = 0;
    Block_link(ths, sb);
}

static void Block_unlink(Block* ths, SubBlock* sb) {
    SubBlock** st;
    SubBlock_set_alloc(sb);
    st = &Block_start(ths);

    if(*st == sb) *st = sb->next;

    if(*st == sb) {
        *st = 0;
        ths->max_size = 0;
    } else {
        sb->next->prev = sb->prev;
        sb->prev->next = sb->next;
    }
}

static SubBlock* Block_subBlock(Block* ths, unsigned long size, unsigned long* size_received) {
    SubBlock* st;
    SubBlock* sb;
    unsigned long sb_size;
    unsigned long max_size;

    st = Block_start(ths);
    if(st == 0) {
        ths->max_size = 0;
        return 0;
    }

    sb = st;
    sb_size = SubBlock_size(sb);
    max_size = sb_size;

    while(sb_size < size) {
        sb = sb->next;
        sb_size = SubBlock_size(sb);
        if(max_size < sb_size) max_size = sb_size;

        if(sb == st) {
            ths->max_size = max_size;
            if(size_received != 0) *size_received = max_size - 8;
            return 0;
        }
    }

    if(sb_size - size >= 80) SubBlock_split(sb, size);

    Block_start(ths) = sb->next;
    Block_unlink(ths, sb);

    if(size_received != 0) *size_received = SubBlock_size(sb) - 8;
    return sb;
}

void Block_link(Block* ths, SubBlock* sb) {
    SubBlock** st;
    SubBlock_set_free(sb);
    st = &Block_start(ths);

    if(*st != 0) {
        sb->prev = (*st)->prev;
        sb->prev->next = sb;
        sb->next = *st;
        (*st)->prev = sb;
        *st = sb;
        *st = SubBlock_merge_prev(*st, st);
        SubBlock_merge_next(*st, st);
    } else {
        *st = sb;
        sb->prev = sb;
        sb->next = sb;
    }
    if(ths->max_size < SubBlock_size(*st)) ths->max_size = SubBlock_size(*st);
}

static SubBlock* SubBlock_merge_prev(SubBlock* ths, SubBlock** start) {
    unsigned long prevsz;
    SubBlock* p;

    if(!(ths->size & 0x04)) {
        prevsz = *(unsigned long*)((char*)ths - sizeof(unsigned long));
        if(prevsz & 0x2) return ths;
        p = (SubBlock*)((char*)ths - prevsz);
        SubBlock_set_size(p, prevsz + SubBlock_size(ths));

        if(*start == ths) *start = (*start)->next;
        ths->next->prev = ths->prev;
        ths->next->prev->next = ths->next;
        return p;
    }
    return ths;
}

static void SubBlock_merge_next(SubBlock* pBlock, SubBlock** pStart) {
    SubBlock* next_sub_block;
    unsigned long this_cur_size;

    next_sub_block = (SubBlock*)((char*)pBlock + (pBlock->size & BLOCK_SIZE_MASK));

    if(!(next_sub_block->size & 2)) {
        this_cur_size = (pBlock->size & BLOCK_SIZE_MASK) + (next_sub_block->size & BLOCK_SIZE_MASK);

        pBlock->size &= ~BLOCK_SIZE_MASK;
        pBlock->size |= this_cur_size & BLOCK_SIZE_MASK;

        if(!(pBlock->size & 2)) {
            *(unsigned long*)((char*)(pBlock) + (this_cur_size)-4) = (this_cur_size);
        }

        if(!(pBlock->size & 2)) {
            *(unsigned long*)((char*)pBlock + this_cur_size) &= ~4;
        } else {
            *(unsigned long*)((char*)pBlock + this_cur_size) |= 4;
        }

        if(*pStart == next_sub_block) {
            *pStart = (*pStart)->next;
        }

        if(*pStart == next_sub_block) {
            *pStart = 0;
        }

        next_sub_block->next->prev = next_sub_block->prev;
        next_sub_block->prev->next = next_sub_block->next;
    }
}

static Block* __unlink(__mem_pool_obj* pool_obj, Block* bp) {
    Block* result = bp->next;
    if(result == bp) {
        result = 0;
    }

    if(pool_obj->start_ == bp) {
        pool_obj->start_ = result;
    }

    if(result != 0) {
        result->prev = bp->prev;
        result->prev->next = result;
    }

    bp->next = 0;
    bp->prev = 0;
    return result;
}

static inline Block* link_new_block(__mem_pool_obj* pool_obj, unsigned long size) {
    Block* bp;

    size += sizeof(Block) + 2 * sizeof(unsigned long);
    size = (size + 7) & BLOCK_SIZE_MASK;
    if(size < 0x10000) size = 0x10000;

    bp = (Block*)__sys_alloc(size);
    if(bp == 0) return 0;

    Block_construct(bp, size);

    if(pool_obj->start_ != 0) {
        bp->prev = pool_obj->start_->prev;
        bp->prev->next = bp;
        bp->next = pool_obj->start_;
        pool_obj->start_->prev = bp;
        pool_obj->start_ = bp;
    } else {
        pool_obj->start_ = bp;
        bp->prev = bp;
        bp->next = bp;
    }

    return bp;
}

static void* allocate_from_var_pools(__mem_pool_obj* pool_obj, unsigned long size, unsigned long* size_received) {
    Block* bp;
    SubBlock* ptr;

    if(size_received != 0) *size_received = 0;

    size += 8;
    size = (size + 7) & BLOCK_SIZE_MASK;
    if(size < 80) size = 80;

    bp = pool_obj->start_ != 0 ? pool_obj->start_ : link_new_block(pool_obj, size);
    if(bp == 0) return 0;

    for(;;) {
        if(size <= bp->max_size) {
            ptr = Block_subBlock(bp, size, size_received);
            if(ptr != 0) {
                pool_obj->start_ = bp;
                break;
            }
        }
        bp = bp->next;
        if(bp == pool_obj->start_) {
            bp = link_new_block(pool_obj, size);
            if(bp == 0) return 0;
            ptr = Block_subBlock(bp, size, size_received);
            break;
        }
    }

    return (char*)ptr + 8;
}

static void* soft_allocate_from_var_pools(__mem_pool_obj* pool_obj, unsigned long size, unsigned long* size_received) {
    Block* bp;
    SubBlock* ptr;

    size += 8;
    size = (size + 7) & BLOCK_SIZE_MASK;
    if(size < 80) size = 80;

    *size_received = 0;

    bp = pool_obj->start_;
    if(bp == 0) return 0;

    for(;;) {
        if(size <= bp->max_size) {
            ptr = Block_subBlock(bp, size, 0);
            if(ptr != 0) {
                pool_obj->start_ = bp;
                break;
            }
        }
        if(bp->max_size > 8 && *size_received < bp->max_size - 8) *size_received = bp->max_size - 8;
        bp = bp->next;
        if(bp == pool_obj->start_) return 0;
    }

    return (char*)ptr + 8;
}

static void deallocate_from_var_pools(__mem_pool_obj* pool_obj, void* ptr) {
    SubBlock* sb = SubBlock_from_pointer(ptr);
    SubBlock* _sb;

    Block* bp = SubBlock_block(sb);
    Block_link(bp, sb);

    if(Block_empty(bp)) {
        __unlink(pool_obj, bp);
        __sys_free(bp);
    }
}

static void FixBlock_construct(FixBlock* ths, FixBlock* prev, FixBlock* next, unsigned long index, FixSubBlock* chunk,
                               unsigned long chunk_size) {
    unsigned long fixSubBlock_size;
    unsigned long n;
    unsigned long i;
    char* p;

    ths->prev_ = prev;
    ths->next_ = next;
    prev->next_ = ths;
    next->prev_ = ths;
    ths->client_size_ = fix_pool_sizes[index];

    fixSubBlock_size = fix_pool_sizes[index] + sizeof(unsigned long);
    n = chunk_size / fixSubBlock_size;
    p = (char*)chunk;

    for(i = 0; i < n - 1; i++) {
        char* np = p + fixSubBlock_size;
        ((FixSubBlock*)p)->block_ = ths;
        ((FixSubBlock*)p)->next_ = (FixSubBlock*)np;
        p = np;
    }

    ((FixSubBlock*)p)->block_ = ths;
    ((FixSubBlock*)p)->next_ = 0;
    ths->start_ = chunk;
    ths->n_allocated_ = 0;
}

static inline void __init_pool_obj(__mem_pool* pool_obj) {
    memset(pool_obj, 0, sizeof(__mem_pool_obj));
}

static __mem_pool* get_malloc_pool(void) {
    static __mem_pool protopool;
    static unsigned char init = 0;
    if(!init) {
        __init_pool_obj(&protopool);
        init = 1;
    }

    return &protopool;
}

static void* allocate_from_fixed_pools(__mem_pool_obj* pool_obj, unsigned long size, unsigned long* size_received) {
    unsigned long i = 0;
    FixSubBlock* p;
    FixStart* fs;

    while(size > fix_pool_sizes[i]) {
        ++i;
    }

    fs = &pool_obj->fix_start[i];

    if(fs->head_ == 0 || fs->head_->start_ == 0) {
        FixBlock* b;
        unsigned long max_free;
        unsigned long size_avail;
        unsigned long n = (0x1000 - sizeof(FixBlock)) / (fix_pool_sizes[i] + sizeof(unsigned long));
        unsigned long save_n;
        unsigned long chunk_size;

        if(n > 256) n = 256;
        save_n = n;

        while(n >= 10) {
            b = (FixBlock*)soft_allocate_from_var_pools(
                pool_obj, n * (fix_pool_sizes[i] + sizeof(unsigned long)) + sizeof(FixBlock), &max_free);
            if(b != 0) break;

            if(max_free > sizeof(FixBlock)) {
                n = (max_free - sizeof(FixBlock)) / (fix_pool_sizes[i] + sizeof(unsigned long));
            } else {
                n = 0;
            }
        }

        if(b == 0) {
            n = save_n;
            for(;;) {
                b = (FixBlock*)allocate_from_var_pools(
                    pool_obj, n * (fix_pool_sizes[i] + sizeof(unsigned long)) + sizeof(FixBlock), &size_avail);
                if(b != 0) break;
                n = size_avail / (fix_pool_sizes[i] + sizeof(unsigned long) + sizeof(FixBlock));

                if(n < 10) {
                    if(size_received != 0) *size_received = 0;
                    return 0;
                }
            }
        }

        chunk_size = __msize_inline(b);

        if(fs->head_ == 0) {
            fs->head_ = b;
            fs->tail_ = b;
        }

        FixBlock_construct(b, fs->tail_, fs->head_, i, (FixSubBlock*)(b + 1), chunk_size - sizeof(FixBlock));
        fs->head_ = b;
    }

    p = fs->head_->start_;
    fs->head_->start_ = p->next_;
    ++fs->head_->n_allocated_;

    if(fs->head_->start_ == 0) {
        fs->head_ = fs->head_->next_;
        fs->tail_ = fs->tail_->next_;
    }

    if(size_received != 0) *size_received = fix_pool_sizes[i];

    return (char*)p + sizeof(unsigned long);
}

void deallocate_from_fixed_pools(__mem_pool_obj* pool_obj, void* ptr, unsigned long size) {
    unsigned long i = 0;
    FixSubBlock* p;
    FixBlock* b;
    FixStart* fs;

    while(size > fix_pool_sizes[i]) {
        ++i;
    }

    fs = &pool_obj->fix_start[i];
    p = FixSubBlock_from_pointer(ptr);
    b = p->block_;

    if(b->start_ == 0 && fs->head_ != b) {
        if(fs->tail_ == b) {
            fs->head_ = fs->head_->prev_;
            fs->tail_ = fs->tail_->prev_;
        } else {
            b->prev_->next_ = b->next_;
            b->next_->prev_ = b->prev_;
            b->next_ = fs->head_;
            b->prev_ = b->next_->prev_;
            b->prev_->next_ = b;
            b->next_->prev_ = b;
            fs->head_ = b;
        }
    }

    p->next_ = b->start_;
    b->start_ = p;

    if(--b->n_allocated_ == 0) {
        if(fs->head_ == b) {
            fs->head_ = b->next_;
        }

        if(fs->tail_ == b) {
            fs->tail_ = b->prev_;
        }

        b->prev_->next_ = b->next_;
        b->next_->prev_ = b->prev_;

        if(fs->head_ == b) {
            fs->head_ = 0;
        }

        if(fs->tail_ == b) {
            fs->tail_ = 0;
        }

        deallocate_from_var_pools(pool_obj, b);
    }
}

static int __pool_allocate_resize(__mem_pool* pool, void* ptr, unsigned long size, unsigned long* size_received) {
    unsigned long origsize = __msize_inline(ptr);

    if(size == origsize) {
        if(size_received != 0) *size_received = origsize;
        return 1;
    }

    if(classify(ptr)) {
        unsigned long new_size;
        SubBlock* sb;
        SubBlock* next;
        unsigned long sb_size;

        if(size > 0xFFFFFF7F) size = 0xFFFFFF7F;

        new_size = (size + 8 + 7) & BLOCK_SIZE_MASK;
        if(new_size < 80) new_size = 80;

        sb = SubBlock_from_pointer(ptr);
        sb_size = origsize + 8;
        next = (SubBlock*)((char*)sb + sb_size);

        if(SubBlock_is_free(next) && new_size <= sb_size + SubBlock_size(next)) {
            Block* bp = SubBlock_block(sb);
            SubBlock_merge_next(sb, &Block_start(bp));
            sb_size = SubBlock_size(sb);
        }

        if(sb_size >= new_size + 80) {
            SubBlock* np = SubBlock_split(sb, new_size);
            Block_link(SubBlock_block(sb), np);
            sb_size = SubBlock_size(sb);
        }

        if(size_received != 0) *size_received = sb_size - 8;

        if(size > origsize) {
            if(size_received != 0 && size > sb_size - 8 && SubBlock_is_free(next)) {
                *size_received += SubBlock_size(next);
            }
            return size <= sb_size - 8;
        }
        return sb_size - 8 < origsize;
    }

    if(size_received != 0) *size_received = origsize;
    return 0;
}

static inline void* __pool_alloc(__mem_pool* pool, unsigned long size) {
    __mem_pool_obj* pool_obj = (__mem_pool_obj*)pool;

    if(size > 0xFFFFFFCF) return 0;

    if(size <= 68) {
        return allocate_from_fixed_pools(pool_obj, size, 0);
    } else {
        return allocate_from_var_pools(pool_obj, size, 0);
    }
}

static inline void __pool_free(__mem_pool* pool, void* ptr) {
    __mem_pool_obj* pool_obj;
    unsigned long size;

    if(ptr == 0) {
        return;
    }

    pool_obj = (__mem_pool_obj*)pool;
    size = __msize_inline(ptr);

    if(size <= 68) {
        deallocate_from_fixed_pools(pool_obj, ptr, size);
    } else {
        deallocate_from_var_pools(pool_obj, ptr);
    }
}

static inline void* __pool_realloc(__mem_pool* pool, void* ptr, unsigned long size) {
    void* new_ptr;
    unsigned long origsize;

    if(ptr == 0) return __pool_alloc(pool, size);

    if(size == 0) {
        __pool_free(pool, ptr);
        return 0;
    }

    origsize = __msize_inline(ptr);
    if(__pool_allocate_resize(pool, ptr, size, 0) || size <= origsize) return ptr;

    new_ptr = __pool_alloc(pool, size);
    if(new_ptr != 0) {
        memcpy(new_ptr, ptr, origsize);
        __pool_free(pool, ptr);
    }
    return new_ptr;
}

static inline void* __pool_alloc_clear(__mem_pool* pool, unsigned long size) {
    void* ptr = __pool_alloc(pool, size);

    if(ptr != 0) memset(ptr, 0, size);
    return ptr;
}

void* malloc(size_t size) {
    if(size > 0) return __pool_alloc(get_malloc_pool(), size);
    return 0;
}

void free(void* ptr) {
    __pool_free(get_malloc_pool(), ptr);
}

void* realloc(void* ptr, size_t size) {
    return __pool_realloc(get_malloc_pool(), ptr, size);
}

void* calloc(size_t count, size_t size) {
    return __pool_alloc_clear(get_malloc_pool(), size * count);
}
