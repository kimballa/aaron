CFLAGS ?= -std=c11 -Wall -Wextra -Werror

.PHONY: all compile clean distclean

all: ./logi-mouse

./logi-mouse: logi-mouse.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< -framework CoreFoundation -framework IOKit $(LDLIBS)

compile: ./logi-mouse

clean:
	rm -f ./*.o ./logi-mouse

distclean: clean
