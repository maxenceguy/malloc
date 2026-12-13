NAME		= libft.a

CC			= cc
CFLAGS		= -Wall -Wextra -Werror -fPIC
INCLUDES	= -I.

SRCS		= put_str.c \
			  put_ulong.c \
			  put_hex.c \
			  put_hex_byte.c \
			  ft_memcpy.c \
			  ft_memset.c

OBJS		= $(SRCS:.c=.o)

.PHONY: all clean fclean re

all: $(NAME)

$(NAME): $(OBJS)
	ar rcs $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME)

re: fclean all
