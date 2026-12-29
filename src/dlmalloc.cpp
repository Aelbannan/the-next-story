/*
 * Doug Lea's malloc, version 2.8.3 (public domain). The layout of malloc_state (magic at 0x20, smallbins at 0x24, treebins at
 * 0x12C, no release_checks) and of malloc_params identify the version.
 *
 * The game has it configured with ONLY_MSPACES 1, HAVE_MMAP 0, HAVE_MORECORE 0, USE_LOCKS 0, FOOTERS 0, INSECURE 0 and
 * PROCEED_ON_ERROR 0. Code that the preprocessor removes in that configuration, the assertions of DEBUG and the public
 * functions that the linker removed because nothing calls them are left out.
 */

#include "dlmalloc.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#define ONLY_MSPACES 1
#define HAVE_MMAP 0
#define HAVE_MORECORE 0
#define MORECORE_CONTIGUOUS 0
#define ABORT abort()
#define MALLOC_FAILURE_ACTION errno = ENOMEM;

#define MALLOC_ALIGNMENT ((size_t)8U)
#define DEFAULT_GRANULARITY ((size_t)64U * (size_t)1024U)
#define DEFAULT_TRIM_THRESHOLD ((size_t)2U * (size_t)1024U * (size_t)1024U)
#define DEFAULT_MMAP_THRESHOLD MAX_SIZE_T
#define malloc_getpagesize ((size_t)4096U)

/* ------------------- size_t and alignment properties -------------------- */

/* The byte and bit size of a size_t */
#define SIZE_T_SIZE (sizeof(size_t))
#define SIZE_T_BITSIZE (sizeof(size_t) << 3)

/* Some constants coerced to size_t */
#define SIZE_T_ZERO ((size_t)0)
#define SIZE_T_ONE ((size_t)1)
#define SIZE_T_TWO ((size_t)2)
#define TWO_SIZE_T_SIZES (SIZE_T_SIZE << 1)
#define FOUR_SIZE_T_SIZES (SIZE_T_SIZE << 2)
#define SIX_SIZE_T_SIZES (FOUR_SIZE_T_SIZES + TWO_SIZE_T_SIZES)
#define MAX_SIZE_T (~(size_t)0)
#define HALF_MAX_SIZE_T (MAX_SIZE_T / 2U)

/* The bit mask value corresponding to MALLOC_ALIGNMENT */
#define CHUNK_ALIGN_MASK (MALLOC_ALIGNMENT - SIZE_T_ONE)

/* the number of bytes to offset an address to align it */
#define align_offset(A)                         \
    ((((size_t)(A)&CHUNK_ALIGN_MASK) == 0) ? 0  \
                                           : ((MALLOC_ALIGNMENT - ((size_t)(A)&CHUNK_ALIGN_MASK)) & CHUNK_ALIGN_MASK))

/* -------------------------- MMAP preliminaries ------------------------- */

/* MORECORE and MMAP must return MFAIL on failure */
#define MFAIL ((void*)(MAX_SIZE_T))
#define CMFAIL ((char*)(MFAIL)) /* defined for convenience */

/* Without mmap the bits are 0 and the calls always fail. */
#define IS_MMAPPED_BIT (SIZE_T_ZERO)
#define USE_MMAP_BIT (SIZE_T_ZERO)
#define CALL_MMAP(s) MFAIL
#define CALL_MUNMAP(a, s) (-1)
#define DIRECT_MMAP(s) MFAIL
#define CALL_MREMAP(addr, osz, nsz, mv) MFAIL
#define CALL_MORECORE(S) MFAIL

/* segment bit set in create_mspace_with_base */
#define EXTERN_BIT (8U)

/* --------------------------- Lock preliminaries ------------------------ */

#define USE_LOCK_BIT (0U)
#define PREACTION(M) (0)
#define POSTACTION(M)

/* -----------------------  Chunk representations ------------------------ */

struct malloc_chunk {
    size_t prev_foot;        /* Size of previous chunk (if free).  */
    size_t head;             /* Size and inuse bits. */
    struct malloc_chunk* fd; /* double links -- used only if free. */
    struct malloc_chunk* bk;
};

typedef struct malloc_chunk mchunk;
typedef struct malloc_chunk* mchunkptr;
typedef struct malloc_chunk* sbinptr; /* The type of bins of chunks */
typedef unsigned int bindex_t;        /* Described below */
typedef unsigned int binmap_t;        /* Described below */
typedef unsigned int flag_t;          /* The type of various bit flag sets */

/* ------------------- Chunks sizes and alignments ----------------------- */

#define MCHUNK_SIZE (sizeof(mchunk))
#define CHUNK_OVERHEAD (SIZE_T_SIZE)
/* MMapped chunks need a second word of overhead ... */
#define MMAP_CHUNK_OVERHEAD (TWO_SIZE_T_SIZES)
/* ... and additional padding for fake next-chunk at foot */
#define MMAP_FOOT_PAD (FOUR_SIZE_T_SIZES)

/* The smallest size we can malloc is an aligned minimal chunk */
#define MIN_CHUNK_SIZE ((MCHUNK_SIZE + CHUNK_ALIGN_MASK) & ~CHUNK_ALIGN_MASK)

/* conversion from malloc headers to user pointers, and back */
#define chunk2mem(p) ((void*)((char*)(p) + TWO_SIZE_T_SIZES))
#define mem2chunk(mem) ((mchunkptr)((char*)(mem)-TWO_SIZE_T_SIZES))
/* chunk associated with aligned address A */
#define align_as_chunk(A) (mchunkptr)((A) + align_offset(chunk2mem(A)))

/* Bounds on request (not chunk) sizes. */
#define MAX_REQUEST ((-MIN_CHUNK_SIZE) << 2)
#define MIN_REQUEST (MIN_CHUNK_SIZE - CHUNK_OVERHEAD - SIZE_T_ONE)

/* pad request bytes into a usable size */
#define pad_request(req) (((req) + CHUNK_OVERHEAD + CHUNK_ALIGN_MASK) & ~CHUNK_ALIGN_MASK)

/* pad request, checking for minimum (but not maximum) */
#define request2size(req) (((req) < MIN_REQUEST) ? MIN_CHUNK_SIZE : pad_request(req))

/* ------------------ Operations on head and foot fields ----------------- */

#define PINUSE_BIT (SIZE_T_ONE)
#define CINUSE_BIT (SIZE_T_TWO)
#define INUSE_BITS (PINUSE_BIT | CINUSE_BIT)

/* Head value for fenceposts */
#define FENCEPOST_HEAD (INUSE_BITS | SIZE_T_SIZE)

/* extraction of fields from head words */
#define cinuse(p) ((p)->head & CINUSE_BIT)
#define pinuse(p) ((p)->head & PINUSE_BIT)
#define chunksize(p) ((p)->head & ~(INUSE_BITS))

#define clear_pinuse(p) ((p)->head &= ~PINUSE_BIT)

/* Treat space at ptr +/- offset as a chunk */
#define chunk_plus_offset(p, s) ((mchunkptr)(((char*)(p)) + (s)))
#define chunk_minus_offset(p, s) ((mchunkptr)(((char*)(p)) - (s)))

/* Ptr to next physical malloc_chunk. */
#define next_chunk(p) ((mchunkptr)(((char*)(p)) + ((p)->head & ~INUSE_BITS)))

/* Set size at footer */
#define set_foot(p, s) (((mchunkptr)((char*)(p) + (s)))->prev_foot = (s))

/* Set size, pinuse bit, and foot */
#define set_size_and_pinuse_of_free_chunk(p, s) ((p)->head = (s | PINUSE_BIT), set_foot(p, s))

/* Set size, pinuse bit, foot, and clear next pinuse */
#define set_free_with_pinuse(p, s, n) (clear_pinuse(n), set_size_and_pinuse_of_free_chunk(p, s))

#define is_mmapped(p) (!((p)->head & PINUSE_BIT) && ((p)->prev_foot & IS_MMAPPED_BIT))

