#include "utils.h"
#include <unistd.h>

/* Write an unsigned long in decimal to stdout. */
void	put_ulong(unsigned long n)
{
	char	buf[20];
	int		i;

	i = 20;
	if (n == 0)
	{
		write(1, "0", 1);
		return ;
	}
	while (n > 0)
	{
		buf[--i] = (char)('0' + (n % 10));
		n /= 10;
	}
	write(1, buf + i, (size_t)(20 - i));
}
