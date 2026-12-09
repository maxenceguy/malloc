#include "malloc.h"
#include <unistd.h>
#include <stdint.h>

void	*malloc(size_t size)
{
	if (size == 0)
		return NULL;

	long page = sysconf(_SC_PAGESIZE);
	if (page < 1)
		return NULL;
	
	if (size > SIZE_MAX - (size_t)page + 1)		// check the overflow
		return NULL;
	
	size_t length = ((size + (size_t)page - 1) / (size_t)page) * (size_t)page;	// round up to the next page, allocate page by page
	void *ptr = mmap(NULL, length , PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
	if (ptr == MAP_FAILED)
		return NULL;
	
	return ptr;
}

/*
Flags choices:
	MAP_ANONYMOUS: raw memory, not a file -> anonymouse file
	MAP_PRIVATE: only malloc use the process -> private flag

FD: -1, no file for malloc

offset: where to start in the file -> not a file -> 0
*/