#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>

int main(void)
{
    struct sockaddr_un addr = {0};
    struct timespec pause = {0, 1000000L}; /* 1 мс для естественного чередования клиентов */
    int client, status = EXIT_SUCCESS;
    char buffer[1024];
    ssize_t sent;
    size_t len, offset;

    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path,
             "/tmp/task31-%lu.sock", (unsigned long)getuid());

    client = socket(AF_UNIX, SOCK_STREAM, 0);
    if (client == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    if (connect(client, (struct sockaddr *)&addr, sizeof addr) == -1) {
        perror("connect");
        close(client);
        return EXIT_FAILURE;
    }

    signal(SIGPIPE, SIG_IGN);

    /* Читаем и отправляем строго по одной строке */
    while (fgets(buffer, sizeof buffer, stdin) != NULL) {
        len = strlen(buffer);
        offset = 0;

        while (offset < len) {
            sent = write(client, buffer + offset, len - offset);
            if (sent == -1 && errno == EINTR)
                continue;
            if (sent <= 0) {
                perror("write");
                close(client);
                return EXIT_FAILURE;
            }
            offset += (size_t)sent;
        }
        nanosleep(&pause, NULL);
    }

    if (ferror(stdin)) {
        perror("fgets");
        status = EXIT_FAILURE;
    }

    close(client);
    return status;
}
