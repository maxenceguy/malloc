# Malloc

Custom shared library that replaces `malloc`, `free` and `realloc`.

## Run

```bash
make            # build libft_malloc_$HOSTTYPE.so + symlink libft_malloc.so
make test       # build the local tester
./test_malloc   # run all checks
```

Useful:

```bash
make re         # clean rebuild
make fclean     # remove objects, .so and tester
```

`srcs/main.c` is only a local tester. The deliverable is the `.so`.

---

## New concepts

### Page

A **page** is the smallest memory unit the operating system tracks.

On Linux it is usually **4096 bytes**. The kernel does not give you memory byte by byte. When you call `mmap`, it maps whole pages.

That is why every zone size in this project is a **multiple of the page size**:

- asking 1 byte still costs at least one page if you map alone
- our TINY/SMALL zones ask several pages once, then cut them into many small blocks

`sysconf(_SC_PAGESIZE)` returns that size.

### Zone

A **zone** is one `mmap` region. It starts with a `t_zone` header.

- **TINY / SMALL**: one big shared pool for many allocations
- **LARGE**: one zone = one allocation

### Block

A **block** is one user allocation inside a zone:

```
[ t_block header | user bytes returned by malloc ]
```

`malloc` returns the address **after** the header. `free` steps back 32 bytes to find it.

### Hex dump

A **hex dump** shows the raw bytes of memory.

Example:

```text
0x1000  4865 6C6C 6F00 0000  |Hello...|
```

- left: address
- middle: bytes in hexadecimal (`48` = `'H'`)
- right: printable ASCII, or `.` if not printable

`show_alloc_mem_ex` adds that view on top of the normal heap map.

---

## Project layout

```text
srcs/
  main.c                 # local tests only
  mandatory/             # required part
    malloc.c
    free.c
    realloc.c
    show_alloc_mem.c
  bonus/
    mutex.c
    calloc.c
    show_alloc_mem_ex.c
libft/                   # helpers used by the allocator (own Makefile)
  libft.h
  put_*.c / ft_*.c
includes/
  malloc.h
```

---

## Zone kinds

| Kind | Requested size | Zone size here | On free |
|---|---|---|---|
| TINY | 1 .. 128 | 16384 | mark block free; unmap zone if empty |
| SMALL | 129 .. 1024 | 106496 | same |
| LARGE | 1025+ | page multiple for that request | unmap immediately |

Limits: `TINY_SIZE = 128`, `SMALL_SIZE = 1024`, `BLOCKS_PER_ZONE = 100`.

Why pools exist: `malloc(4)` must not cost one full page and one `mmap` each time.

---

## Data structures

```c
t_zone                // at byte 0 of the mmap
  type                // TINY / SMALL / LARGE
  size                // mmap length
  next                // next zone in g_zones
  blocks              // first t_block in this zone

t_block               // just before the user pointer
  size                // payload size (multiple of 16)
  free                // 0 = used, 1 = reusable
  next                // next block in the same zone
  pad                 // unused; makes sizeof(t_block) == 32
```

Globals allowed by the subject:

- `g_zones` : list of zones
- `g_malloc_mutex` : thread-safety bonus

### Alignment and `pad`

Returned pointers are 16-byte aligned.

- `align_size` rounds the **payload size** up to a multiple of 16 so the next block also starts correctly
- `pad` makes the header 32 bytes. Without it, the first user pointer can land at byte 56 (`56 % 16 != 0`)

```text
0                  32                 64                 96                 128       144
+------------------+------------------+------------------+------------------+---------+
| t_zone           | t_block          | user A (32)      | t_block          | user B  |
| 32 B             | 32 B             | malloc(32)       | 32 B             | 16 B    |
+------------------+------------------+------------------+------------------+---------+
```

`malloc(32)` returns byte 64. `malloc(16)` returns byte 128.

---

## How the functions work

### `malloc(size)`

