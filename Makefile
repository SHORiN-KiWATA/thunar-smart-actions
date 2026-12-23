CFLAGS ?= -O2 -g0
CFLAGS += -Wall -Wextra -Wno-unused-parameter -fPIC -fvisibility=hidden $(shell pkg-config --cflags thunarx-3)
DIR = $(DESTDIR)$(shell pkg-config --variable=extensionsdir thunarx-3)

thunar-smart-actions.so: smart-actions.c Makefile
	$(CC) $(CFLAGS) -shared -o $@ $< $(LDFLAGS) $(shell pkg-config --libs thunarx-3)

install: thunar-smart-actions.so
	install -Dm755 $< $(DIR)/$<

uninstall:
	rm -f $(DIR)/thunar-smart-actions.so

.PHONY: install uninstall
