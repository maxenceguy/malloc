#include "malloc.h"
#include <stdio.h>
#include <stdint.h>
#include <pthread.h>
#include <unistd.h>

# define THREAD_COUNT 8
# define THREAD_LOOPS 200
# define STRESS_COUNT 120
# define TINY_FILL_MAX 200

static int	g_ok = 0;
static int	g_ko = 0;

/* Print a section banner. */
static void	section(const char *title)
{
	printf("\n\033[1m── %s ──\033[0m\n", title);
}

/* One check line: green OK or red FAIL. */
static void	check(const char *name, int ok)
{
	if (ok)
	{
		g_ok++;
		printf("  \033[32mOK\033[0m   %s\n", name);
	}
	else
	{
		g_ko++;
		printf("  \033[31mFAIL\033[0m %s\n", name);
	}
}

/* Same as check, with a short detail string when it fails. */
static void	check_detail(const char *name, int ok, const char *detail)
{
	if (ok)
	{
		g_ok++;
		printf("  \033[32mOK\033[0m   %s\n", name);
	}
	else
	{
		g_ko++;
		printf("  \033[31mFAIL\033[0m %s  (%s)\n", name, detail);
	}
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

/* SIZE_MAX without constant folding. */
static size_t	too_big(void)
{
	volatile size_t	n;

	n = SIZE_MAX;
	return (n);
}

/* Hide free from pedantic warnings. */
static void	call_free(void *ptr)
{
	free(ptr);
}

/* Hide realloc from pedantic warnings. */
static void	*call_realloc(void *ptr, size_t size)
{
	return (realloc(ptr, size));
}

/* Hide calloc from pedantic warnings. */
static void	*call_calloc(size_t count, size_t size)
{
	return (calloc(count, size));
}

/* Sum live payload bytes in g_zones. */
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

/* Count live blocks of one zone kind. */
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

/* Count mapped zones of one kind. */
static size_t	zone_count(t_zone_type type)
{
	t_zone	*zone;
	size_t	count;

	count = 0;
	malloc_lock();
	zone = g_zones;
	while (zone)
	{
		if (zone->type == type)
			count++;
		zone = zone->next;
	}
	malloc_unlock();
	return (count);
}

/* Thread worker: allocate and free in bursts. */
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

/* 1. Helpers, page multiples, first payload offset. */
static void	test_helpers(void)
{
	t_zone	*zone;
	void	*payload;
	t_block	*block;
	long	page;
	char	buf[64];

	section("1. Helpers");
	check("get_zone_type(1) = TINY", get_zone_type(1) == ZONE_TINY);
	check("get_zone_type(128) = TINY", get_zone_type(128) == ZONE_TINY);
	check("get_zone_type(129) = SMALL", get_zone_type(129) == ZONE_SMALL);
	check("get_zone_type(1024) = SMALL", get_zone_type(1024) == ZONE_SMALL);
	check("get_zone_type(1025) = LARGE", get_zone_type(1025) == ZONE_LARGE);
	check("align_size(1) = 16", align_size(1) == 16);
	check("align_size(16) = 16", align_size(16) == 16);
	check("align_size(20) = 32", align_size(20) == 32);
	check("align_size(200) = 208", align_size(200) == 208);
	page = sysconf(_SC_PAGESIZE);
	check("TINY zone multiple of page",
		page > 0 && zone_length(ZONE_TINY, 1) % (size_t)page == 0);
	check("SMALL zone multiple of page",
		page > 0 && zone_length(ZONE_SMALL, 200) % (size_t)page == 0);
	check("LARGE 1025 zone = 4096", zone_length(ZONE_LARGE, 1025) == 4096);
	zone = create_zone(ZONE_TINY, 1);
	if (!zone)
		check("create_zone TINY", 0);
	else
	{
		payload = place_block(zone, 32);
		block = payload ? (t_block *)payload - 1 : NULL;
		snprintf(buf, sizeof(buf), "offset=%zu",
			payload ? (size_t)((char *)payload - (char *)zone) : 0);
		check_detail("first payload at offset 64",
			payload && block && is_aligned(payload)
			&& (size_t)((char *)payload - (char *)zone) == 64
			&& block->size == 32, buf);
		munmap(zone, zone->size);
	}
}

/* 2. Basic malloc across the three kinds. */
static void	test_malloc_basic(void)
{
	void	*tiny;
	void	*small;
	void	*large;

	section("2. malloc");
	tiny = malloc(64);
	small = malloc(512);
	large = malloc(4096);
	check("malloc TINY aligned", is_aligned(tiny));
	check("malloc SMALL aligned", is_aligned(small));
	check("malloc LARGE aligned", is_aligned(large));
	check("three different pointers",
		tiny && small && large && tiny != small && small != large
		&& tiny != large);
	if (tiny)
		fill_bytes(tiny, 64);
	if (small)
		fill_bytes(small, 512);
	if (large)
		fill_bytes(large, 4096);
	check("read/write payloads",
		bytes_match(tiny, 64) && bytes_match(small, 512)
		&& bytes_match(large, 4096));
	free(tiny);
	free(small);
	free(large);
}

/* 3. Boundaries between TINY / SMALL / LARGE. */
static void	test_boundaries(void)
{
	void	*a;
	void	*b;
	void	*c;
	void	*d;
	t_block	*block;

	section("3. Size boundaries");
	a = malloc(128);
	b = malloc(129);
	c = malloc(1024);
	d = malloc(1025);
	check("malloc(128) aligned", is_aligned(a));
	check("malloc(129) aligned", is_aligned(b));
	check("malloc(1024) aligned", is_aligned(c));
	check("malloc(1025) aligned", is_aligned(d));
	block = a ? (t_block *)a - 1 : NULL;
	check("128 stored as TINY size 128",
		block && block->size == 128 && get_zone_type(block->size) == ZONE_TINY);
	block = b ? (t_block *)b - 1 : NULL;
	/* May reuse a larger free SMALL block from earlier tests. */
	check("129 stored as SMALL size >= 144",
		block && block->size >= 144
		&& get_zone_type(block->size) == ZONE_SMALL);
	block = c ? (t_block *)c - 1 : NULL;
	check("1024 stored as SMALL",
		block && block->size == 1024 && get_zone_type(block->size) == ZONE_SMALL);
	block = d ? (t_block *)d - 1 : NULL;
	check("1025 stored as LARGE size 1040",
		block && block->size == 1040 && get_zone_type(block->size) == ZONE_LARGE);
	free(a);
	free(b);
	free(c);
	free(d);
}

/* 4. Error and safety cases. */
static void	test_errors(void)
{
	void	*ptr;

	section("4. Errors");
	check("malloc(0) = NULL", malloc(0) == NULL);
	check("malloc(SIZE_MAX) = NULL", malloc(too_big()) == NULL);
	check("malloc near SIZE_MAX = NULL",
		malloc(too_big() - sizeof(t_block)) == NULL);
	call_free(NULL);
	check("free(NULL) safe", 1);
	call_free((void *)(uintptr_t)0x42);
	check("free(invalid) safe", 1);
	ptr = malloc(32);
	fill_bytes(ptr, 32);
	call_free(ptr);
	call_free(ptr);
	check("double free safe", 1);
	ptr = malloc(32);
	if (ptr)
		fill_bytes(ptr, 32);
	check("malloc still works after bad frees",
		is_aligned(ptr) && bytes_match(ptr, 32));
	free(ptr);
}

/* 5. Free reuse and LARGE unmap. */
static void	test_free(void)
{
	void	*a;
	void	*b;
	void	*c;
	void	*saved;
	void	*large;
	size_t	before;
	size_t	after;

	section("5. free");
	a = malloc(32);
	b = malloc(32);
	saved = a;
	call_free(a);
	c = malloc(32);
	check("TINY reuses freed block address", saved != NULL && c == saved);
	call_free(b);
	call_free(c);
	before = live_blocks(ZONE_LARGE);
	large = malloc(2048);
	check("LARGE appears as live block",
		is_aligned(large) && live_blocks(ZONE_LARGE) == before + 1);
	free(large);
	after = live_blocks(ZONE_LARGE);
	check("LARGE gone after free", after == before);
}

/* 6. realloc paths. */
static void	test_realloc(void)
{
	unsigned char	*p;
	unsigned char	*q;
	void			*same;

	section("6. realloc");
	p = malloc(8);
	fill_bytes(p, 8);
	q = call_realloc(p, 64);
	check("grow keeps first bytes", bytes_match(q, 8));
	same = call_realloc(q, 32);
	check("shrink in place keeps pointer", same == q && bytes_match(same, 8));
	p = call_realloc(same, 32);
	check("same size keeps pointer", p == same);
	call_free(p);
	p = call_realloc(NULL, 24);
	check("realloc(NULL) acts like malloc", is_aligned(p));
	if (p)
		p[0] = 42;
	q = call_realloc(p, too_big());
	check("failed grow keeps old block",
		q == NULL && p && p[0] == 42);
	p = call_realloc(p, 0);
	check("realloc(ptr, 0) = NULL", p == NULL);
}

/* 7. show_alloc_mem: live growth and freed blocks disappear from total. */
static void	test_show(void)
{
	void	*tiny;
	void	*small;
	void	*large;
	size_t	before;
	size_t	mid;

	section("7. show_alloc_mem");
	before = live_bytes();
	tiny = malloc(32);
	small = malloc(200);
	large = malloc(2048);
	mid = live_bytes();
	check("live bytes grow after 3 allocs",
		tiny && small && large && mid >= before + 2288);
	fflush(stdout);
	printf("  snapshot:\n");
	fflush(stdout);
	show_alloc_mem();
	check("show_alloc_mem runs", 1);
	free(tiny);
	free(small);
	free(large);
	check("live bytes restored after free", live_bytes() == before);
}

/* 8. Filling a TINY zone eventually creates another zone. */
static void	test_second_tiny_zone(void)
{
	void	*ptrs[TINY_FILL_MAX];
	size_t	zones_before;
	size_t	i;
	size_t	n;
	int		ok;

	section("8. Second TINY zone");
	ok = 1;
	ptrs[0] = malloc(TINY_SIZE);
	if (!is_aligned(ptrs[0]))
		ok = 0;
	zones_before = zone_count(ZONE_TINY);
	n = 1;
	while (n < TINY_FILL_MAX && zone_count(ZONE_TINY) == zones_before)
	{
		ptrs[n] = malloc(TINY_SIZE);
		if (!is_aligned(ptrs[n]))
			ok = 0;
		n++;
	}
	check("max-size TINY allocs stay aligned", ok);
	check("a full TINY pool opens another zone",
		n > 100 && zone_count(ZONE_TINY) > zones_before);
	i = 0;
	while (i < n)
	{
		free(ptrs[i]);
		i++;
	}
}

/* 9. Bonus calloc + hex dump. */
static void	test_bonus_calloc(void)
{
	unsigned char	*p;

	section("9. Bonus calloc / dump");
	p = calloc(4, 8);
	check("calloc(4, 8) zeroed + aligned",
		is_aligned(p) && bytes_zero(p, 32));
	check("calloc overflow = NULL",
		call_calloc(too_big(), too_big()) == NULL);
	check("calloc(0, 8) = NULL", calloc(0, 8) == NULL);
	if (p)
	{
		fill_bytes(p, 16);
		fflush(stdout);
		printf("  hex dump:\n");
		fflush(stdout);
		show_alloc_mem_ex();
		free(p);
	}
	check("show_alloc_mem_ex runs", 1);
}

/* 10. Bonus threads. */
static void	test_bonus_threads(void)
{
	pthread_t	ids[THREAD_COUNT];
	size_t		args[THREAD_COUNT];
	size_t		i;
	int			ok;

	section("10. Bonus threads");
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
	check("8 threads alloc/free without crash", ok);
}

/* 11. Many small TINY allocs. */
static void	test_stress(void)
{
	void	*ptrs[STRESS_COUNT];
	size_t	before;
	size_t	i;
	int		ok;

	section("11. Stress");
	before = live_blocks(ZONE_TINY);
	ok = 1;
	i = 0;
	while (i < STRESS_COUNT)
	{
		ptrs[i] = malloc(16);
		if (!is_aligned(ptrs[i]))
			ok = 0;
		i++;
	}
	check("120 x malloc(16)",
		ok && live_blocks(ZONE_TINY) == before + STRESS_COUNT);
	i = 0;
	while (i < STRESS_COUNT)
	{
		free(ptrs[i]);
		i++;
	}
	check("free all 120", live_blocks(ZONE_TINY) == before);
}

int	main(void)
{
	printf("\033[1mft_malloc tester\033[0m\n");
	test_helpers();
	test_malloc_basic();
	test_boundaries();
	test_errors();
	test_free();
	test_realloc();
	test_show();
	test_second_tiny_zone();
	test_bonus_calloc();
	test_bonus_threads();
	test_stress();
	printf("\n\033[1m──────── summary ────────\033[0m\n");
	printf("  passed : %d\n", g_ok);
	printf("  failed : %d\n", g_ko);
	printf("  total  : %d\n", g_ok + g_ko);
	if (g_ko == 0)
		printf("  \033[32mALL OK\033[0m\n");
	else
		printf("  \033[31mSOME FAILED\033[0m\n");
	return (g_ko ? 1 : 0);
}
