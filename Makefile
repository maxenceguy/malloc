ifeq ($(HOSTTYPE),)
HOSTTYPE := $(shell uname -m)_$(shell uname -s)
endif

NAME		= libft_malloc_$(HOSTTYPE).so
LINK		= libft_malloc.so
TEST		= test_malloc

CC			= cc
CFLAGS		= -Wall -Wextra -Werror -fPIC
INCLUDES	= -Iincludes

# Add libft later: put it at ./libft and uncomment LIBFT lines
# LIBFT_DIR	= libft
# LIBFT		= $(LIBFT_DIR)/libft.a
# INCLUDES	+= -I$(LIBFT_DIR)/includes

SRCS		= srcs/malloc.c \
			  srcs/free.c \
			  srcs/realloc.c \
			  srcs/show_alloc_mem.c

OBJS		= $(SRCS:.c=.o)

.PHONY: all clean fclean re test

all: $(NAME) $(LINK)

$(NAME): $(OBJS)
	$(CC) -shared -o $@ $(OBJS)
#	$(CC) -shared -o $@ $(OBJS) $(LIBFT)

$(LINK): $(NAME)
	ln -sf $(NAME) $(LINK)

# Local test binary (not part of the deliverable)
test: $(NAME) $(LINK)
	$(CC) $(CFLAGS) $(INCLUDES) srcs/main.c -L. -lft_malloc -Wl,-rpath,. -o $(TEST)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS)
#	$(MAKE) -C $(LIBFT_DIR) clean

fclean: clean
	rm -f $(NAME) $(LINK) $(TEST)
#	$(MAKE) -C $(LIBFT_DIR) fclean

re: fclean all
