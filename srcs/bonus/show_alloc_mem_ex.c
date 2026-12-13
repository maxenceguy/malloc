#include "malloc.h"

/* Print the heap map plus a hex dump of each live block. */
void	show_alloc_mem_ex(void)
{
	malloc_lock();
	show_heap(1);
	malloc_unlock();
}
