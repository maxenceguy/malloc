#include "malloc.h"
#include "utils.h"
#include <unistd.h>

/* Return the printable name of a zone type. */
static const char	*type_name(t_zone_type type)
{
	if (type == ZONE_TINY)
		return ("TINY");
	if (type == ZONE_SMALL)
		return ("SMALL");
	return ("LARGE");
}

/* Find the next zone of this type with the lowest address above prev. */
static t_zone	*next_zone(t_zone_type type, t_zone *prev)
{
	t_zone	*zone;
	t_zone	*best;

	best = NULL;
	zone = g_zones;
	while (zone)
	{
		if (zone->type == type
			&& (prev == NULL || (char *)zone > (char *)prev)
			&& (best == NULL || (char *)zone < (char *)best))
			best = zone;
		zone = zone->next;
	}
	return (best);
}

/* Print up to 64 bytes of a block as a hex dump. */
static void	print_hex_dump(unsigned char *data, size_t size)
{
	size_t	i;
	size_t	col;
	size_t	limit;

	limit = size;
	if (limit > 64)
		limit = 64;
	i = 0;
	while (i < limit)
	{
		put_str("    ");
		put_hex((unsigned long)(data + i));
		put_str("  ");
		col = 0;
		while (col < 16 && i + col < size)
		{
			put_hex_byte(data[i + col]);
			if (col % 2 == 1)
				write(1, " ", 1);
			col++;
		}
		while (col < 16)
		{
			put_str("  ");
			if (col % 2 == 1)
				write(1, " ", 1);
			col++;
		}
		put_str(" |");
		col = 0;
		while (col < 16 && i + col < size)
		{
			if (data[i + col] >= 32 && data[i + col] <= 126)
				write(1, (char *)data + i + col, 1);
			else
				write(1, ".", 1);
			col++;
		}
		put_str("|\n");
		i += 16;
	}
	if (size > limit)
	{
		put_str("    ... (");
		put_ulong((unsigned long)(size - limit));
		put_str(" more bytes)\n");
	}
}

/* Print one zone header and its live blocks; optionally dump their bytes. */
static size_t	print_zone(t_zone *zone, int dump)
{
	t_block	*block;
	char	*start;
	char	*end;
	size_t	total;

	put_str(type_name(zone->type));
	put_str(" : ");
	put_hex((unsigned long)zone);
	put_str("\n");
	total = 0;
	block = zone->blocks;
	while (block)
	{
		if (!block->free)
		{
			start = (char *)(block + 1);
			end = start + block->size;
			put_hex((unsigned long)start);
			put_str(" - ");
			put_hex((unsigned long)end);
			put_str(" : ");
			put_ulong((unsigned long)block->size);
			put_str(" bytes\n");
			if (dump)
				print_hex_dump((unsigned char *)start, block->size);
			total += block->size;
		}
		block = block->next;
	}
	return (total);
}

/* Walk TINY then SMALL then LARGE and print every live allocation. */
void	show_heap(int with_dump)
{
	const t_zone_type	types[3] = {ZONE_TINY, ZONE_SMALL, ZONE_LARGE};
	t_zone				*zone;
	size_t				total;
	int					i;

	total = 0;
	i = 0;
	while (i < 3)
	{
		zone = next_zone(types[i], NULL);
		while (zone)
		{
			total += print_zone(zone, with_dump);
			zone = next_zone(types[i], zone);
		}
		i++;
	}
	put_str("Total : ");
	put_ulong((unsigned long)total);
	put_str(" bytes\n");
}

/* Print the current heap map: zones, live blocks, and total bytes. */
void	show_alloc_mem(void)
{
	malloc_lock();
	show_heap(0);
	malloc_unlock();
}
