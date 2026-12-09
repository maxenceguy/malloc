#include "malloc.h"
#include <unistd.h>
#include <stdint.h>
#include <string.h>

void	*realloc(void *ptr, size_t size)
{
	if (ptr == NULL)
		return malloc(size);

	if (size == 0) {
		free(ptr);
		return NULL;
	}

	t_block *block = (t_block *)ptr - 1;
	size_t old_size = block->size;

	void *new_ptr = malloc(size);
	if (new_ptr == NULL)
		return NULL;

	// compar ethe old and new size to copy
	size_t copy_size = 0;
	if (old_size < size)
		copy_size = old_size;
	else
		copy_size = size;

	memcpy(new_ptr, ptr, copy_size); // copy old_ptr into the new one
	free(ptr);
	
	return new_ptr;
}
