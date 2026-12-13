#include "malloc.h"
#include "libft.h"

/* Grow or shrink an allocation; copy on grow when the block is too small. */
void	*realloc(void *ptr, size_t size)
{
	t_block	*block;
	void	*new_ptr;
	size_t	aligned;
	size_t	copy_size;

	malloc_lock();
	if (ptr == NULL)
	{
		new_ptr = alloc_unlocked(size);
		malloc_unlock();
		return (new_ptr);
	}
	if (size == 0)
	{
		free_unlocked(ptr);
		malloc_unlock();
		return (NULL);
	}
	block = find_block(ptr, NULL);
	if (block == NULL || block->free)
	{
		malloc_unlock();
		return (NULL);
	}
	aligned = align_size(size);
	if (aligned == 0)
	{
		malloc_unlock();
		return (NULL);
	}
	if (aligned <= block->size)
	{
		malloc_unlock();
		return (ptr);
	}
	new_ptr = alloc_unlocked(size);
	if (new_ptr == NULL)
	{
		malloc_unlock();
		return (NULL);
	}
	copy_size = block->size;
	ft_memcpy(new_ptr, ptr, copy_size);
	free_unlocked(ptr);
	malloc_unlock();
	return (new_ptr);
}
