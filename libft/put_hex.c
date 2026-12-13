#include "libft.h"
#include <unistd.h>

/* Write an unsigned long in hexadecimal with a 0x prefix. */
void	put_hex(unsigned long n)
{
	char	buf[16];
	int		i;
	char	digit;

	put_str("0x");
	i = 16;
	if (n == 0)
	{
		write(1, "0", 1);
		return ;
	}
	while (n > 0)
	{
		digit = (char)(n % 16);
		if (digit < 10)
			buf[--i] = (char)('0' + digit);
		else
			buf[--i] = (char)('A' + digit - 10);
		n /= 16;
	}
	write(1, buf + i, (size_t)(16 - i));
}
