#include "malloc.h"

static int	zone_is_empty(t_zone *zone)
{
	t_block	*block;

	block = zone->blocks;
	while (block)
	{
		if (!block->free)
			return (0);
		block = block->next;
	}
	return (1);
}

static void	remove_zone(t_zone *zone)
{
	t_zone	*prev;
	t_zone	*current;

	prev = NULL;
	current = g_zones;
	while (current)
	{
		if (current == zone)
		{
			if (prev)
				prev->next = current->next;
			else
				g_zones = current->next;
			munmap(zone, zone->size);
			return ;
		}
		prev = current;
		current = current->next;
	}
}

void	free(void *ptr)
{
	t_zone	*zone;
	t_block	*block;

	if (ptr == NULL)
		return ;
	block = find_block(ptr, &zone);
	if (block == NULL || block->free)
		return ;
	block->free = 1;
	if (zone->type == ZONE_LARGE)
		remove_zone(zone);
	else if (zone_is_empty(zone))
		remove_zone(zone);
}