/* ---------------------- Overlaid data structures ----------------------- */

struct malloc_tree_chunk {
    /* The first four fields must be compatible with malloc_chunk */
    size_t prev_foot;
    size_t head;
    struct malloc_tree_chunk* fd;
    struct malloc_tree_chunk* bk;

    struct malloc_tree_chunk* child[2];
    struct malloc_tree_chunk* parent;
    bindex_t index;
};

typedef struct malloc_tree_chunk tchunk;
typedef struct malloc_tree_chunk* tchunkptr;
typedef struct malloc_tree_chunk* tbinptr; /* The type of bins of trees */

/* A little helper macro for trees */
#define leftmost_child(t) ((t)->child[0] != 0 ? (t)->child[0] : (t)->child[1])

/* ----------------------------- Segments -------------------------------- */

struct malloc_segment {
    char* base;                  /* base address */
    size_t size;                 /* allocated size */
    struct malloc_segment* next; /* ptr to next segment */
    flag_t sflags;               /* mmap and extern flag */
};

#define is_mmapped_segment(S) ((S)->sflags & IS_MMAPPED_BIT)
#define is_extern_segment(S) ((S)->sflags & EXTERN_BIT)

typedef struct malloc_segment msegment;
typedef struct malloc_segment* msegmentptr;

/* ---------------------------- malloc_state ----------------------------- */

/* Bin types, widths and sizes */
#define NSMALLBINS (32U)
#define NTREEBINS (32U)
#define SMALLBIN_SHIFT (3U)
#define TREEBIN_SHIFT (8U)
#define MIN_LARGE_SIZE (SIZE_T_ONE << TREEBIN_SHIFT)
#define MAX_SMALL_SIZE (MIN_LARGE_SIZE - SIZE_T_ONE)
#define MAX_SMALL_REQUEST (MAX_SMALL_SIZE - CHUNK_ALIGN_MASK - CHUNK_OVERHEAD)

struct malloc_state {
    binmap_t smallmap;                       /* +0x000 */
    binmap_t treemap;                        /* +0x004 */
    size_t dvsize;                           /* +0x008 */
    size_t topsize;                          /* +0x00C */
    char* least_addr;                        /* +0x010 */
    mchunkptr dv;                            /* +0x014 */
    mchunkptr top;                           /* +0x018 */
    size_t trim_check;                       /* +0x01C */
    size_t magic;                            /* +0x020 */
    mchunkptr smallbins[(NSMALLBINS + 1) * 2]; /* +0x024 */
    tbinptr treebins[NTREEBINS];             /* +0x12C */
    size_t footprint;                        /* +0x1AC */
    size_t max_footprint;                    /* +0x1B0 */
    flag_t mflags;                           /* +0x1B4 */
    msegment seg;                            /* +0x1B8 */
};

typedef struct malloc_state* mstate;

/* ------------- Global malloc_state and malloc_params ------------------- */

struct malloc_params {
    size_t magic;
    size_t page_size;
    size_t granularity;
    size_t mmap_threshold;
    size_t trim_threshold;
    flag_t default_mflags;
};

static struct malloc_params mparams;

/* The global malloc_state used for all non-"mspace" calls */
static struct malloc_state _gm_;
#define gm (&_gm_)

#define is_global(M) ((M) == &_gm_)
#define is_initialized(M) ((M)->top != 0)

/* -------------------------- system alloc setup ------------------------- */

/* Operations on mflags */
#define use_mmap(M) ((M)->mflags & USE_MMAP_BIT)
#define use_noncontiguous(M) ((M)->mflags & USE_NONCONTIGUOUS_BIT)
#define USE_NONCONTIGUOUS_BIT (4U)
#define disable_contiguous(M) ((M)->mflags |= USE_NONCONTIGUOUS_BIT)
#define set_lock(M, L) ((M)->mflags = (L) ? ((M)->mflags | USE_LOCK_BIT) : ((M)->mflags & ~USE_LOCK_BIT))

/* page-align a size */
#define page_align(S) (((S) + (mparams.page_size)) & ~(mparams.page_size - SIZE_T_ONE))

/* granularity-align a size */
#define granularity_align(S) (((S) + (mparams.granularity)) & ~(mparams.granularity - SIZE_T_ONE))

#define is_page_aligned(S) (((size_t)(S) & (mparams.page_size - SIZE_T_ONE)) == 0)

/*  True if segment S holds address A */
#define segment_holds(S, A) ((char*)(A) >= S->base && (char*)(A) < S->base + S->size)

/* Return segment holding given address */
static msegmentptr segment_holding(mstate m, char* addr) {
    msegmentptr sp = &m->seg;
    for (;;) {
        if (addr >= sp->base && addr < sp->base + sp->size) {
            return sp;
        }
        if ((sp = sp->next) == 0) {
            return 0;
        }
    }
}

/* Return true if segment contains a segment link */
static int has_segment_link(mstate m, msegmentptr ss) {
    msegmentptr sp = &m->seg;
    for (;;) {
        if ((char*)sp >= ss->base && (char*)sp < ss->base + ss->size) {
            return 1;
        }
        if ((sp = sp->next) == 0) {
            return 0;
        }
    }
}

#define should_trim(M, s) ((s) > (M)->trim_check)

/* The size needed for the header of the top chunk and for the record of a segment at its end */
#define TOP_FOOT_SIZE (align_offset(chunk2mem(0)) + pad_request(sizeof(struct malloc_segment)) + MIN_CHUNK_SIZE)

/* ---------------------------- Indexing Bins ---------------------------- */

#define is_small(s) (((s) >> SMALLBIN_SHIFT) < NSMALLBINS)
#define small_index(s) ((s) >> SMALLBIN_SHIFT)
#define small_index2size(i) ((i) << SMALLBIN_SHIFT)

/* addressing by index. See above about smallbin repositioning */
#define smallbin_at(M, i) ((sbinptr)((char*)&((M)->smallbins[(i) << 1])))
#define treebin_at(M, i) (&((M)->treebins[i]))

/* assign tree index for size S to variable I */
#define compute_tree_index(S, I)                               \
{                                                              \
    size_t X = S >> TREEBIN_SHIFT;                             \
    if (X == 0) {                                              \
        I = 0;                                                 \
    } else if (X > 0xFFFF) {                                   \
        I = NTREEBINS - 1;                                     \
    } else {                                                   \
        unsigned int Y = (unsigned int)X;                      \
        unsigned int N = ((Y - 0x100) >> 16) & 8;              \
        unsigned int K = (((Y <<= N) - 0x1000) >> 16) & 4;     \
        N += K;                                                \
        N += K = (((Y <<= K) - 0x4000) >> 16) & 2;             \
        K = 14 - N + ((Y <<= K) >> 15);                        \
        I = (K << 1) + ((S >> (K + (TREEBIN_SHIFT - 1)) & 1)); \
    }                                                          \
}

/* Shift placing maximum resolved bit in a treebin at i as sign bit */
#define leftshift_for_tree_index(i) \
    ((i == NTREEBINS - 1) ? 0 : ((SIZE_T_BITSIZE - SIZE_T_ONE) - (((i) >> 1) + TREEBIN_SHIFT - 2)))

/* ------------------------ Operations on bin maps ----------------------- */

/* bit corresponding to given index */
#define idx2bit(i) ((binmap_t)(1) << (i))

/* Mark/Clear bits with given index */
#define mark_smallmap(M, i) ((M)->smallmap |= idx2bit(i))
#define clear_smallmap(M, i) ((M)->smallmap &= ~idx2bit(i))
#define smallmap_is_marked(M, i) ((M)->smallmap & idx2bit(i))

#define mark_treemap(M, i) ((M)->treemap |= idx2bit(i))
#define clear_treemap(M, i) ((M)->treemap &= ~idx2bit(i))
#define treemap_is_marked(M, i) ((M)->treemap & idx2bit(i))

