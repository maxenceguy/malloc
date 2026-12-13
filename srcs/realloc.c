#include "malloc.h"
#include <string.h>

void	*realloc(void *ptr, size_t size)
{
	t_block	*block;
	void	*new_ptr;
	size_t	aligned;
	size_t	copy_size;

	if (ptr == NULL)
		return (malloc(size));
	if (size == 0)
	{
		free(ptr);
		return (NULL);
	}
	block = find_block(ptr, NULL);
	if (block == NULL || block->free)
		return (NULL);
	aligned = align_size(size);
	if (aligned == 0)
		return (NULL);
	if (aligned <= block->size)
		return (ptr);
	new_ptr = malloc(size);
	if (new_ptr == NULL)
		return (NULL);
	copy_size = block->size;
	memcpy(new_ptr, ptr, copy_size);
	free(ptr);
	return (new_ptr);
}
