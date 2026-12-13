# Malloc

Custom `malloc` / `free` / `realloc` shared library. Memory comes from the kernel with `mmap` and goes back with `munmap`. The library never calls the libc allocator for its own bookkeeping.

## Layout

```
srcs/
  main.c                 # local test binary only
  mandatory/             # subject mandatory part
    malloc.c
    free.c
    realloc.c
    show_alloc_mem.c
  bonus/                 # subject bonuses
    mutex.c
    calloc.c
    show_alloc_mem_ex.c
utils/                   # write-based helpers (no printf in the library)
includes/
  malloc.h
  utils.h
```

Build:

```
make          # libft_malloc_$HOSTTYPE.so + symlink libft_malloc.so
make test     # ./test_malloc
./test_malloc
```

## Concepts

**Page.** Fixed-size unit the OS uses to manage memory (usually 4096 bytes on Linux). Every zone size is a multiple of the page size.

**Zone.** One `mmap` chunk. TINY and SMALL zones are shared pools. LARGE is one mapping per allocation.

**Block.** One user allocation inside a zone: a `t_block` header followed by the payload returned to the caller.

## Zone kinds

| Kind | User size | Zone size (this project) | Rule |
|---|---|---|---|
| TINY | 1 to 128 | 16384 bytes | Shared: at least 100 max-size blocks |
| SMALL | 129 to 1024 | 106496 bytes | Shared: at least 100 max-size blocks |
| LARGE | 1025+ | page multiple for that request | One allocation = one mmap |

`TINY_SIZE` = 128, `SMALL_SIZE` = 1024, `BLOCKS_PER_ZONE` = 100.

TINY/SMALL stay mapped and recycle freed blocks. LARGE is unmapped on `free`. An empty TINY/SMALL zone is unmapped too.

## Data structures

```c
t_zone   // header at byte 0 of one mmap
  type   // TINY, SMALL, or LARGE                         4 bytes
  (gap)  // compiler padding                              4 bytes
  size   // length passed to mmap                         8 bytes
  next   // another zone (another mmap)                   8 bytes
  blocks // first t_block inside this mmap                8 bytes
         // total: 32 bytes

t_block  // header written just before the user's bytes
  size   // user payload size (multiple of 16)            8 bytes
  free   // 1 if reusable, 0 if in use                    8 bytes
  next   // next t_block in the same zone                 8 bytes
  pad    // unused; keeps the header at 32 bytes          8 bytes
         // total: 32 bytes
```

`g_zones` is the zone-list head. `g_malloc_mutex` is the second allowed global (thread-safety bonus).

`malloc` returns the address after the `t_block`. `free` steps 32 bytes back to find the header.

## Alignment and pad

Payload sizes are rounded up to a multiple of 16 so every next block stays 16-byte aligned.

`pad` is unused storage that makes `sizeof(t_block) == 32`. Without it the header would be 24 bytes and the first user pointer could land at byte 56 (`56 % 16 != 0`).

```
0      4      8              16             24             32
+------+------+--------------+--------------+--------------+
| type | gap  | size         | next         | blocks       |
| 4 B  | 4 B  | 8 B          | 8 B          | 8 B          |
+------+------+--------------+--------------+--------------+
```

```
0                  32                 64                 96                 128       144
+------------------+------------------+------------------+------------------+---------+
| t_zone           | t_block          | user A           | t_block          | user B  |
| 32 B             | 32 B             | 32 B             | 32 B             | 16 B    |
+------------------+------------------+------------------+------------------+---------+
```

## Flows

1. `malloc` aligns, picks the zone kind, reuses a TINY/SMALL zone with space (LARGE always creates one), then `place_block`.
2. `free` marks the block free. LARGE or fully empty TINY/SMALL zones are `munmap`ped.
3. `realloc` returns the same pointer when the block is already large enough; otherwise it allocates, copies, and frees. Failure leaves the old block valid.
4. `show_alloc_mem` prints live allocations by ascending address, grouped TINY / SMALL / LARGE, then the total.

## show_alloc_mem

Debug view of the heap. Required by the subject so you can prove zone layout during defense. Output shape:

```
TINY : 0xA0000
0xA0040 - 0xA0060 : 32 bytes
SMALL : 0xAD000
0xAD040 - 0xAD110 : 208 bytes
LARGE : 0xB0000
0xB0040 - 0xB0840 : 2048 bytes
Total : 2288 bytes
```

Only live (non-free) blocks are listed. The library prints with `write` only: `printf` is forbidden in the `.so`.

## Allowed functions (mandatory)

- `mmap` / `munmap`
- `sysconf(_SC_PAGESIZE)` (or `getpagesize` on macOS)
- `getrlimit`
- helpers equivalent to libft built on `write`
- `pthread` for the thread-safe bonus

`utils/` holds `put_str`, `put_ulong`, `put_hex`, `put_hex_byte`, `ft_memcpy`, `ft_memset`.

## Bonuses

- **Thread-safe.** `srcs/bonus/mutex.c` owns `g_malloc_mutex`. Public API functions lock around unlocked internals so `realloc` does not deadlock.
- **`calloc`.** `count * size` with overflow check, then zero-fill.
- **`show_alloc_mem_ex`.** Same map as `show_alloc_mem`, plus a hex dump of the first 64 bytes of each live block.

## Tests

`srcs/main.c` is not part of the deliverable. `make test` builds `./test_malloc`, which covers:

1. Zone helpers and sizes
2. Concurrent TINY / SMALL / LARGE allocations
3. Edge cases (`malloc(0)`, overflow, invalid / double free)
4. Free reuse inside a zone
5. `realloc` grow / shrink / failure
6. `show_alloc_mem`
7. Bonus `calloc` and `show_alloc_mem_ex`
8. Bonus multi-thread stress
9. TINY packing stress (120 small allocs)

Note: linking the test with this malloc means libc calls such as `printf` also go through it, so `show_alloc_mem` may show an extra LARGE block from stdio buffers. That is expected.
