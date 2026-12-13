#include "malloc.h"
#include <unistd.h>
#include <stdint.h>

t_zone	*g_zones = NULL;

/* Pick TINY, SMALL, or LARGE from the requested size. */
t_zone_type	get_zone_type(size_t size)
{
	if (size <= TINY_SIZE)
		return (ZONE_TINY);
	if (size <= SMALL_SIZE)
		return (ZONE_SMALL);
	return (ZONE_LARGE);
}

/* Round size up to the next multiple of 16 (0 on overflow). */
size_t	align_size(size_t size)
{
	size_t	mod;

	if (size > SIZE_MAX - 15)
		return (0);
	mod = size % 16;
	if (mod == 0)
		return (size);
	return (size + 16 - mod);
}

/* Bytes to mmap for this zone kind, rounded up to a page multiple. */
size_t	zone_length(t_zone_type type, size_t size)
{
	long	page_length;
	size_t	raw;

	page_length = sysconf(_SC_PAGESIZE);
	if (page_length < 1)
		return (0);
	raw = 0;
	if (type == ZONE_LARGE)
		raw = sizeof(t_block) + align_size(size);
	else if (type == ZONE_TINY)
		raw = BLOCKS_PER_ZONE * (sizeof(t_block) + align_size(TINY_SIZE));
	else if (type == ZONE_SMALL)
		raw = BLOCKS_PER_ZONE * (sizeof(t_block) + align_size(SMALL_SIZE));
	if (raw != 0)
	{
		if (raw > SIZE_MAX - align_size(sizeof(t_zone)))
			return (0);
		raw += align_size(sizeof(t_zone));
	}
	if (raw == 0 || raw > SIZE_MAX - (size_t)page_length + 1)
		return (0);
	return (((raw + (size_t)page_length - 1) / (size_t)page_length)
		* (size_t)page_length);
}

/* Ask the kernel for one zone and write its header at the start. */
t_zone	*create_zone(t_zone_type type, size_t size)
{
	size_t	length;
	void	*ptr;
	t_zone	*zone;

	length = zone_length(type, size);
	if (length == 0)
		return (NULL);
	ptr = mmap(NULL, length, PROT_READ | PROT_WRITE,
			MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
	if (ptr == MAP_FAILED)
		return (NULL);
	zone = ptr;
	zone->type = type;
	zone->size = length;
	zone->next = NULL;
	zone->blocks = NULL;
	return (zone);
}

/* Address where the next t_block would start after this one. */
static t_block	*block_after(t_block *block)
{
	return ((t_block *)((char *)(block + 1) + block->size));
}

/* Return 1 if header + payload of size still fits inside the zone mmap. */
static int	block_fits(t_zone *zone, t_block *block, size_t size)
{
	size_t	end;

	end = (size_t)((char *)(block + 1) + size - (char *)zone);
	return (end <= zone->size);
}

/* Reuse the first free block that is large enough. */
static void	*take_free_block(t_zone *zone, size_t size)
{
	t_block	*block;

	block = zone->blocks;
	while (block)
	{
		if (block->free && block->size >= size)
		{
			block->free = 0;
			return (block + 1);
		}
		block = block->next;
	}
	return (NULL);
}

/* Place a user block in the zone: reuse a free one, or append after the last. */
void	*place_block(t_zone *zone, size_t size)
{
	t_block	*block;
	t_block	*last;
	void	*payload;

	if (zone == NULL || size == 0)
		return (NULL);
	size = align_size(size);
	payload = take_free_block(zone, size); // try a previously freed block first
	if (payload)
		return (payload); // reused: header already exists, return its payload
	if (zone->blocks == NULL)
	{
		block = (t_block *)((char *)zone + align_size(sizeof(t_zone)));
		if (!block_fits(zone, block, size))
			return (NULL);
		block->size = size; // how many user bytes follow
		block->free = 0; // marked in use
		block->next = NULL; // only block so far
		zone->blocks = block; // zone list starts here
		return (block + 1);
	}
	last = zone->blocks;
	while (last->next)
		last = last->next;
	block = block_after(last); // next header would start right after last payload
	if (!block_fits(zone, block, size))
		return (NULL);
	block->size = size;
	block->free = 0;
	block->next = NULL;
	last->next = block; // link the new block at the end of the list
	return (block + 1);
}

/* Find an existing TINY/SMALL zone that can hold size (NULL for LARGE). */
static t_zone	*find_zone_with_space(t_zone_type type, size_t size)
{
	t_zone	*zone;
	t_block	*block;
	t_block	*last;

	if (type == ZONE_LARGE)
		return (NULL); // LARGE always gets a fresh mmap
	zone = g_zones; // walk every mapped zone
	while (zone)
	{
		if (zone->type == type) // TINY looks in TINY, SMALL in SMALL
		{
			block = zone->blocks; // first reuse a freed block
			while (block)
			{
				if (block->free && block->size >= size)
					return (zone); // this zone already has room
				block = block->next;
			}
			if (zone->blocks == NULL) // empty zone: first block after t_zone
			{
				block = (t_block *)((char *)zone
						+ align_size(sizeof(t_zone))); // skip zone header
				if (block_fits(zone, block, size)) // still inside the mmap?
					return (zone);
			}
			else // no free block: try to append after the last one
			{
				last = zone->blocks;
				while (last->next)
					last = last->next; // reach the end of the block list
				block = block_after(last); // address right after last payload
				if (block_fits(zone, block, size)) // new block fits in zone?
					return (zone);
			}
		}
		zone = zone->next; // try the next zone of any kind
	}
	return (NULL); // no existing zone works, malloc will create one
}

/* From a user pointer, find its t_block and optionally its zone. */
t_block	*find_block(void *ptr, t_zone **zone_out)
{
	t_zone	*zone;
	t_block	*block;

	if (ptr == NULL)
		return (NULL);
	zone = g_zones;
	while (zone)
	{
		block = zone->blocks;
		while (block)
		{
			if ((void *)(block + 1) == ptr)
			{
				if (zone_out)
					*zone_out = zone;
				return (block);
			}
			block = block->next;
		}
		zone = zone->next;
	}
	return (NULL);
}

/* Allocate without taking the mutex. Callers that already hold the lock use this. */
void	*alloc_unlocked(size_t size)
{
	t_zone_type	type;
	t_zone		*zone;
	size_t		aligned;
	void		*payload;

	if (size == 0)
		return (NULL);
	aligned = align_size(size);
	if (aligned == 0)
		return (NULL);
	type = get_zone_type(aligned);
	zone = find_zone_with_space(type, aligned);
	if (zone == NULL)
	{
		zone = create_zone(type, aligned);
		if (zone == NULL)
			return (NULL);
		zone->next = g_zones;
		g_zones = zone;
	}
	payload = place_block(zone, aligned);
	if (payload == NULL && zone->blocks == NULL)
	{
		g_zones = zone->next;
		munmap(zone, zone->size);
	}
	return (payload);
}

/* Thread-safe malloc wrapper. */
void	*malloc(size_t size)
{
	void	*ptr;

	malloc_lock();
	ptr = alloc_unlocked(size);
	malloc_unlock();
	return (ptr);
}
