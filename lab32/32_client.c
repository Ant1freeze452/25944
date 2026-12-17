#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

int main(void)
{
    struct sockaddr_un addr = {0};
    int client, status = EXIT_SUCCESS;
    char buffer[1024];
    ssize_t n, sent, offset;

    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path,
             "/tmp/task32-%lu.sock", (unsigned long)getuid());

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
    while ((n = read(STDIN_FILENO, buffer, sizeof buffer)) > 0) {
        offset = 0;
        while (offset < n) {
            sent = write(client, buffer + offset, (size_t)(n - offset));
            if (sent == -1 && errno == EINTR)
                continue;
            if (sent <= 0) {
                perror("write");
                close(client);
                return EXIT_FAILURE;
            }
            offset += sent;
        }
    }

    if (n == -1) {
        perror("read");
        status = EXIT_FAILURE;
    }

    close(client);
    return status;
}
