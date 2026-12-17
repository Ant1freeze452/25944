CC = cc
CFLAGS =
LDLIBS = -lsocket -lnsl

all: 31_server 31_client

31_server: 31_server.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ 31_server.c $(LDLIBS)

31_client: 31_client.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ 31_client.c $(LDLIBS)

clean:
	rm -f 31_server 31_client

.PHONY: all clean
