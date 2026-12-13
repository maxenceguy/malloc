#ifndef MALLOC_H
# define MALLOC_H

# include <stddef.h>
# include <sys/mman.h>

# define TINY_SIZE 128
# define SMALL_SIZE 1024
# define BLOCKS_PER_ZONE 100

void	*malloc(size_t size);
void	free(void *ptr);
void	*realloc(void *ptr, size_t size);
void	show_alloc_mem(void);

typedef enum e_zone_type {
	ZONE_TINY,
	ZONE_SMALL,
	ZONE_LARGE,
} t_zone_type;

typedef struct s_block {
	size_t			size;
	size_t			free;
	struct s_block	*next;
	size_t			pad;
} t_block;

typedef struct s_zone {
	t_zone_type		type;
	size_t			size;
	struct s_zone	*next;
	t_block			*blocks;
} t_zone;

extern t_zone	*g_zones;

t_zone_type	get_zone_type(size_t size);
size_t		align_size(size_t size);
size_t		zone_length(t_zone_type type, size_t size);
t_zone		*create_zone(t_zone_type type, size_t size);
void		*place_block(t_zone *zone, size_t size);
t_block		*find_block(void *ptr, t_zone **zone_out);

#endif
