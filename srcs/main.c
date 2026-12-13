#include "malloc.h"
#include <stdio.h>
#include <stdint.h>

static int	g_total = 0;
static int	g_failed = 0;

static void	section(const char *title)
{
	printf("\n%s\n", title);
	printf("----------------------------------------\n");
}

static void	check(const char *name, const char *expected, const char *got, int ok)
{
	g_total++;
	printf("• %s\n", name);
	printf("  attendu : %s\n", expected);
	printf("  obtenu  : %s\n", got);
	printf("  %s\n\n", ok ? "OK" : "FAIL");
	if (!ok)
		g_failed++;
}

static const char	*zone_name(t_zone_type type)
{
	if (type == ZONE_TINY)
		return ("TINY");
	if (type == ZONE_SMALL)
		return ("SMALL");
	return ("LARGE");
}

static int	is_aligned(void *ptr)
{
	return (ptr != NULL && ((uintptr_t)ptr % 16) == 0);
}

static void	check_zone(size_t size, t_zone_type expected)
{
	char		label[64];
	t_zone_type	got;

	(void)snprintf(label, sizeof(label), "get_zone_type(%zu)", size);
	got = get_zone_type(size);
	check(label, zone_name(expected), zone_name(got), got == expected);
}

static void	check_length(const char *name, t_zone_type type, size_t size,
		size_t expected)
{
	char	exp[32];
	char	got_buf[32];
	size_t	got;

	got = zone_length(type, size);
	(void)snprintf(exp, sizeof(exp), "%zu", expected);
	(void)snprintf(got_buf, sizeof(got_buf), "%zu", got);
	check(name, exp, got_buf, got == expected);
}

static void	check_create(const char *name, t_zone_type type, size_t size,
		size_t expected_len)
{
	t_zone	*zone;
	char	exp[64];
	char	got_buf[64];

	zone = create_zone(type, size);
	(void)snprintf(exp, sizeof(exp), "%s, %zu", zone_name(type), expected_len);
	if (zone == NULL)
		check(name, exp, "NULL", 0);
	else
	{
		(void)snprintf(got_buf, sizeof(got_buf), "%s, %zu",
			zone_name(zone->type), zone->size);
		check(name, exp, got_buf,
			zone->type == type && zone->size == expected_len
			&& zone->next == NULL);
		munmap(zone, zone->size);
	}
}

static void	check_place(void)
{
	t_zone	*zone;
	char	*payload;
	char	got[80];
	void	*too_big;
	size_t	offset;
	t_block	*block;

	zone = create_zone(ZONE_TINY, 1);
	if (zone == NULL)
	{
		check("place_block dans une TINY", "decalage 64, octet A, taille 32",
			"zone NULL", 0);
		return ;
	}
	too_big = place_block(zone, zone->size);
	check("place_block plus grand que la zone", "NULL",
		too_big == NULL ? "NULL" : "pointeur", too_big == NULL);
	payload = place_block(zone, 32);
	if (payload == NULL)
		check("place_block(32)", "decalage 64, octet A, taille 32", "NULL", 0);
	else
	{
		payload[0] = 'A';
		offset = (size_t)(payload - (char *)zone);
		block = (t_block *)payload - 1;
		(void)snprintf(got, sizeof(got), "decalage %zu, octet %c, taille %zu",
			offset, payload[0], block->size);
		check("place_block(32)", "decalage 64, octet A, taille 32", got,
			offset == 64 && payload[0] == 'A' && block->size == 32
			&& block->next == NULL && block->free == 0);
	}
	munmap(zone, zone->size);
}

static void	describe_alloc(char *dst, size_t n, void *ptr, size_t size)
{
	if (ptr == NULL)
		(void)snprintf(dst, n, "NULL");
	else
		(void)snprintf(dst, n, "%s  %p  %s",
			zone_name(get_zone_type(size)), ptr,
			is_aligned(ptr) ? "aligne" : "NON aligne");
}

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

static size_t	too_big(void)
{
	volatile size_t	n;

	n = SIZE_MAX;
	return (n);
}

static void	*call_realloc(void *ptr, size_t size)
{
	return (realloc(ptr, size));
}

static void	format_bytes(char *dst, size_t n, unsigned char *data, size_t count)
{
	size_t	i;
	size_t	pos;

	if (data == NULL)
	{
		(void)snprintf(dst, n, "NULL");
		return ;
	}
	dst[0] = '\0';
	i = 0;
	pos = 0;
	while (i < count && pos + 4 < n)
	{
		pos += (size_t)snprintf(dst + pos, n - pos, "%s%u",
				i ? " " : "", data[i]);
		i++;
	}
}

