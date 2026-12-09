#include "malloc.h"
#include <unistd.h>

void	free(void *ptr)
{
	if (ptr == NULL)
		return;

	t_block *block = (t_block *)ptr - 1;
	long page = sysconf(_SC_PAGESIZE);
	if (page < 1)
		return;

	// unlink block from g_allocations
	t_block *prev = NULL;
	t_block *current = g_allocations;
	while (current) {
		if (current == block) {
			if (prev)
				prev->next = current->next;
			else
				g_allocations = current->next;
			break;
		}
		prev = current;
		current = current->next;
	}

	size_t length = ((sizeof(t_block) + block->size + (size_t)page - 1) / (size_t)page) * (size_t)page;
	munmap(block, length);
}
