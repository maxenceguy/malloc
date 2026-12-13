#ifndef UTILS_H
# define UTILS_H

# include <stddef.h>

void	put_str(const char *s);
void	put_ulong(unsigned long n);
void	put_hex(unsigned long n);
void	put_hex_byte(unsigned char n);
void	*ft_memcpy(void *dst, const void *src, size_t n);
void	*ft_memset(void *b, int c, size_t len);

#endif
