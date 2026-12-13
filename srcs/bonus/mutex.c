#include "malloc.h"

pthread_mutex_t	g_malloc_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Lock the allocator mutex (bonus: thread-safe heap). */
void	malloc_lock(void)
{
	pthread_mutex_lock(&g_malloc_mutex);
}

/* Unlock the allocator mutex. */
void	malloc_unlock(void)
{
	pthread_mutex_unlock(&g_malloc_mutex);
}
