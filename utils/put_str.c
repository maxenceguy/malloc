#include "utils.h"
#include <unistd.h>

/* Write a null-terminated string to stdout. */
void	put_str(const char *s)
{
	size_t	len;

	if (s == NULL)
		return ;
	len = 0;
	while (s[len])
		len++;
	write(1, s, len);
}
