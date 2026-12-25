CC ?= cc
CFLAGS := -std=gnu11 -O2 -Wall -Wextra -fPIC -fvisibility=hidden
REAL := /usr/lib/libSDL2-2.0.so.0
OUT := build
PREFIX := $(HOME)/.local/lib/g7-trigger-boost

all: shim
# The empty library exists only so that the linker records REAL, with its full path, as a dependency.
shim: trigger-boost.c
	mkdir -p "$(OUT)"
	echo | $(CC) -shared -x c - -Wl,-soname,"$(REAL)" -o "$(OUT)/empty.so"
	$(CC) $(CFLAGS) -DREAL_SDL2='"$(REAL)"' -shared -Wl,-soname,libSDL2-2.0.so.0 trigger-boost.c \
		-Wl,--no-as-needed "$(OUT)/empty.so" -Wl,-z,defs -o "$(OUT)/libSDL2-2.0.so.0"
	rm "$(OUT)/empty.so"
test:
	./test.sh
install: shim
	# New file, then rename: a running game keeps using the copy it already loaded.
	install -Dm755 "$(OUT)/libSDL2-2.0.so.0" "$(PREFIX)/libSDL2-2.0.so.0.new"
	mv -f "$(PREFIX)/libSDL2-2.0.so.0.new" "$(PREFIX)/libSDL2-2.0.so.0"
uninstall:
	rm -f "$(PREFIX)/libSDL2-2.0.so.0"
	-rmdir "$(PREFIX)"
clean:
	rm -rf build testbuild
.PHONY: all shim test install uninstall clean
