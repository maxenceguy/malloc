#include "malloc.h"
#include <stdio.h>
#include <stdint.h>
#include <pthread.h>

# define THREAD_COUNT 8
# define THREAD_LOOPS 200
# define STRESS_COUNT 120

static int	g_total = 0;
static int	g_failed = 0;

/* Print a section title. */
static void	section(const char *title)
{
	printf("\n== %s ==\n", title);
}

/* Record one assertion and print expected vs got. */
static void	check(const char *name, const char *expected, const char *got, int ok)
{
	g_total++;
	printf("[%s] %s\n", ok ? "OK" : "FAIL", name);
	printf("  expected : %s\n", expected);
	printf("  got      : %s\n", got);
	if (!ok)
		g_failed++;
}

/* Zone type name for messages. */
static const char	*zone_name(t_zone_type type)
{
	if (type == ZONE_TINY)
		return ("TINY");
	if (type == ZONE_SMALL)
		return ("SMALL");
	return ("LARGE");
}

/* Return 1 if ptr is non-NULL and 16-byte aligned. */
static int	is_aligned(void *ptr)
{
	return (ptr != NULL && ((uintptr_t)ptr % 16) == 0);
}

/* Write a predictable pattern into a buffer. */
static void	fill_bytes(unsigned char *data, size_t n)
{
	size_t	i;

	i = 0;
	while (i < n)
	{
		data[i] = (unsigned char)(i + 1);
		i++;
	}
}

/* Return 1 if the buffer still matches fill_bytes. */
static int	bytes_match(unsigned char *data, size_t n)
{
	size_t	i;

	if (data == NULL)
		return (0);
	i = 0;
	while (i < n)
	{
		if (data[i] != (unsigned char)(i + 1))
			return (0);
		i++;
	}
	return (1);
}

/* Return 1 if every byte is zero. */
static int	bytes_zero(unsigned char *data, size_t n)
{
	size_t	i;

	if (data == NULL)
		return (0);
	i = 0;
	while (i < n)
	{
		if (data[i] != 0)
			return (0);
		i++;
	}
	return (1);
}

/* SIZE_MAX without the compiler folding overflow checks away. */
static size_t	too_big(void)
{
	volatile size_t	n;

	n = SIZE_MAX;
	return (n);
}

/* Hide free from -Wuse-after-free / -Wfree-nonheap-object. */
static void	call_free(void *ptr)
{
	free(ptr);
}

/* Hide realloc from -Wuse-after-free. */
static void	*call_realloc(void *ptr, size_t size)
{
	return (realloc(ptr, size));
}

/* Hide calloc from -Walloc-size-larger-than. */
static void	*call_calloc(size_t count, size_t size)
{
	return (calloc(count, size));
}

/* Sum live payload bytes currently tracked in g_zones. */
static size_t	live_bytes(void)
{
	t_zone	*zone;
	t_block	*block;
	size_t	total;

	total = 0;
	malloc_lock();
	zone = g_zones;
	while (zone)
	{
		block = zone->blocks;
		while (block)
		{
			if (!block->free)
				total += block->size;
			block = block->next;
		}
		zone = zone->next;
	}
	malloc_unlock();
	return (total);
}

/* Count live blocks of a given zone type. */
static size_t	live_blocks(t_zone_type type)
{
	t_zone	*zone;
	t_block	*block;
	size_t	count;

	count = 0;
	malloc_lock();
	zone = g_zones;
	while (zone)
	{
		if (zone->type == type)
		{
			block = zone->blocks;
			while (block)
			{
				if (!block->free)
					count++;
				block = block->next;
			}
		}
		zone = zone->next;
	}
	malloc_unlock();
	return (count);
}

/* Worker used by the thread-safety stress test. */
static void	*thread_worker(void *arg)
{
	size_t	id;
	size_t	i;
	void	*ptrs[16];
	size_t	n;

	id = *(size_t *)arg;
	i = 0;
	while (i < THREAD_LOOPS)
	{
		n = 0;
		while (n < 16)
		{
			ptrs[n] = malloc(16 + (id % 64));
			n++;
		}
		n = 0;
		while (n < 16)
		{
			free(ptrs[n]);
			n++;
		}
		i++;
	}
	return (NULL);
}

