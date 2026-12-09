#include "malloc.h"
#include <unistd.h>
#include <stdint.h>

t_block	*g_allocations = NULL;

void	*malloc(size_t size)
{
	if (size == 0)
		return NULL;

	long page = sysconf(_SC_PAGESIZE);
	if (page < 1)
		return NULL;

	// size = what user ask, mmap add t_block before → sizeof(t_block) + size
	if (sizeof(t_block) + size < size)	// overflow 
		return NULL;
	if (sizeof(t_block) + size > SIZE_MAX - (size_t)page + 1)
		return NULL;

	size_t length = ((sizeof(t_block) + size + (size_t)page - 1) / (size_t)page) * (size_t)page;	// round up to the next page, allocate page by page
	void *ptr = mmap(NULL, length , PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
	if (ptr == MAP_FAILED)
		return NULL;

	t_block *block = ptr;
	block->size = size;
	block->next = g_allocations;
	g_allocations = block;
	
	return (void *)(block + 1);
}

/*
Flags choices:
	MAP_ANONYMOUS: raw memory, not a file -> anonymouse file
	MAP_PRIVATE: only malloc use the process -> private flag

FD: -1, no file for malloc

offset: where to start in the file -> not a file -> 0
*/