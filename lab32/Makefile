CC = cc
CFLAGS =
LDLIBS = -lsocket -lnsl
AIOLIBS = -lrt -lpthread

all: 32_server 32_client

32_server: 32_server.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ 32_server.c $(LDLIBS) $(AIOLIBS)

32_client: 32_client.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ 32_client.c $(LDLIBS)

clean:
	rm -f 32_server 32_client

.PHONY: all clean