int	main(void)
{
	void			*tiny;
	void			*small;
	void			*large;
	void			*ptr;
	unsigned char	*block;
	char			got[128];
	int				ok;

	section("1. Zones : TINY, SMALL, LARGE");
	printf("TINY  : 1 a %d octets\n", TINY_SIZE);
	printf("SMALL : %d a %d octets\n", TINY_SIZE + 1, SMALL_SIZE);
	printf("LARGE : %d octets et plus\n\n", SMALL_SIZE + 1);
	check_zone(1, ZONE_TINY);
	check_zone(TINY_SIZE, ZONE_TINY);
	check_zone((size_t)TINY_SIZE + 1, ZONE_SMALL);
	check_zone(SMALL_SIZE, ZONE_SMALL);
	check_zone((size_t)SMALL_SIZE + 1, ZONE_LARGE);
	check_length("zone TINY, 100 blocs", ZONE_TINY, 1, 16384);
	check_length("zone SMALL, 100 blocs", ZONE_SMALL, 200, 106496);
	check_length("zone LARGE de 1025 octets", ZONE_LARGE, 1025, 4096);
	check_create("create_zone TINY", ZONE_TINY, 1, 16384);
	check_create("create_zone SMALL", ZONE_SMALL, 200, 106496);
	check_create("create_zone LARGE", ZONE_LARGE, 1025, 4096);
	check_place();

	section("2. Allocations vivantes en meme temps");
	tiny = malloc(128);
	small = malloc(200);
	large = malloc(2048);
	describe_alloc(got, sizeof(got), tiny, 128);
	check("malloc(128)", "TINY, non NULL, aligne sur 16", got,
		tiny != NULL && is_aligned(tiny));
	describe_alloc(got, sizeof(got), small, 200);
	check("malloc(200)", "SMALL, non NULL, aligne sur 16", got,
		small != NULL && is_aligned(small));
	describe_alloc(got, sizeof(got), large, 2048);
	check("malloc(2048)", "LARGE, non NULL, aligne sur 16", got,
		large != NULL && is_aligned(large));
	ok = tiny && small && large && tiny != small && small != large
		&& tiny != large;
	(void)snprintf(got, sizeof(got), "%p | %p | %p", tiny, small, large);
	check("trois adresses en meme temps", "trois adresses differentes", got, ok);
	if (tiny)
		fill_bytes(tiny, 128);
	if (small)
		fill_bytes(small, 200);
	if (large)
		fill_bytes(large, 2048);
	ok = bytes_match(tiny, 128) && bytes_match(small, 200)
		&& bytes_match(large, 2048);
	check("ecriture de tous les octets demandes",
		"chaque octet relu a la meme valeur",
		ok ? "identiques" : "donnees differentes", ok);
	free(tiny);
	free(small);
	free(large);

	section("3. Erreurs et overflow");
	ptr = malloc(0);
	check("malloc(0)", "NULL", ptr == NULL ? "NULL" : "pointeur", ptr == NULL);
	ptr = malloc(too_big());
	check("malloc(SIZE_MAX)", "NULL", ptr == NULL ? "NULL" : "pointeur",
		ptr == NULL);
	ptr = malloc(too_big() - sizeof(t_block));
	check("malloc(SIZE_MAX - taille de l'en-tete)", "NULL",
		ptr == NULL ? "NULL" : "pointeur", ptr == NULL);
	free(NULL);
	check("free(NULL)", "aucun crash", "aucun crash", 1);
	ptr = malloc(32);
	describe_alloc(got, sizeof(got), ptr, 32);
	ok = ptr != NULL && is_aligned(ptr);
	if (ptr)
		fill_bytes(ptr, 32);
	ok = ok && bytes_match(ptr, 32);
	check("malloc(32) apres les overflows", "TINY, non NULL, aligne, octets intacts",
		got, ok);
	free(ptr);

	section("4. realloc");
	block = malloc(8);
	if (block)
		fill_bytes(block, 8);
	block = call_realloc(block, 32);
	ok = bytes_match(block, 8);
	format_bytes(got, sizeof(got), block, 8);
	check("realloc agrandit 8 -> 32", "1 2 3 4 5 6 7 8", got, ok);
	block = call_realloc(block, 4);
	ok = bytes_match(block, 4);
	format_bytes(got, sizeof(got), block, 4);
	check("realloc retrecit 32 -> 4", "1 2 3 4", got, ok);
	free(block);
	ptr = call_realloc(NULL, 24);
	describe_alloc(got, sizeof(got), ptr, 24);
	check("realloc(NULL, 24)", "TINY, non NULL, aligne sur 16", got,
		ptr != NULL && is_aligned(ptr));
	if (ptr)
		((unsigned char *)ptr)[0] = 42;
	block = call_realloc(ptr, too_big());
	ok = ptr != NULL && block == NULL && ((unsigned char *)ptr)[0] == 42;
	if (ptr)
		(void)snprintf(got, sizeof(got), "retour %s, premier octet %u",
			block == NULL ? "NULL" : "pointeur",
			((unsigned char *)ptr)[0]);
	else
		(void)snprintf(got, sizeof(got), "ancien pointeur NULL");
	check("realloc vers SIZE_MAX", "NULL, et l'ancien octet 42 reste en place",
		got, ok);
	block = call_realloc(ptr, 0);
	check("realloc(ptr, 0)", "NULL", block == NULL ? "NULL" : "pointeur",
		block == NULL);

	printf("----------------------------------------\n");
	printf("%d/%d tests OK\n", g_total - g_failed, g_total);
	if (g_failed)
		printf("%d test(s) en echec\n", g_failed);
	return (g_failed ? 1 : 0);
}
