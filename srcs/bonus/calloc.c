#include "malloc.h"
#include "utils.h"
#include <stdint.h>

/* Allocate count * size bytes and fill them with zeroes. */
void	*calloc(size_t count, size_t size)
{
	size_t	total;
	void	*ptr;

	if (count == 0 || size == 0)
		return (NULL);
	if (count > SIZE_MAX / size)
		return (NULL);
	total = count * size;
	ptr = malloc(total);
	if (ptr == NULL)
		return (NULL);
	ft_memset(ptr, 0, total);
	return (ptr);
}