/* index corresponding to given bit */
#define compute_bit2idx(X, I)            \
{                                        \
    unsigned int Y = X - 1;              \
    unsigned int K = Y >> (16 - 4) & 16; \
    unsigned int N = K;                  \
    Y >>= K;                             \
    N += K = Y >> (8 - 3) & 8;           \
    Y >>= K;                             \
    N += K = Y >> (4 - 2) & 4;           \
    Y >>= K;                             \
    N += K = Y >> (2 - 1) & 2;           \
    Y >>= K;                             \
    N += K = Y >> (1 - 0) & 1;           \
    Y >>= K;                             \
    I = (bindex_t)(N + Y);               \
}

/* isolate the least set bit of a bitmap */
#define least_bit(x) ((x) & -(x))

/* mask with all bits to left of least bit of x on */
#define left_bits(x) ((x << 1) | -(x << 1))

/* ----------------------- Runtime Check Support ------------------------- */

/* Check if address a is at least as high as any from MORECORE or MMAP */
#define ok_address(M, a) ((char*)(a) >= (M)->least_addr)
/* Check if address of next chunk n is higher than base chunk p */
#define ok_next(p, n) ((char*)(p) < (char*)(n))
/* Check if p has its cinuse bit on */
#define ok_cinuse(p) cinuse(p)
/* Check if p has its pinuse bit on */
#define ok_pinuse(p) pinuse(p)

/* Check if (alleged) mstate m has expected magic field: only with FOOTERS */
#define ok_magic(M) (1)

#define RTCHECK(e) (e)

/* Error handling */
#define CORRUPTION_ERROR_ACTION(m) ABORT
#define USAGE_ERROR_ACTION(m, p) ABORT

/* Set cinuse bit and pinuse bit of next chunk */
#define set_inuse(M, p, s) \
    ((p)->head = (((p)->head & PINUSE_BIT) | s | CINUSE_BIT), ((mchunkptr)(((char*)(p)) + (s)))->head |= PINUSE_BIT)

/* Set cinuse and pinuse of this chunk and pinuse of next chunk */
#define set_inuse_and_pinuse(M, p, s) \
    ((p)->head = (s | PINUSE_BIT | CINUSE_BIT), ((mchunkptr)(((char*)(p)) + (s)))->head |= PINUSE_BIT)

/* Set size, cinuse and pinuse bit of this chunk */
#define set_size_and_pinuse_of_inuse_chunk(M, p, s) ((p)->head = (s | PINUSE_BIT | CINUSE_BIT))

/* ---------------------------- setting mparams -------------------------- */

/* Initialize mparams */
static int init_mparams(void) {
    if (mparams.page_size == 0) {
        size_t s;

        mparams.mmap_threshold = DEFAULT_MMAP_THRESHOLD;
        mparams.trim_threshold = DEFAULT_TRIM_THRESHOLD;
        mparams.default_mflags = USE_LOCK_BIT | USE_MMAP_BIT | USE_NONCONTIGUOUS_BIT;

        s = (size_t)0x58585858U;
        if (mparams.magic == 0) {
            mparams.magic = s;
            /* Set up lock for main malloc area */
            gm->mflags = mparams.default_mflags;
        }

        mparams.page_size = malloc_getpagesize;
        mparams.granularity = ((DEFAULT_GRANULARITY != 0) ? DEFAULT_GRANULARITY : mparams.page_size);

        /* Sanity-check configuration:
           size_t must be unsigned and as wide as pointer type.
           ints must be at least 4 bytes.
           alignment must be at least 8.
           Alignment, min chunk size, and page size must all be powers of 2.
        */
        if ((sizeof(size_t) != sizeof(char*)) || (MAX_SIZE_T < MIN_CHUNK_SIZE) || (sizeof(int) < 4) ||
            (MALLOC_ALIGNMENT < (size_t)8U) || ((MALLOC_ALIGNMENT & (MALLOC_ALIGNMENT - SIZE_T_ONE)) != 0) ||
            ((MCHUNK_SIZE & (MCHUNK_SIZE - SIZE_T_ONE)) != 0) ||
            ((mparams.granularity & (mparams.granularity - SIZE_T_ONE)) != 0) ||
            ((mparams.page_size & (mparams.page_size - SIZE_T_ONE)) != 0)) {
            ABORT;
        }
    }
    return 0;
}

/* ----------------------------- statistics ------------------------------ */

/* 0x80229DF0 */
static struct dl_mallinfo internal_mallinfo(mstate m) {
    struct dl_mallinfo nm = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    if (!PREACTION(m)) {
        if (is_initialized(m)) {
            size_t nfree = SIZE_T_ONE; /* top always free */
            size_t mfree = m->topsize + TOP_FOOT_SIZE;
            size_t sum = mfree;
            msegmentptr s = &m->seg;
            while (s != 0) {
                mchunkptr q = align_as_chunk(s->base);
                while (segment_holds(s, q) && q != m->top && q->head != FENCEPOST_HEAD) {
                    size_t sz = chunksize(q);
                    sum += sz;
                    if (!cinuse(q)) {
                        mfree += sz;
                        ++nfree;
                    }
                    q = next_chunk(q);
                }
                s = s->next;
            }

            nm.arena = sum;
            nm.ordblks = nfree;
            nm.hblkhd = m->footprint - sum;
            nm.usmblks = m->max_footprint;
            nm.uordblks = m->footprint - mfree;
            nm.fordblks = mfree;
            nm.keepcost = m->topsize;
        }

        POSTACTION(m);
    }
    return nm;
}

/* The largest free chunk. Not in the game, for src/tns/test_rpc. */
static size_t internal_largest_free(mstate m) {
    size_t largest = 0;
    if (!PREACTION(m)) {
        if (is_initialized(m)) {
            largest = m->topsize;
            for (msegmentptr s = &m->seg; s != 0; s = s->next) {
                mchunkptr q = align_as_chunk(s->base);
                while (segment_holds(s, q) && q != m->top && q->head != FENCEPOST_HEAD) {
                    size_t sz = chunksize(q);
                    if (!cinuse(q) && sz > largest) {
                        largest = sz;
                    }
                    q = next_chunk(q);
                }
            }
        }

        POSTACTION(m);
    }
    return largest;
}

/* ----------------------- Operations on smallbins ----------------------- */

/* Link a free chunk into a smallbin  */
#define insert_small_chunk(M, P, S)             \
{                                               \
    bindex_t I = small_index(S);                \
    mchunkptr B = smallbin_at(M, I);            \
    mchunkptr F = B;                            \
    if (!smallmap_is_marked(M, I)) {            \
        mark_smallmap(M, I);                    \
    } else if (RTCHECK(ok_address(M, B->fd))) { \
        F = B->fd;                              \
    } else {                                    \
        CORRUPTION_ERROR_ACTION(M);             \
    }                                           \
    B->fd = P;                                  \
    F->bk = P;                                  \
    P->fd = F;                                  \
    P->bk = B;                                  \
}

/* Unlink a chunk from a smallbin  */
#define unlink_small_chunk(M, P, S)                                                                                     \
{                                                                                                                       \
    mchunkptr F = P->fd;                                                                                                \
    mchunkptr B = P->bk;                                                                                                \
    bindex_t I = small_index(S);                                                                                        \
    if (F == B) {                                                                                                       \
        clear_smallmap(M, I);                                                                                           \
    } else if (RTCHECK((F == smallbin_at(M, I) || ok_address(M, F)) && (B == smallbin_at(M, I) || ok_address(M, B)))) { \
        F->bk = B;                                                                                                      \
        B->fd = F;                                                                                                      \
    } else {                                                                                                            \
        CORRUPTION_ERROR_ACTION(M);                                                                                     \
    }                                                                                                                   \
}

