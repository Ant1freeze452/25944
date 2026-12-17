#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <unistd.h>
#include <signal.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>

static struct sockaddr_un addr;

static void stop(int sig)
{
    (void)sig;
    unlink(addr.sun_path);
    _exit(EXIT_SUCCESS);
}

int main(void)
{
    int server, client, fd, max_fd, count, clients = 0;
    int status = EXIT_SUCCESS;
    fd_set all, ready;
    char buffer[1024];
    ssize_t n, i;

    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path,
             "/tmp/task31-%lu.sock", (unsigned long)getuid());

    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    if (server >= FD_SETSIZE) {
        fprintf(stderr, "Too many open descriptors\n");
        close(server);
        return EXIT_FAILURE;
    }

    umask(077);
    if (bind(server, (struct sockaddr *)&addr, sizeof addr) == -1) {
        perror("bind");
        close(server);
        return EXIT_FAILURE;
    }

    if (listen(server, 16) == -1) {
        perror("listen");
        close(server);
        unlink(addr.sun_path);
        return EXIT_FAILURE;
    }

    /* Signals are used only for stopping the server, not for I/O. */
    signal(SIGINT, stop);
    signal(SIGTERM, stop);

    FD_ZERO(&all);
    FD_SET(server, &all);
    max_fd = server;

    fprintf(stderr, "Server listening: %s\n", addr.sun_path);

    for (;;) {
        /* select changes its fd_set, so use a copy each time. */
        ready = all;

        fprintf(stderr, "[SYNC] select: waiting (%d clients)\n", clients);
        count = select(max_fd + 1, &ready, NULL, NULL, NULL);

        if (count == -1) {
            if (errno == EINTR)
                continue;
            perror("select");
            status = EXIT_FAILURE;
            break;
        }

        fprintf(stderr, "[SYNC] select returned: %d ready descriptors\n",
                count);

        if (FD_ISSET(server, &ready)) {
            client = accept(server, NULL, NULL);

            if (client == -1) {
                if (errno != EINTR)
                    perror("accept");
            } else if (client >= FD_SETSIZE) {
                fprintf(stderr, "Too many clients\n");
                close(client);
            } else {
                FD_SET(client, &all);
                if (client > max_fd)
                    max_fd = client;
                ++clients;
                fprintf(stderr, "Connected: fd=%d (%d clients)\n",
                        client, clients);
            }
        }

        for (fd = 0; fd <= max_fd; ++fd) {
            if (fd == server || !FD_ISSET(fd, &ready))
                continue;

            /* One read per ready client; never wait for its next message. */
            n = read(fd, buffer, sizeof buffer);

            if (n <= 0) {
                if (n == -1 && errno == EINTR)
                    continue;
                if (n == -1)
                    perror("read");

                close(fd);
                FD_CLR(fd, &all);
                --clients;
                fprintf(stderr, "Disconnected: fd=%d (%d clients)\n",
                        fd, clients);
                continue;
            }

            fprintf(stderr, "[SYNC] fd=%d: processing %ld bytes\n",
                    fd, (long)n);

            for (i = 0; i < n; ++i)
                buffer[i] = (char)toupper((unsigned char)buffer[i]);

            if (fwrite(buffer, 1, (size_t)n, stdout) != (size_t)n ||
                fflush(stdout) == EOF) {
                perror("stdout");
                status = EXIT_FAILURE;
                goto cleanup;
            }

            fprintf(stderr, "[SYNC] fd=%d: output complete\n", fd);
        }

        while (max_fd > server && !FD_ISSET(max_fd, &all))
            --max_fd;
    }

cleanup:
    for (fd = 0; fd <= max_fd; ++fd)
        if (FD_ISSET(fd, &all))
            close(fd);

    unlink(addr.sun_path);
    return status;
}
