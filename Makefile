# Makefile - Detyra 13: Shared Memory klient-server
# Kontributi: Bledar Morina (Studenti 4)
CC      = gcc
CFLAGS  = -Wall -Wextra -O2

all: server client

server: server.c common.h
	$(CC) $(CFLAGS) -o server server.c

client: client.c common.h
	$(CC) $(CFLAGS) -o client client.c

# Shfaq segmentet dhe semaforët aktivë në sistem
ipcs:
	ipcs -m -s

clean:
	rm -f server client
