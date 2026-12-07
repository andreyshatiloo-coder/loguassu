CC = gcc
CFLAGS = -Wall -Wextra -O2
INCS = -I/usr/include/freetype2
LIBS = -lfontconfig -lXft -lX11 -lX11-xcb -lxcb -lxcb-res
PREFIX = /usr/local

all: loguassu

config.h:
	cp config.def.h config.h

loguassu: loguassu.c config.h drw.h
	$(CC) $(CFLAGS) $(INCS) -o $@ loguassu.c $(LIBS)

install: loguassu
	install -Dm755 loguassu $(DESTDIR)$(PREFIX)/bin/loguassu

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/loguassu

clean:
	rm -f loguassu

.PHONY: all install uninstall clean
