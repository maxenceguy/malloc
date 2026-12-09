#include "malloc.h"
#include <unistd.h>

void	free(void *ptr)
{
	if (ptr == NULL)
		return;

	t_block *block = (t_block *)ptr - 1;	// select the block
	long page = sysconf(_SC_PAGESIZE);
	if (page < 1)
		return;

	// Calculate header + size, rounded to the size
	size_t length = ((sizeof(t_block) + block->size + page - 1) / page) * page;

	munmap(block, length);
}
