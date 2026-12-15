#include "malloc.h"

/* Return 1 if every block in the zone is free. */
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

/* Return 1 if another zone of the same type exists (besides zone). */
static int	has_other_zone(t_zone *zone)
{
	t_zone	*current;

	current = g_zones;
	while (current)
	{
		if (current != zone && current->type == zone->type)
			return (1);
		current = current->next;
	}
	return (0);
}

/* Unlink a zone from g_zones and return its mapping to the kernel. */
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

/* Mark a block free. LARGE is always unmapped.
 * TINY/SMALL: keep one empty zone for reuse (eval page faults),
 * munmap extras when another zone of the same type still exists. */
void	free_unlocked(void *ptr)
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
	else if (zone_is_empty(zone) && has_other_zone(zone))
		remove_zone(zone);
}

/* Thread-safe free wrapper. */
void	free(void *ptr)
{
	malloc_lock();
	free_unlocked(ptr);
	malloc_unlock();
}