/* Unlink the first chunk from a smallbin */
#define unlink_first_small_chunk(M, B, P, I) \
{                                            \
    mchunkptr F = P->fd;                     \
    if (B == F) {                            \
        clear_smallmap(M, I);                \
    } else if (RTCHECK(ok_address(M, F))) {  \
        B->fd = F;                           \
        F->bk = B;                           \
    } else {                                 \
        CORRUPTION_ERROR_ACTION(M);          \
    }                                        \
}

/* Replace dv node, binning the old one */
/* Used only when dvsize known to be small */
#define replace_dv(M, P, S)             \
{                                       \
    size_t DVS = M->dvsize;             \
    if (DVS != 0) {                     \
        mchunkptr DV = M->dv;           \
        insert_small_chunk(M, DV, DVS); \
    }                                   \
    M->dvsize = S;                      \
    M->dv = P;                          \
}

/* ------------------------- Operations on trees ------------------------- */

/* Insert chunk into tree */
#define insert_large_chunk(M, X, S)                                                   \
{                                                                                     \
    tbinptr* H;                                                                       \
    bindex_t I;                                                                       \
    compute_tree_index(S, I);                                                         \
    H = treebin_at(M, I);                                                             \
    X->index = I;                                                                     \
    X->child[0] = X->child[1] = 0;                                                    \
    if (!treemap_is_marked(M, I)) {                                                   \
        mark_treemap(M, I);                                                           \
        *H = X;                                                                       \
        X->parent = (tchunkptr)H;                                                     \
        X->fd = X->bk = X;                                                            \
    } else {                                                                          \
        tchunkptr T = *H;                                                             \
        size_t K = S << leftshift_for_tree_index(I);                                  \
        for (;;) {                                                                    \
            if (chunksize(T) != S) {                                                  \
                tchunkptr* C = &(T->child[(K >> (SIZE_T_BITSIZE - SIZE_T_ONE)) & 1]); \
                K <<= 1;                                                              \
                if (*C != 0) {                                                        \
                    T = *C;                                                           \
                } else if (RTCHECK(ok_address(M, C))) {                               \
                    *C = X;                                                           \
                    X->parent = T;                                                    \
                    X->fd = X->bk = X;                                                \
                    break;                                                            \
                } else {                                                              \
                    CORRUPTION_ERROR_ACTION(M);                                       \
                    break;                                                            \
                }                                                                     \
            } else {                                                                  \
                tchunkptr F = T->fd;                                                  \
                if (RTCHECK(ok_address(M, T) && ok_address(M, F))) {                  \
                    T->fd = F->bk = X;                                                \
                    X->fd = F;                                                        \
                    X->bk = T;                                                        \
                    X->parent = 0;                                                    \
                    break;                                                            \
                } else {                                                              \
                    CORRUPTION_ERROR_ACTION(M);                                       \
                    break;                                                            \
                }                                                                     \
            }                                                                         \
        }                                                                             \
    }                                                                                 \
}

/* Unlink steps:
   1. If x is a chained node, unlink it from its same-sized fd/bk links and choose its bk node as its replacement.
   2. If x was the last node of its size, but not a leaf node, it must be replaced with a leaf node (not merely one with
      an open left or right), to make sure that lefts and rights of descendents correspond properly to bit masks.
   3. If x is the base of a chain (i.e., has parent links) relink x's parent and children to x's replacement (or null if
      none).
*/
#define unlink_large_chunk(M, X)                                                          \
{                                                                                         \
    tchunkptr XP = X->parent;                                                             \
    tchunkptr R;                                                                          \
    if (X->bk != X) {                                                                     \
        tchunkptr F = X->fd;                                                              \
        R = X->bk;                                                                        \
        if (RTCHECK(ok_address(M, F))) {                                                  \
            F->bk = R;                                                                    \
            R->fd = F;                                                                    \
        } else {                                                                          \
            CORRUPTION_ERROR_ACTION(M);                                                   \
        }                                                                                 \
    } else {                                                                              \
        tchunkptr* RP;                                                                    \
        if (((R = *(RP = &(X->child[1]))) != 0) || ((R = *(RP = &(X->child[0]))) != 0)) { \
            tchunkptr* CP;                                                                \
            while ((*(CP = &(R->child[1])) != 0) || (*(CP = &(R->child[0])) != 0)) {      \
                R = *(RP = CP);                                                           \
            }                                                                             \
            if (RTCHECK(ok_address(M, RP))) {                                             \
                *RP = 0;                                                                  \
            } else {                                                                      \
                CORRUPTION_ERROR_ACTION(M);                                               \
            }                                                                             \
        }                                                                                 \
    }                                                                                     \
    if (XP != 0) {                                                                        \
        tbinptr* H = treebin_at(M, X->index);                                             \
        if (X == *H) {                                                                    \
            if ((*H = R) == 0) {                                                          \
                clear_treemap(M, X->index);                                               \
            }                                                                             \
        } else if (RTCHECK(ok_address(M, XP))) {                                          \
            if (XP->child[0] == X) {                                                      \
                XP->child[0] = R;                                                         \
            } else {                                                                      \
                XP->child[1] = R;                                                         \
            }                                                                             \
        } else {                                                                          \
            CORRUPTION_ERROR_ACTION(M);                                                   \
        }                                                                                 \
        if (R != 0) {                                                                     \
            if (RTCHECK(ok_address(M, R))) {                                              \
                tchunkptr C0, C1;                                                         \
                R->parent = XP;                                                           \
                if ((C0 = X->child[0]) != 0) {                                            \
                    if (RTCHECK(ok_address(M, C0))) {                                     \
                        R->child[0] = C0;                                                 \
                        C0->parent = R;                                                   \
                    } else {                                                              \
                        CORRUPTION_ERROR_ACTION(M);                                       \
                    }                                                                     \
                }                                                                         \
                if ((C1 = X->child[1]) != 0) {                                            \
                    if (RTCHECK(ok_address(M, C1))) {                                     \
                        R->child[1] = C1;                                                 \
                        C1->parent = R;                                                   \
                    } else {                                                              \
                        CORRUPTION_ERROR_ACTION(M);                                       \
                    }                                                                     \
                }                                                                         \
            } else {                                                                      \
                CORRUPTION_ERROR_ACTION(M);                                               \
            }                                                                             \
        }                                                                                 \
    }                                                                                     \
}

/* Relays to large vs small bin operations */
#define insert_chunk(M, P, S)            \
    if (is_small(S)) {                   \
        insert_small_chunk(M, P, S)      \
    } else {                             \
        tchunkptr TP = (tchunkptr)(P);   \
        insert_large_chunk(M, TP, S);    \
    }

#define unlink_chunk(M, P, S)            \
    if (is_small(S)) {                   \
        unlink_small_chunk(M, P, S)      \
    } else {                             \
        tchunkptr TP = (tchunkptr)(P);   \
        unlink_large_chunk(M, TP);       \
    }

/* Relays to internal calls to malloc/free from realloc, memalign etc */
#define internal_malloc(m, b) mspace_malloc(m, b)
#define internal_free(m, mem) mspace_free(m, mem)

/* -----------------------  Direct-mmapping chunks ----------------------- */

/* Malloc using mmap */
static void* mmap_alloc(mstate m, size_t nb) {
    size_t mmsize = granularity_align(nb + SIX_SIZE_T_SIZES + CHUNK_ALIGN_MASK);
    if (mmsize > nb) { /* Check for wrap around 0 */
        char* mm = (char*)(DIRECT_MMAP(mmsize));
        if (mm != CMFAIL) {
            size_t offset = align_offset(chunk2mem(mm));
            size_t psize = mmsize - offset - MMAP_FOOT_PAD;
            mchunkptr p = (mchunkptr)(mm + offset);
            p->prev_foot = offset | IS_MMAPPED_BIT;
            (p)->head = (psize | CINUSE_BIT);
            chunk_plus_offset(p, psize)->head = FENCEPOST_HEAD;
            chunk_plus_offset(p, psize + SIZE_T_SIZE)->head = 0;

            if (mm < m->least_addr) {
                m->least_addr = mm;
            }
            if ((m->footprint += mmsize) > m->max_footprint) {
                m->max_footprint = m->footprint;
            }
            return chunk2mem(p);
        }
    }
    return 0;
}

