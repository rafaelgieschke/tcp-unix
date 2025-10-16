all: LD_PRELOAD_tcp_unix.so

CC = clang
# LDFLAGS += $(shell pkg-config --cflags --libs)

LD_PRELOAD_%.so: LD_PRELOAD_%.c
	$(CC) $(CFLAGS) -fPIC -shared -o $@ $< -ldl -Wl,--no-as-needed $(LDFLAGS)
