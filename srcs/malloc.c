#include "malloc.h"

void	*malloc(size_t size)
{
	long chunck_size = sysconf(_SC_PAGESIZE);
	if (chunck_size < 0)
		return ((void *)-1);
	
	size_t length = ((size + page - 1) / page) * page;	// round up to the next page, allocate page by page
	void *ptr = mmap(NULL, length , PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
	return (ptr);
}

/*
Flags choices:
	MAP_ANONYMOUS: raw memory, not a file -> anonymouse file
	MAP_PRIVATE: only malloc use the process -> private flag

FD: -1, no file for malloc

offset: where to start in the file -> not a file -> 0
*/