/* -------------------------- mspace management -------------------------- */

/* Initialize top chunk and its size */
static void init_top(mstate m, mchunkptr p, size_t psize) {
    /* Ensure alignment */
    size_t offset = align_offset(chunk2mem(p));
    p = (mchunkptr)((char*)p + offset);
    psize -= offset;

    m->top = p;
    m->topsize = psize;
    p->head = psize | PINUSE_BIT;
    /* set size of fake trailing chunk holding overhead space only once */
    chunk_plus_offset(p, psize)->head = TOP_FOOT_SIZE;
    m->trim_check = mparams.trim_threshold; /* reset on each update */
}

/* Initialize bins for a new mstate that is otherwise zeroed out */
static void init_bins(mstate m) {
    /* Establish circular links for smallbins */
    bindex_t i;
    for (i = 0; i < NSMALLBINS; ++i) {
        sbinptr bin = smallbin_at(m, i);
        bin->fd = bin->bk = bin;
    }
}

/* Allocate chunk and prepend remainder with chunk in successor base. */
static void* prepend_alloc(mstate m, char* newbase, char* oldbase, size_t nb) {
    mchunkptr p = align_as_chunk(newbase);
    mchunkptr oldfirst = align_as_chunk(oldbase);
    size_t psize = (char*)oldfirst - (char*)p;
    mchunkptr q = chunk_plus_offset(p, nb);
    size_t qsize = psize - nb;
    set_size_and_pinuse_of_inuse_chunk(m, p, nb);

    /* consolidate remainder with first chunk of old base */
    if (oldfirst == m->top) {
        size_t tsize = m->topsize += qsize;
        m->top = q;
        q->head = tsize | PINUSE_BIT;
    } else if (oldfirst == m->dv) {
        size_t dsize = m->dvsize += qsize;
        m->dv = q;
        set_size_and_pinuse_of_free_chunk(q, dsize);
    } else {
        if (!cinuse(oldfirst)) {
            size_t nsize = chunksize(oldfirst);
            unlink_chunk(m, oldfirst, nsize);
            oldfirst = chunk_plus_offset(oldfirst, nsize);
            qsize += nsize;
        }
        set_free_with_pinuse(q, qsize, oldfirst);
        insert_chunk(m, q, qsize);
    }

    return chunk2mem(p);
}

/* Add a segment to hold a new noncontiguous region */
static void add_segment(mstate m, char* tbase, size_t tsize, flag_t mmapped) {
    /* Determine locations and sizes of segment, fenceposts, old top */
    char* old_top = (char*)m->top;
    msegmentptr oldsp = segment_holding(m, old_top);
    char* old_end = oldsp->base + oldsp->size;
    size_t ssize = pad_request(sizeof(struct malloc_segment));
    char* rawsp = old_end - (ssize + FOUR_SIZE_T_SIZES + CHUNK_ALIGN_MASK);
    size_t offset = align_offset(chunk2mem(rawsp));
    char* asp = rawsp + offset;
    char* csp = (asp < (old_top + MIN_CHUNK_SIZE)) ? old_top : asp;
    mchunkptr sp = (mchunkptr)csp;
    msegmentptr ss = (msegmentptr)(chunk2mem(sp));
    mchunkptr tnext = chunk_plus_offset(sp, ssize);
    mchunkptr p = tnext;
    int nfences = 0;

    /* reset top to new space */
    init_top(m, (mchunkptr)tbase, tsize - TOP_FOOT_SIZE);

    /* Set up segment record */
    set_size_and_pinuse_of_inuse_chunk(m, sp, ssize);
    *ss = m->seg; /* Push current record */
    m->seg.base = tbase;
    m->seg.size = tsize;
    m->seg.sflags = mmapped;
    m->seg.next = ss;

    /* Insert trailing fenceposts */
    for (;;) {
        mchunkptr nextp = chunk_plus_offset(p, SIZE_T_SIZE);
        p->head = FENCEPOST_HEAD;
        ++nfences;
        if ((char*)(&(nextp->head)) < old_end) {
            p = nextp;
        } else {
            break;
        }
    }

    /* Insert the rest of old top into a bin as an ordinary free chunk */
    if (csp != old_top) {
        mchunkptr q = (mchunkptr)old_top;
        size_t psize = csp - old_top;
        mchunkptr tn = chunk_plus_offset(q, psize);
        set_free_with_pinuse(q, psize, tn);
        insert_chunk(m, q, psize);
    }
}

/* -------------------------- System allocation -------------------------- */

/* Get memory from system using MORECORE or MMAP */
/* 0x80229F4C: only the failure is left of it, the game has neither MORECORE nor MMAP */
static void* sys_alloc(mstate m, size_t nb) {
    char* tbase = CMFAIL;
    size_t tsize = 0;
    flag_t mmap_flag = 0;

    init_mparams();

    /* Directly map large chunks */
    if (use_mmap(m) && nb >= mparams.mmap_threshold) {
        void* mem = mmap_alloc(m, nb);
        if (mem != 0) {
            return mem;
        }
    }

    /*
      Try getting memory in any of three ways (in most-preferred to least-preferred order):
      1. A call to MORECORE that can normally contiguously extend memory.
      2. A call to MMAP new space (disabled if not HAVE_MMAP).
      3. A call to MORECORE that cannot usually contiguously extend memory.
    */
    if (MORECORE_CONTIGUOUS && !use_noncontiguous(m)) {
        char* br = CMFAIL;
        msegmentptr ss = (m->top == 0) ? 0 : segment_holding(m, (char*)m->top);
        size_t asize = 0;

        if (ss == 0) { /* First time through or recovery */
            char* base = (char*)CALL_MORECORE(0);
            if (base != CMFAIL) {
                asize = granularity_align(nb + TOP_FOOT_SIZE + SIZE_T_ONE);
                /* Adjust to end on a page boundary */
                if (!is_page_aligned(base)) {
                    asize += (page_align((size_t)base) - (size_t)base);
                }
                /* Can't call MORECORE if size is negative when treated as signed */
                if (asize < HALF_MAX_SIZE_T && (br = (char*)(CALL_MORECORE(asize))) == base) {
                    tbase = base;
                    tsize = asize;
                }
            }
        } else {
            /* Subtract out existing available top space from MORECORE request. */
            asize = granularity_align(nb - m->topsize + TOP_FOOT_SIZE + SIZE_T_ONE);
            /* Use mem here only if it did continuously extend old space */
            if (asize < HALF_MAX_SIZE_T && (br = (char*)(CALL_MORECORE(asize))) == ss->base + ss->size) {
                tbase = br;
                tsize = asize;
            }
        }

        if (tbase == CMFAIL) {  /* Cope with partial failure */
            if (br != CMFAIL) { /* Try to use/extend the space we did get */
                if (asize < HALF_MAX_SIZE_T && asize < nb + TOP_FOOT_SIZE + SIZE_T_ONE) {
                    size_t esize = granularity_align(nb + TOP_FOOT_SIZE + SIZE_T_ONE - asize);
                    if (esize < HALF_MAX_SIZE_T) {
                        char* end = (char*)CALL_MORECORE(esize);
                        if (end != CMFAIL) {
                            asize += esize;
                        } else { /* Can't use; try to release */
                            end = (char*)CALL_MORECORE(-asize);
                            br = CMFAIL;
                        }
                    }
                }
            }
            if (br != CMFAIL) { /* Use the space we did get */
                tbase = br;
                tsize = asize;
            } else {
                disable_contiguous(m); /* Don't try contiguous path in the future */
            }
        }
    }

    if (HAVE_MMAP && tbase == CMFAIL) { /* Try MMAP */
        size_t req = nb + TOP_FOOT_SIZE + SIZE_T_ONE;
        size_t rsize = granularity_align(req);
        if (rsize > nb) { /* Fail if wraps around zero */
            char* mp = (char*)(CALL_MMAP(rsize));
            if (mp != CMFAIL) {
                tbase = mp;
                tsize = rsize;
                mmap_flag = IS_MMAPPED_BIT;
            }
        }
    }

    if (HAVE_MORECORE && tbase == CMFAIL) { /* Try noncontiguous MORECORE */
        size_t asize = granularity_align(nb + TOP_FOOT_SIZE + SIZE_T_ONE);
        if (asize < HALF_MAX_SIZE_T) {
            char* br = CMFAIL;
            char* end = CMFAIL;
            br = (char*)(CALL_MORECORE(asize));
            end = (char*)(CALL_MORECORE(0));
            if (br != CMFAIL && end != CMFAIL && br < end) {
                size_t ssize = end - br;
                if (ssize > nb + TOP_FOOT_SIZE) {
                    tbase = br;
                    tsize = ssize;
                }
            }
        }
    }

    if (tbase != CMFAIL) {
        if ((m->footprint += tsize) > m->max_footprint) {
            m->max_footprint = m->footprint;
        }

        if (!is_initialized(m)) { /* first-time initialization */
            m->seg.base = m->least_addr = tbase;
            m->seg.size = tsize;
            m->seg.sflags = mmap_flag;
            m->magic = mparams.magic;
            init_bins(m);
            if (is_global(m)) {
                init_top(m, (mchunkptr)tbase, tsize - TOP_FOOT_SIZE);
            } else {
                /* Offset top by embedded malloc_state */
                mchunkptr mn = next_chunk(mem2chunk(m));
                init_top(m, mn, (size_t)((tbase + tsize) - (char*)mn) - TOP_FOOT_SIZE);
            }
        } else {
            /* Try to merge with an existing segment */
            msegmentptr sp = &m->seg;
            while (sp != 0 && tbase != sp->base + sp->size) {
                sp = sp->next;
            }
            if (sp != 0 && !is_extern_segment(sp) && (sp->sflags & IS_MMAPPED_BIT) == mmap_flag &&
                segment_holds(sp, m->top)) { /* append */
                sp->size += tsize;
                init_top(m, m->top, m->topsize + tsize);
            } else {
                if (tbase < m->least_addr) {
                    m->least_addr = tbase;
                }
                sp = &m->seg;
                while (sp != 0 && sp->base != tbase + tsize) {
                    sp = sp->next;
                }
                if (sp != 0 && !is_extern_segment(sp) && (sp->sflags & IS_MMAPPED_BIT) == mmap_flag) {
                    char* oldbase = sp->base;
                    sp->base = tbase;
                    sp->size += tsize;
                    return prepend_alloc(m, tbase, oldbase, nb);
                } else {
                    add_segment(m, tbase, tsize, mmap_flag);
                }
            }
        }

        if (nb < m->topsize) { /* Allocate from new or extended top space */
            size_t rsize = m->topsize -= nb;
            mchunkptr p = m->top;
            mchunkptr r = m->top = chunk_plus_offset(p, nb);
            r->head = rsize | PINUSE_BIT;
            set_size_and_pinuse_of_inuse_chunk(m, p, nb);
            return chunk2mem(p);
        }
    }

    MALLOC_FAILURE_ACTION;
    return 0;
}

