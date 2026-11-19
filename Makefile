CC = gcc
CFLAGS = -Wall -Wextra -Werror
NAME = oki

SRCS = $(wildcard src/*.c)
OBJS = $(patsubst src/%.c,obj/%.o,$(SRCS))

all: $(NAME)

$(NAME): $(OBJS)
	$(CC) $(OBJS) -o $(NAME)

obj/%.o: src/%.c src/*.h
	@mkdir -p obj
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf obj

re: clean
	rm -f $(NAME)
	$(MAKE) all

.PHONY: all clean re
