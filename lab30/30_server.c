#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    struct sockaddr_un addr = {0};
    int server, client, status = EXIT_SUCCESS;
    char buffer[1024];
    ssize_t n, i;

    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path,
             "/tmp/task30-%lu.sock", (unsigned long)getuid());

    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    umask(077);
    if (bind(server, (struct sockaddr *)&addr, sizeof addr) == -1) {
        perror("bind");
        close(server);
        return EXIT_FAILURE;
    }

    if (listen(server, 1) == -1) {
        perror("listen");
        status = EXIT_FAILURE;
    } else {
        client = accept(server, NULL, NULL);
        if (client == -1) {
            perror("accept");
            status = EXIT_FAILURE;
        } else {
            while ((n = read(client, buffer, sizeof buffer)) > 0) {
                for (i = 0; i < n; ++i)
                    buffer[i] = (char)toupper((unsigned char)buffer[i]);

                if (fwrite(buffer, 1, (size_t)n, stdout) != (size_t)n ||
                    fflush(stdout) == EOF) {
                    perror("stdout");
                    status = EXIT_FAILURE;
                    break;
                }
            }

            if (n == -1) {
                perror("read");
                status = EXIT_FAILURE;
            }
            close(client);
        }
    }

    close(server);
    unlink(addr.sun_path);
    return status;
}