/* -----------------------  system deallocation -------------------------- */

/* Unmap and unlink any mmapped segments that don't contain used chunks */
static size_t release_unused_segments(mstate m) {
    size_t released = 0;
    msegmentptr pred = &m->seg;
    msegmentptr sp = pred->next;
    while (sp != 0) {
        char* base = sp->base;
        size_t size = sp->size;
        msegmentptr next = sp->next;
        if (is_mmapped_segment(sp) && !is_extern_segment(sp)) {
            mchunkptr p = align_as_chunk(base);
            size_t psize = chunksize(p);
            /* Can unmap if first chunk holds entire segment and not pinned */
            if (!cinuse(p) && (char*)p + psize >= base + size - TOP_FOOT_SIZE) {
                tchunkptr tp = (tchunkptr)p;
                if (p == m->dv) {
                    m->dv = 0;
                    m->dvsize = 0;
                } else {
                    unlink_large_chunk(m, tp);
                }
                if (CALL_MUNMAP(base, size) == 0) {
                    released += size;
                    m->footprint -= size;
                    /* unlink obsoleted record */
                    sp = pred;
                    sp->next = next;
                } else { /* back out if cannot unmap */
                    insert_large_chunk(m, tp, psize);
                }
            }
        }
        pred = sp;
        sp = next;
    }
    return released;
}

/* 0x80229FF0 */
static int sys_trim(mstate m, size_t pad) {
    size_t released = 0;
    if (pad < MAX_REQUEST && is_initialized(m)) {
        pad += TOP_FOOT_SIZE; /* ensure enough room for segment overhead */

        if (m->topsize > pad) {
            /* Shrink top space in granularity-size units, keeping at least one */
            size_t unit = mparams.granularity;
            size_t extra = ((m->topsize - pad + (unit - SIZE_T_ONE)) / unit - SIZE_T_ONE) * unit;
            msegmentptr sp = segment_holding(m, (char*)m->top);

            if (!is_extern_segment(sp)) {
                if (is_mmapped_segment(sp)) {
                    if (HAVE_MMAP && sp->size >= extra && !has_segment_link(m, sp)) { /* can't shrink if pinned */
                        size_t newsize = sp->size - extra;
                        /* Prefer mremap, fall back to munmap */
                        if ((CALL_MREMAP(sp->base, sp->size, newsize, 0) != MFAIL) ||
                            (CALL_MUNMAP(sp->base + newsize, extra) == 0)) {
                            released = extra;
                        }
                    }
                } else if (HAVE_MORECORE) {
                    if (extra >= HALF_MAX_SIZE_T) { /* Avoid wrapping negative */
                        extra = (HALF_MAX_SIZE_T) + SIZE_T_ONE - unit;
                    }
                    /* Make sure end of memory is where we last set it. */
                    char* old_br = (char*)(CALL_MORECORE(0));
                    if (old_br == sp->base + sp->size) {
                        char* rel_br = (char*)(CALL_MORECORE(-extra));
                        char* new_br = (char*)(CALL_MORECORE(0));
                        if (rel_br != CMFAIL && new_br < old_br) {
                            released = old_br - new_br;
                        }
                    }
                }
            }

            if (released != 0) {
                sp->size -= released;
                m->footprint -= released;
                init_top(m, m->top, m->topsize - released);
            }
        }

        /* Unmap any unused mmapped segments */
        if (HAVE_MMAP) {
            released += release_unused_segments(m);
        }

        /* On failure, disable autotrim to avoid repeated failed future calls */
        if (released == 0) {
            m->trim_check = MAX_SIZE_T;
        }
    }

    return (released != 0) ? 1 : 0;
}

/* ---------------------------- malloc support --------------------------- */

