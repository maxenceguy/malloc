# Malloc

Custom `malloc` / `free` / `realloc` library. Memory comes from the kernel with `mmap` and goes back with `munmap`. The library never calls the libc allocator for its own bookkeeping.

## New concepts

**Page.** Fixed-size unit the OS uses to manage memory (usually 4096 bytes on Linux). The kernel tracks memory page by page, not byte by byte. Every zone size is a multiple of the page size.

**Allocation zone.** One chunk taken from the kernel with a single `mmap`. `malloc` cuts that chunk into smaller blocks and returns those blocks to the program. `free` gives a block back to its zone so a later `malloc` can reuse it. The zone stays mapped. That is how small allocations avoid one `mmap` and one `munmap` per call.

## How our allocator works

### Three zone kinds

| Kind | User size | Zone size (this project) | Rule |
|---|---|---|---|
| TINY | 1 to 128 | 16384 bytes | Shared: at least 100 blocks in one mmap |
| SMALL | 129 to 1024 | 106496 bytes | Shared: at least 100 blocks in one mmap |
| LARGE | 1025 and above | one page multiple for that request | One allocation = one mmap |

`TINY_SIZE` (128) and `SMALL_SIZE` (1024) are the limits `n` and `m` from the subject. `BLOCKS_PER_ZONE` is 100.

### Why LARGE is different

TINY and SMALL requests are cheap and frequent. Pre-allocating one big zone and slicing it into many blocks saves system calls: a hundred `malloc(16)` can share one `mmap`.

LARGE requests are rare and heavy. Putting several of them in one shared zone would:

- Waste a lot of memory if only one large block is alive
- Keep a huge mapping mapped after `free` unless we manage holes carefully
- Risk mixing unrelated large buffers in the same mapping (for example a libc `printf` buffer and a user `malloc(2048)`)

So each LARGE allocation gets its own `mmap`, sized for that request only (rounded up to a page). On `free`, that mapping is returned with `munmap` immediately. TINY and SMALL zones stay mapped and recycle freed blocks.

### Data structures

```c
t_zone   // one mmap
  type   // TINY, SMALL, or LARGE
  size   // length passed to mmap
  next   // next zone of any kind (global list g_zones)
  blocks // first t_block in this zone

t_block  // one user allocation
  size   // payload size (16-byte aligned)
  free   // 1 if reusable, 0 if in use
  next   // next block inside the same zone
  pad    // padding so sizeof(t_block) is 32 (keeps the user pointer 16-byte aligned)
```

`g_zones` is the single allowed global: the head of the zone list.

### Helpers

- `get_zone_type(size)` — TINY, SMALL, or LARGE
- `align_size(size)` — round up to a multiple of 16 (returns 0 on overflow)
- `zone_length(type, size)` — bytes to ask `mmap` for (page multiple, includes headers)
- `create_zone(type, size)` — `mmap` + write the `t_zone` header
- `place_block(zone, size)` — reuse a free block, or append a new one after the last
- `find_block(ptr, &zone)` — from a user pointer, find its `t_block` and zone

### malloc / free / realloc flow

1. `malloc` aligns the size, picks the zone kind, searches an existing TINY/SMALL zone with space (LARGE always creates a new zone), then `place_block`.
2. `free` finds the block, marks `free = 1`. LARGE zones are unmapped. Empty TINY/SMALL zones are unmapped too.
3. `realloc` grows in place when the current block is already large enough; otherwise it `malloc`s, copies, and `free`s. Failure leaves the old block untouched.

### Memory layout (horizontal bar)

One bar is one `mmap`. The zone header sits at the start. Each user pointer sits after its own `t_block`. Free space stays at the end of the same mapping until the zone is full.

```
TINY zone = 16384 bytes (one mmap)

|<-- t_zone -->|<- t_block ->|<-- malloc 32 -->|<- t_block ->|<-- malloc 16 -->|<---------- free ---------->|
0            31 32         63 64             95 96        127 128           143 144                   16383
```

```
When the TINY zone is full:

|<-- t_zone A -->|<----------- ~100 mallocs, no room left ----------->|
         zone->next
              |
              v
|<-- t_zone B -->|<- t_block ->|<-- malloc -->|<---------- free ---------->|
```

```
LARGE zone = 4096 bytes (one malloc, its own mmap)

|<-- t_zone -->|<- t_block ->|<---- malloc 1025 ---->|<-- page remainder -->|
0            31 32         63 64                  ~1095 ~1096             4095
```

- `zone->next` links zones (other mmaps).
- `block->next` links blocks inside one zone.
- The pointer returned by `malloc` starts at byte 64 in a fresh zone (always 16-byte aligned).

## Build

```
make          # libft_malloc_$HOSTTYPE.so + symlink libft_malloc.so
make test     # local test binary
./test_malloc
```

## Tools

### Functions

```
void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset);
```

Asks the OS for a chunk of memory. Maps a region of virtual memory into the process.

```
int munmap(void *addr, size_t length);
```

Tells the kernel the mapped region is no longer needed.

```
long page_size = sysconf(_SC_PAGESIZE);
```

Returns the size of one memory page in bytes (usually 4096 on Linux).

```
int getrlimit(int resource, struct rlimit *rlim);
```

Optional: how much memory the process may use (soft / hard limits).

### Others

libft / libc helpers for things like `memcpy` in `realloc`.
libpthread for a thread-safe allocator (bonus).
