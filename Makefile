ifeq ($(HOSTTYPE),)
HOSTTYPE := $(shell uname -m)_$(shell uname -s)
endif

NAME		= libft_malloc_$(HOSTTYPE).so
LINK		= libft_malloc.so
TEST		= test_malloc

CC			= cc
CFLAGS		= -Wall -Wextra -Werror -fPIC
INCLUDES	= -Iincludes -Ilibft
LDFLAGS		= -pthread
LIBFT_DIR	= libft
LIBFT		= $(LIBFT_DIR)/libft.a

SRCS		= srcs/mandatory/malloc.c \
			  srcs/mandatory/free.c \
			  srcs/mandatory/realloc.c \
			  srcs/mandatory/show_alloc_mem.c \
			  srcs/bonus/mutex.c \
			  srcs/bonus/calloc.c \
			  srcs/bonus/show_alloc_mem_ex.c

OBJS		= $(SRCS:.c=.o)

.PHONY: all clean fclean re test

all: $(NAME) $(LINK)

$(LIBFT):
	$(MAKE) -C $(LIBFT_DIR)

$(NAME): $(LIBFT) $(OBJS)
	$(CC) -shared -o $@ $(OBJS) $(LIBFT) $(LDFLAGS)

$(LINK): $(NAME)
	ln -sf $(NAME) $(LINK)

test: $(NAME) $(LINK)
	$(CC) $(CFLAGS) $(INCLUDES) srcs/main.c -L. -lft_malloc -Wl,-rpath,. $(LDFLAGS) -o $(TEST)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS)
	$(MAKE) -C $(LIBFT_DIR) clean

fclean: clean
	rm -f $(NAME) $(LINK) $(TEST)
	$(MAKE) -C $(LIBFT_DIR) fclean

re: fclean all