/* allocate a large request from the best fitting chunk in a treebin */
/* 0x8022A054 */
static void* tmalloc_large(mstate m, size_t nb) {
    tchunkptr v = 0;
    size_t rsize = -nb; /* Unsigned negation */
    tchunkptr t;
    bindex_t idx;
    compute_tree_index(nb, idx);

    if ((t = *treebin_at(m, idx)) != 0) {
        /* Traverse tree for this bin looking for node with size == nb */
        size_t sizebits = nb << leftshift_for_tree_index(idx);
        tchunkptr rst = 0; /* The deepest untaken right subtree */
        for (;;) {
            tchunkptr rt;
            size_t trem = chunksize(t) - nb;
            if (trem < rsize) {
                v = t;
                if ((rsize = trem) == 0) {
                    break;
                }
            }
            rt = t->child[1];
            t = t->child[(sizebits >> (SIZE_T_BITSIZE - SIZE_T_ONE)) & 1];
            if (rt != 0 && rt != t) {
                rst = rt;
            }
            if (t == 0) {
                t = rst; /* set t to least subtree holding sizes > nb */
                break;
            }
            sizebits <<= 1;
        }
    }

    if (t == 0 && v == 0) { /* set t to root of next non-empty treebin */
        binmap_t leftbits = left_bits(idx2bit(idx)) & m->treemap;
        if (leftbits != 0) {
            bindex_t i;
            binmap_t leastbit = least_bit(leftbits);
            compute_bit2idx(leastbit, i);
            t = *treebin_at(m, i);
        }
    }

    while (t != 0) { /* find smallest of tree or subtree */
        size_t trem = chunksize(t) - nb;
        if (trem < rsize) {
            rsize = trem;
            v = t;
        }
        t = leftmost_child(t);
    }

    /*  If dv is a better fit, return 0 so malloc will use it */
    if (v != 0 && rsize < (size_t)(m->dvsize - nb)) {
        if (RTCHECK(ok_address(m, v))) { /* split */
            mchunkptr r = chunk_plus_offset(v, nb);
            if (RTCHECK(ok_next(v, r))) {
                unlink_large_chunk(m, v);
                if (rsize < MIN_CHUNK_SIZE) {
                    set_inuse_and_pinuse(m, v, (rsize + nb));
                } else {
                    set_size_and_pinuse_of_inuse_chunk(m, v, nb);
                    set_size_and_pinuse_of_free_chunk(r, rsize);
                    insert_chunk(m, r, rsize);
                }
                return chunk2mem(v);
            }
        }
        CORRUPTION_ERROR_ACTION(m);
    }
    return 0;
}

/* allocate a small request from the best fitting chunk in a treebin */
/* 0x8022A618 */
static void* tmalloc_small(mstate m, size_t nb) {
    tchunkptr t, v;
    size_t rsize;
    bindex_t i;
    binmap_t leastbit = least_bit(m->treemap);
    compute_bit2idx(leastbit, i);

    v = t = *treebin_at(m, i);
    rsize = chunksize(t) - nb;

    while ((t = leftmost_child(t)) != 0) {
        size_t trem = chunksize(t) - nb;
        if (trem < rsize) {
            rsize = trem;
            v = t;
        }
    }

    if (RTCHECK(ok_address(m, v))) {
        mchunkptr r = chunk_plus_offset(v, nb);
        if (RTCHECK(ok_next(v, r))) {
            unlink_large_chunk(m, v);
            if (rsize < MIN_CHUNK_SIZE) {
                set_inuse_and_pinuse(m, v, (rsize + nb));
            } else {
                set_size_and_pinuse_of_inuse_chunk(m, v, nb);
                set_size_and_pinuse_of_free_chunk(r, rsize);
                replace_dv(m, r, rsize);
            }
            return chunk2mem(v);
        }
    }

    CORRUPTION_ERROR_ACTION(m);
    return 0;
}

/* --------------------------- memalign support -------------------------- */

/* 0x8022A930 */
static void* internal_memalign(mstate m, size_t alignment, size_t bytes) {
    if (alignment <= MALLOC_ALIGNMENT) { /* Can just use malloc */
        return internal_malloc(m, bytes);
    }
    if (alignment < MIN_CHUNK_SIZE) { /* must be at least a minimum chunk size */
        alignment = MIN_CHUNK_SIZE;
    }
    if ((alignment & (alignment - SIZE_T_ONE)) != 0) { /* Ensure a power of 2 */
        size_t a = MALLOC_ALIGNMENT << 1;
        while (a < alignment) {
            a <<= 1;
        }
        alignment = a;
    }

    if (bytes >= MAX_REQUEST - alignment) {
        if (m != 0) { /* Test isn't needed but avoids compiler warning */
            MALLOC_FAILURE_ACTION;
        }
    } else {
        size_t nb = request2size(bytes);
        size_t req = nb + alignment + MIN_CHUNK_SIZE - CHUNK_OVERHEAD;
        char* mem = (char*)internal_malloc(m, req);
        if (mem != 0) {
            void* leader = 0;
            void* trailer = 0;
            mchunkptr p = mem2chunk(mem);

            if (PREACTION(m)) {
                return 0;
            }
            if ((((size_t)(mem)) % alignment) != 0) { /* misaligned */
                /*
                  Find an aligned spot inside chunk.  Since we need to give back leading space in a chunk of at least
                  MIN_CHUNK_SIZE, if the first calculation places us at a spot with less than MIN_CHUNK_SIZE leader, we
                  can move to the next aligned spot.  We've allocated enough total room so that this is always possible.
                */
                char* br = (char*)mem2chunk((size_t)(((size_t)(mem + alignment - SIZE_T_ONE)) & -alignment));
                char* pos = ((size_t)(br - (char*)(p)) >= MIN_CHUNK_SIZE) ? br : br + alignment;
                mchunkptr newp = (mchunkptr)pos;
                size_t leadsize = pos - (char*)(p);
                size_t newsize = chunksize(p) - leadsize;

                if (is_mmapped(p)) { /* For mmapped chunks, just adjust offset */
                    newp->prev_foot = p->prev_foot + leadsize;
                    newp->head = (newsize | CINUSE_BIT);
                } else { /* Otherwise, give back leader, use the rest */
                    set_inuse(m, newp, newsize);
                    set_inuse(m, p, leadsize);
                    leader = chunk2mem(p);
                }
                p = newp;
            }

            /* Give back spare room at the end */
            if (!is_mmapped(p)) {
                size_t size = chunksize(p);
                if (size > nb + MIN_CHUNK_SIZE) {
                    size_t remainder_size = size - nb;
                    mchunkptr remainder = chunk_plus_offset(p, nb);
                    set_inuse(m, p, nb);
                    set_inuse(m, remainder, remainder_size);
                    trailer = chunk2mem(remainder);
                }
            }

            POSTACTION(m);
            if (leader != 0) {
                internal_free(m, leader);
            }
            if (trailer != 0) {
                internal_free(m, trailer);
            }
            return chunk2mem(p);
        }
    }
    return 0;
}

/* ----------------------------- user mspaces ---------------------------- */

static mstate init_user_mstate(char* tbase, size_t tsize) {
    size_t msize = pad_request(sizeof(struct malloc_state));
    mchunkptr mn;
    mchunkptr msp = align_as_chunk(tbase);
    mstate m = (mstate)(chunk2mem(msp));
    memset(m, 0, msize);
    msp->head = (msize | PINUSE_BIT | CINUSE_BIT);
    m->seg.base = m->least_addr = tbase;
    m->seg.size = m->footprint = m->max_footprint = tsize;
    m->magic = mparams.magic;
    m->mflags = mparams.default_mflags;
    disable_contiguous(m);
    init_bins(m);
    mn = next_chunk(mem2chunk(m));
    init_top(m, mn, (size_t)((tbase + tsize) - (char*)mn) - TOP_FOOT_SIZE);
    return m;
}

/* 0x8022AB18 */
mspace create_mspace_with_base(void* base, size_t capacity, int locked) {
    mstate m = 0;
    size_t msize = pad_request(sizeof(struct malloc_state));
    init_mparams(); /* Ensure pagesize etc initialized */

    if (capacity > msize + TOP_FOOT_SIZE && capacity < (size_t) - (msize + TOP_FOOT_SIZE + mparams.page_size)) {
        m = init_user_mstate((char*)base, capacity);
        m->seg.sflags = EXTERN_BIT;
        set_lock(m, locked);
    }
    return (mspace)m;
}

/* 0x8022ADB8 */
size_t destroy_mspace(mspace msp) {
    size_t freed = 0;
    mstate ms = (mstate)msp;
    if (ok_magic(ms)) {
        msegmentptr sp = &ms->seg;
        while (sp != 0) {
            char* base = sp->base;
            size_t size = sp->size;
            flag_t flag = sp->sflags;
            sp = sp->next;
            if ((flag & IS_MMAPPED_BIT) && !(flag & EXTERN_BIT) && CALL_MUNMAP(base, size) == 0) {
                freed += size;
            }
        }
    } else {
        USAGE_ERROR_ACTION(ms, ms);
    }
    return freed;
}

