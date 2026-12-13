ifeq ($(HOSTTYPE),)
HOSTTYPE := $(shell uname -m)_$(shell uname -s)
endif

NAME		= libft_malloc_$(HOSTTYPE).so
LINK		= libft_malloc.so
TEST		= test_malloc

CC			= cc
CFLAGS		= -Wall -Wextra -Werror -fPIC
INCLUDES	= -Iincludes
LDFLAGS		= -pthread

SRCS		= srcs/mandatory/malloc.c \
			  srcs/mandatory/free.c \
			  srcs/mandatory/realloc.c \
			  srcs/mandatory/show_alloc_mem.c \
			  srcs/bonus/mutex.c \
			  srcs/bonus/calloc.c \
			  srcs/bonus/show_alloc_mem_ex.c \
			  utils/put_str.c \
			  utils/put_ulong.c \
			  utils/put_hex.c \
			  utils/put_hex_byte.c \
			  utils/ft_memcpy.c \
			  utils/ft_memset.c

OBJS		= $(SRCS:.c=.o)

.PHONY: all clean fclean re test

all: $(NAME) $(LINK)

$(NAME): $(OBJS)
	$(CC) -shared -o $@ $(OBJS) $(LDFLAGS)

$(LINK): $(NAME)
	ln -sf $(NAME) $(LINK)

test: $(NAME) $(LINK)
	$(CC) $(CFLAGS) $(INCLUDES) srcs/main.c -L. -lft_malloc -Wl,-rpath,. $(LDFLAGS) -o $(TEST)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME) $(LINK) $(TEST)

re: fclean all
