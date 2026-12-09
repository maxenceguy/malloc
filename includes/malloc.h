#ifndef MALLOC_H
# define MALLOC_H

# include <stddef.h>
# include <sys/mman.h>

void	*malloc(size_t size);
void	free(void *ptr);
void	*realloc(void *ptr, size_t size);
void	show_alloc_mem(void);

typedef struct s_block {
    size_t          size;
    struct s_block  *next;
} t_block;

extern t_block  *g_allocations;     // list head

#endif