/*
  mspace versions of routines are near-clones of the global versions. This is not so nice but better than the alternatives.
*/

/* 0x8022ADD4 */
void* mspace_malloc(mspace msp, size_t bytes) {
    mstate ms = (mstate)msp;
    if (!ok_magic(ms)) {
        USAGE_ERROR_ACTION(ms, ms);
        return 0;
    }
    if (!PREACTION(ms)) {
        void* mem;
        size_t nb;
        if (bytes <= MAX_SMALL_REQUEST) {
            bindex_t idx;
            binmap_t smallbits;
            nb = (bytes < MIN_REQUEST) ? MIN_CHUNK_SIZE : pad_request(bytes);
            idx = small_index(nb);
            smallbits = ms->smallmap >> idx;

            if ((smallbits & 0x3U) != 0) { /* Remainderless fit to a smallbin. */
                mchunkptr b, p;
                idx += ~smallbits & 1; /* Uses next bin if idx empty */
                b = smallbin_at(ms, idx);
                p = b->fd;
                unlink_first_small_chunk(ms, b, p, idx);
                set_inuse_and_pinuse(ms, p, small_index2size(idx));
                mem = chunk2mem(p);
                goto postaction;
            } else if (nb > ms->dvsize) {
                if (smallbits != 0) { /* Use chunk in next nonempty smallbin */
                    mchunkptr b, p, r;
                    size_t rsize;
                    bindex_t i;
                    binmap_t leftbits = (smallbits << idx) & left_bits(idx2bit(idx));
                    binmap_t leastbit = least_bit(leftbits);
                    compute_bit2idx(leastbit, i);
                    b = smallbin_at(ms, i);
                    p = b->fd;
                    unlink_first_small_chunk(ms, b, p, i);
                    rsize = small_index2size(i) - nb;
                    /* Fit here cannot be remainderless if 4byte sizes */
                    if (SIZE_T_SIZE != 4 && rsize < MIN_CHUNK_SIZE) {
                        set_inuse_and_pinuse(ms, p, small_index2size(i));
                    } else {
                        set_size_and_pinuse_of_inuse_chunk(ms, p, nb);
                        r = chunk_plus_offset(p, nb);
                        set_size_and_pinuse_of_free_chunk(r, rsize);
                        replace_dv(ms, r, rsize);
                    }
                    mem = chunk2mem(p);
                    goto postaction;
                } else if (ms->treemap != 0 && (mem = tmalloc_small(ms, nb)) != 0) {
                    goto postaction;
                }
            }
        } else if (bytes >= MAX_REQUEST) {
            nb = MAX_SIZE_T; /* Too big to allocate. Force failure (in sys alloc) */
        } else {
            nb = pad_request(bytes);
            if (ms->treemap != 0 && (mem = tmalloc_large(ms, nb)) != 0) {
                goto postaction;
            }
        }

        if (nb <= ms->dvsize) {
            size_t rsize = ms->dvsize - nb;
            mchunkptr p = ms->dv;
            if (rsize >= MIN_CHUNK_SIZE) { /* split dv */
                mchunkptr r = ms->dv = chunk_plus_offset(p, nb);
                ms->dvsize = rsize;
                set_size_and_pinuse_of_free_chunk(r, rsize);
                set_size_and_pinuse_of_inuse_chunk(ms, p, nb);
            } else { /* exhaust dv */
                size_t dvs = ms->dvsize;
                ms->dvsize = 0;
                ms->dv = 0;
                set_inuse_and_pinuse(ms, p, dvs);
            }
            mem = chunk2mem(p);
            goto postaction;
        } else if (nb < ms->topsize) { /* Split top */
            size_t rsize = ms->topsize -= nb;
            mchunkptr p = ms->top;
            mchunkptr r = ms->top = chunk_plus_offset(p, nb);
            r->head = rsize | PINUSE_BIT;
            set_size_and_pinuse_of_inuse_chunk(ms, p, nb);
            mem = chunk2mem(p);
            goto postaction;
        }

        mem = sys_alloc(ms, nb);

    postaction:
        POSTACTION(ms);
        return mem;
    }

    return 0;
}

/* 0x8022B114 */
void mspace_free(mspace msp, void* mem) {
    if (mem != 0) {
        mchunkptr p = mem2chunk(mem);
        mstate fm = (mstate)msp;
        if (!ok_magic(fm)) {
            USAGE_ERROR_ACTION(fm, p);
            return;
        }
        if (!PREACTION(fm)) {
            if (RTCHECK(ok_address(fm, p) && ok_cinuse(p))) {
                size_t psize = chunksize(p);
                mchunkptr next = chunk_plus_offset(p, psize);
                if (!pinuse(p)) {
                    size_t prevsize = p->prev_foot;
                    if ((prevsize & IS_MMAPPED_BIT) != 0) {
                        prevsize &= ~IS_MMAPPED_BIT;
                        psize += prevsize + MMAP_FOOT_PAD;
                        if (CALL_MUNMAP((char*)p - prevsize, psize) == 0) {
                            fm->footprint -= psize;
                        }
                        goto postaction;
                    } else {
                        mchunkptr prev = chunk_minus_offset(p, prevsize);
                        psize += prevsize;
                        p = prev;
                        if (RTCHECK(ok_address(fm, prev))) { /* consolidate backward */
                            if (p != fm->dv) {
                                unlink_chunk(fm, p, prevsize);
                            } else if ((next->head & INUSE_BITS) == INUSE_BITS) {
                                fm->dvsize = psize;
                                set_free_with_pinuse(p, psize, next);
                                goto postaction;
                            }
                        } else {
                            goto erroraction;
                        }
                    }
                }

                if (RTCHECK(ok_next(p, next) && ok_pinuse(next))) {
                    if (!cinuse(next)) { /* consolidate forward */
                        if (next == fm->top) {
                            size_t tsize = fm->topsize += psize;
                            fm->top = p;
                            p->head = tsize | PINUSE_BIT;
                            if (p == fm->dv) {
                                fm->dv = 0;
                                fm->dvsize = 0;
                            }
                            if (should_trim(fm, tsize)) {
                                sys_trim(fm, 0);
                            }
                            goto postaction;
                        } else if (next == fm->dv) {
                            size_t dsize = fm->dvsize += psize;
                            fm->dv = p;
                            set_size_and_pinuse_of_free_chunk(p, dsize);
                            goto postaction;
                        } else {
                            size_t nsize = chunksize(next);
                            psize += nsize;
                            unlink_chunk(fm, next, nsize);
                            set_size_and_pinuse_of_free_chunk(p, psize);
                            if (p == fm->dv) {
                                fm->dvsize = psize;
                                goto postaction;
                            }
                        }
                    } else {
                        set_free_with_pinuse(p, psize, next);
                    }
                    insert_chunk(fm, p, psize);
                    goto postaction;
                }
            }
        erroraction:
            USAGE_ERROR_ACTION(fm, p);
        postaction:
            POSTACTION(fm);
        }
    }
}

/* 0x8022B848 */
void* mspace_memalign(mspace msp, size_t alignment, size_t bytes) {
    mstate ms = (mstate)msp;
    if (!ok_magic(ms)) {
        USAGE_ERROR_ACTION(ms, ms);
        return 0;
    }
    return internal_memalign(ms, alignment, bytes);
}

/* 0x8022B84C */
struct dl_mallinfo mspace_mallinfo(mspace msp) {
    mstate ms = (mstate)msp;
    if (!ok_magic(ms)) {
        USAGE_ERROR_ACTION(ms, ms);
    }
    return internal_mallinfo(ms);
}

size_t mspace_largest_free(mspace msp) {
    mstate ms = (mstate)msp;
    if (!ok_magic(ms)) {
        USAGE_ERROR_ACTION(ms, ms);
    }
    return internal_largest_free(ms);
}
