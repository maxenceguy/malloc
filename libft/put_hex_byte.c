#include "libft.h"
#include <unistd.h>

/* Write one byte as two hexadecimal digits. */
void	put_hex_byte(unsigned char n)
{
	char	hi;
	char	lo;

	hi = (char)(n / 16);
	lo = (char)(n % 16);
	hi = (char)(hi < 10 ? '0' + hi : 'A' + hi - 10);
	lo = (char)(lo < 10 ? '0' + lo : 'A' + lo - 10);
	write(1, &hi, 1);
	write(1, &lo, 1);
}