/* 1. Classification helpers and zone sizes. */
static void	test_zones(void)
{
	t_zone	*zone;
	char	got[64];
	void	*payload;
	t_block	*block;

	section("1. Zones and helpers");
	check("get_zone_type(1)", "TINY",
		zone_name(get_zone_type(1)), get_zone_type(1) == ZONE_TINY);
	check("get_zone_type(128)", "TINY",
		zone_name(get_zone_type(TINY_SIZE)),
		get_zone_type(TINY_SIZE) == ZONE_TINY);
	check("get_zone_type(129)", "SMALL",
		zone_name(get_zone_type(TINY_SIZE + 1)),
		get_zone_type(TINY_SIZE + 1) == ZONE_SMALL);
	check("get_zone_type(1024)", "SMALL",
		zone_name(get_zone_type(SMALL_SIZE)),
		get_zone_type(SMALL_SIZE) == ZONE_SMALL);
	check("get_zone_type(1025)", "LARGE",
		zone_name(get_zone_type(SMALL_SIZE + 1)),
		get_zone_type(SMALL_SIZE + 1) == ZONE_LARGE);
	check("align_size(20)", "32",
		align_size(20) == 32 ? "32" : "other", align_size(20) == 32);
	snprintf(got, sizeof(got), "%zu", zone_length(ZONE_TINY, 1));
	check("zone_length TINY", "16384", got, zone_length(ZONE_TINY, 1) == 16384);
	snprintf(got, sizeof(got), "%zu", zone_length(ZONE_SMALL, 200));
	check("zone_length SMALL", "106496", got,
		zone_length(ZONE_SMALL, 200) == 106496);
	snprintf(got, sizeof(got), "%zu", zone_length(ZONE_LARGE, 1025));
	check("zone_length LARGE 1025", "4096", got,
		zone_length(ZONE_LARGE, 1025) == 4096);
	zone = create_zone(ZONE_TINY, 1);
	if (zone == NULL)
		check("create_zone + place_block", "payload at +64", "NULL zone", 0);
	else
	{
		payload = place_block(zone, 32);
		block = payload ? (t_block *)payload - 1 : NULL;
		snprintf(got, sizeof(got), "offset %zu size %zu",
			payload ? (size_t)((char *)payload - (char *)zone) : 0,
			block ? block->size : 0);
		check("create_zone + place_block(32)", "offset 64 size 32", got,
			payload && (size_t)((char *)payload - (char *)zone) == 64
			&& block && block->size == 32 && is_aligned(payload));
		munmap(zone, zone->size);
	}
}

/* 2. Live allocations across the three zone kinds. */
static void	test_malloc_basic(void)
{
	void	*tiny;
	void	*small;
	void	*large;
	char	got[128];
	int		ok;

	section("2. malloc TINY / SMALL / LARGE");
	tiny = malloc(128);
	small = malloc(200);
	large = malloc(2048);
	snprintf(got, sizeof(got), "%s %p",
		tiny && is_aligned(tiny) ? "ok" : "bad", tiny);
	check("malloc(128)", "aligned TINY pointer", got,
		tiny && is_aligned(tiny));
	snprintf(got, sizeof(got), "%s %p",
		small && is_aligned(small) ? "ok" : "bad", small);
	check("malloc(200)", "aligned SMALL pointer", got,
		small && is_aligned(small));
	snprintf(got, sizeof(got), "%s %p",
		large && is_aligned(large) ? "ok" : "bad", large);
	check("malloc(2048)", "aligned LARGE pointer", got,
		large && is_aligned(large));
	ok = tiny && small && large && tiny != small && small != large
		&& tiny != large;
	snprintf(got, sizeof(got), "%p | %p | %p", tiny, small, large);
	check("three distinct addresses", "three different pointers", got, ok);
	if (tiny)
		fill_bytes(tiny, 128);
	if (small)
		fill_bytes(small, 200);
	if (large)
		fill_bytes(large, 2048);
	ok = bytes_match(tiny, 128) && bytes_match(small, 200)
		&& bytes_match(large, 2048);
	check("read/write full payloads", "pattern preserved",
		ok ? "match" : "mismatch", ok);
	free(tiny);
	free(small);
	free(large);
}

