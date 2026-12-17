CC = cc
CFLAGS =
LDLIBS = -lsocket -lnsl

all: 30_server 30_client

30_server: 30_server.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ 30_server.c $(LDLIBS)

30_client: 30_client.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ 30_client.c $(LDLIBS)

clean:
	rm -f 30_server 30_client

.PHONY: all clean