1. reject `size == 0` / overflow → `NULL`
2. align size
3. choose TINY / SMALL / LARGE
4. reuse a zone with space, or `mmap` a new one
5. place a block (reuse a free block, or append)
6. return payload pointer

### `free(ptr)`

1. `NULL` → nothing
2. unknown / already free → ignore
3. mark `free = 1`
4. LARGE, or empty TINY/SMALL → `munmap`

### `realloc(ptr, size)`

1. `ptr == NULL` → `malloc(size)`
2. `size == 0` → `free(ptr)`, return `NULL`
3. if current block is already big enough → same pointer
4. else allocate, copy, free old
5. if the new allocation fails → old block stays valid, return `NULL`

### `show_alloc_mem(void)`

Returns nothing (`void`). It **prints** the current heap.

It walks `g_zones`, sorts zones by address inside each kind (TINY, then SMALL, then LARGE), and prints only **live** blocks (`free == 0`):

```text
TINY : 0xA0000
0xA0040 - 0xA0060 : 32 bytes
SMALL : 0xAD000
0xAD040 - 0xAD110 : 208 bytes
LARGE : 0xB0000
0xB0040 - 0xB0840 : 2048 bytes
Total : 2288 bytes
```

- zone line: kind + start of the mmap
- block line: user start, user end, stored size
- `Total`: sum of live payload bytes

Printing uses `write` only. `printf` is forbidden inside the library.

### `show_alloc_mem_ex(void)` (bonus)

Same map as `show_alloc_mem`, then a hex dump of each live block (first 64 bytes). Useful to check that `calloc` really zeroed memory, or that `realloc` copied data.

---

## Error handling

| Case | Behavior |
|---|---|
| `malloc(0)` | `NULL` |
| size overflow / `mmap` fail | `NULL` |
| `free(NULL)` | no-op |
| invalid pointer / double free | ignored |
| `realloc` grow fails | old pointer kept, return `NULL` |
| `calloc` count*size overflow | `NULL` |
| empty zone after failed place | zone unmapped and unlinked |

---

## Allowed tools

Mandatory: `mmap`, `munmap`, `sysconf(_SC_PAGESIZE)` / `getpagesize`, `getrlimit`, libft-style helpers on `write`, `pthread` for the bonus.

`libft/` provides the helpers we need for this project: `put_str`, `put_ulong`, `put_hex`, `put_hex_byte`, `ft_memcpy`, `ft_memset`. Unused libft functions were left out on purpose.

---

## Bonuses

1. **Thread-safe** : `g_malloc_mutex` locks the public API. Internals use `alloc_unlocked` / `free_unlocked` so `realloc` does not deadlock.
2. **`calloc(count, size)`** : allocate and zero-fill.
3. **`show_alloc_mem_ex`** : heap map + hex dump.

---

## Tests

`make test && ./test_malloc` covers:

1. helpers, page multiples, first payload offset
2. TINY / SMALL / LARGE malloc
3. boundaries `128 / 129 / 1024 / 1025`
4. errors (`malloc(0)`, overflow, bad free, double free)
5. free reuse + LARGE unmap
6. realloc grow / shrink / same size / failure
7. `show_alloc_mem`
8. second TINY zone when the first pool is full
9. bonus `calloc` + `show_alloc_mem_ex`
10. bonus threads
11. TINY packing stress

Note: the tester links against this malloc, so `printf` itself may create an extra LARGE block in snapshots. That is expected.

### Why we do not assert exact size on every malloc

`free` only marks a block free. The next `malloc` reuses the first free block that is **large enough**, without shrinking it.

So after an earlier test has freed a SMALL block of 512 bytes, `malloc(129)` can return that same block. The stored size stays `512`, not the aligned request `144`. Checking `block->size == 144` would fail even though the allocator is correct.

That is why the local tester only checks alignment / zone kind where it is stable, and does not require the exact payload size when a larger free block may have been reused.