/* 3. Edge cases and invalid frees. */
static void	test_errors(void)
{
	void	*ptr;
	void	*bogus;

	section("3. Errors and edge cases");
	ptr = malloc(0);
	check("malloc(0)", "NULL", ptr == NULL ? "NULL" : "pointer", ptr == NULL);
	ptr = malloc(too_big());
	check("malloc(SIZE_MAX)", "NULL", ptr == NULL ? "NULL" : "pointer",
		ptr == NULL);
	ptr = malloc(too_big() - sizeof(t_block));
	check("malloc near SIZE_MAX", "NULL", ptr == NULL ? "NULL" : "pointer",
		ptr == NULL);
	call_free(NULL);
	check("free(NULL)", "no crash", "no crash", 1);
	bogus = (void *)(uintptr_t)0x42;
	call_free(bogus);
	check("free(invalid)", "ignored, no crash", "no crash", 1);
	ptr = malloc(32);
	fill_bytes(ptr, 32);
	call_free(ptr);
	call_free(ptr);
	check("double free", "ignored, no crash", "no crash", 1);
	ptr = malloc(32);
	if (ptr)
		fill_bytes(ptr, 32);
	check("malloc after bad frees", "aligned usable pointer",
		ptr && is_aligned(ptr) && bytes_match(ptr, 32) ? "ok" : "fail",
		ptr && is_aligned(ptr) && bytes_match(ptr, 32));
	free(ptr);
}

/* 4. Free must recycle space inside a TINY zone. */
static void	test_free_reuse(void)
{
	void	*a;
	void	*b;
	void	*c;
	void	*saved;
	char	got[64];

	section("4. free reuse");
	a = malloc(32);
	b = malloc(32);
	saved = a;
	call_free(a);
	c = malloc(32);
	snprintf(got, sizeof(got), "saved=%p c=%p", saved, c);
	check("malloc after free reuses block", "same address as freed block", got,
		saved != NULL && c == saved);
	call_free(b);
	call_free(c);
}

/* 5. realloc paths. */
static void	test_realloc(void)
{
	unsigned char	*block;
	unsigned char	*grown;
	void			*ptr;
	char			got[64];
	int				ok;

	section("5. realloc");
	block = malloc(8);
	fill_bytes(block, 8);
	grown = call_realloc(block, 64);
	ok = bytes_match(grown, 8);
	check("realloc grow 8 -> 64", "first 8 bytes preserved",
		ok ? "preserved" : "lost", ok);
	block = call_realloc(grown, 4);
	ok = bytes_match(block, 4);
	check("realloc shrink 64 -> 4", "first 4 bytes preserved",
		ok ? "preserved" : "lost", ok);
	call_free(block);
	ptr = call_realloc(NULL, 24);
	check("realloc(NULL, 24)", "acts like malloc",
		ptr && is_aligned(ptr) ? "ok" : "fail", ptr && is_aligned(ptr));
	if (ptr)
		((unsigned char *)ptr)[0] = 42;
	grown = call_realloc(ptr, too_big());
	ok = ptr != NULL && grown == NULL && ((unsigned char *)ptr)[0] == 42;
	snprintf(got, sizeof(got), "ret=%s byte=%u",
		grown == NULL ? "NULL" : "ptr",
		ptr ? ((unsigned char *)ptr)[0] : 0);
	check("realloc(SIZE_MAX) keeps old block", "NULL, old byte 42", got, ok);
	block = call_realloc(ptr, 0);
	check("realloc(ptr, 0)", "NULL after free",
		block == NULL ? "NULL" : "pointer", block == NULL);
}

/* 6. show_alloc_mem visibility. */
static void	test_show_alloc_mem(void)
{
	void	*tiny;
	void	*small;
	void	*large;
	size_t	before;
	size_t	after;
	char	got[64];

	section("6. show_alloc_mem");
	before = live_bytes();
	tiny = malloc(32);
	small = malloc(200);
	large = malloc(2048);
	after = live_bytes();
	snprintf(got, sizeof(got), "delta %zu (tiny/small/large live)",
		after - before);
	check("live bytes grow by ~32+208+2048", "delta >= 2288", got,
		tiny && small && large && (after - before) >= 2288);
	fflush(stdout);
	printf("  heap snapshot:\n");
	fflush(stdout);
	show_alloc_mem();
	check("show_alloc_mem prints", "no crash", "printed", 1);
	free(tiny);
	free(small);
	free(large);
	after = live_bytes();
	snprintf(got, sizeof(got), "live=%zu before=%zu", after, before);
	check("free restores previous live total", "same live_bytes as before",
		got, after == before);
}

/* 7. Bonus calloc and hex dump. */
static void	test_bonus_calloc_dump(void)
{
	unsigned char	*block;
	char			got[64];

	section("7. Bonus calloc / show_alloc_mem_ex");
	block = calloc(4, 8);
	snprintf(got, sizeof(got), "%s",
		block && is_aligned(block) && bytes_zero(block, 32) ? "zeroed" : "bad");
	check("calloc(4, 8)", "32 zeroed aligned bytes", got,
		block && is_aligned(block) && bytes_zero(block, 32));
	check("calloc overflow", "NULL",
		call_calloc(too_big(), too_big()) == NULL ? "NULL" : "pointer",
		call_calloc(too_big(), too_big()) == NULL);
	if (block)
	{
		fill_bytes(block, 16);
		fflush(stdout);
		printf("  hex dump snapshot:\n");
		fflush(stdout);
		show_alloc_mem_ex();
		free(block);
	}
	check("show_alloc_mem_ex", "prints dump without crash", "printed", 1);
}

/* 8. Bonus thread-safety stress. */
static void	test_bonus_threads(void)
{
	pthread_t	ids[THREAD_COUNT];
	size_t		args[THREAD_COUNT];
	size_t		i;
	int			ok;

	section("8. Bonus threads");
	ok = 1;
	i = 0;
	while (i < THREAD_COUNT)
	{
		args[i] = i;
		if (pthread_create(&ids[i], NULL, thread_worker, &args[i]) != 0)
			ok = 0;
		i++;
	}
	i = 0;
	while (i < THREAD_COUNT)
	{
		if (pthread_join(ids[i], NULL) != 0)
			ok = 0;
		i++;
	}
	check("8 threads x 200 alloc/free bursts", "no crash, joins ok",
		ok ? "ok" : "fail", ok);
}

/* 9. Many small allocs stay in one TINY zone until it fills. */
static void	test_stress_tiny(void)
{
	void	*ptrs[STRESS_COUNT];
	size_t	i;
	size_t	tiny_before;
	size_t	tiny_after;
	char	got[64];
	int		ok;

	section("9. Stress TINY packing");
	tiny_before = live_blocks(ZONE_TINY);
	i = 0;
	ok = 1;
	while (i < STRESS_COUNT)
	{
		ptrs[i] = malloc(16);
		if (ptrs[i] == NULL || !is_aligned(ptrs[i]))
			ok = 0;
		i++;
	}
	tiny_after = live_blocks(ZONE_TINY);
	snprintf(got, sizeof(got), "live TINY %zu -> %zu", tiny_before, tiny_after);
	check("120 x malloc(16)", "all aligned, TINY live += 120", got,
		ok && tiny_after == tiny_before + STRESS_COUNT);
	i = 0;
	while (i < STRESS_COUNT)
	{
		free(ptrs[i]);
		i++;
	}
	tiny_after = live_blocks(ZONE_TINY);
	snprintf(got, sizeof(got), "live TINY %zu (was %zu)", tiny_after, tiny_before);
	check("free all 120", "TINY live back to previous", got,
		tiny_after == tiny_before);
}

int	main(void)
{
	test_zones();
	test_malloc_basic();
	test_errors();
	test_free_reuse();
	test_realloc();
	test_show_alloc_mem();
	test_bonus_calloc_dump();
	test_bonus_threads();
	test_stress_tiny();
	printf("\n----------------------------------------\n");
	printf("%d/%d tests OK\n", g_total - g_failed, g_total);
	if (g_failed)
		printf("%d test(s) failed\n", g_failed);
	return (g_failed ? 1 : 0);
}
