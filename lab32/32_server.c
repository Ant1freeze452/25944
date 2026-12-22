#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <aio.h>
#include <signal.h>
#include <pthread.h>
#include <unistd.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define MAX_CLIENTS 16

typedef struct {
    int fd;
    struct aiocb request;
    char buffer[1024];
    char line_buf[1024]; /* Персональный буфер для сборки целой строки */
    size_t line_len;     /* Текущая длина накопленной строки */
} client_t;

static client_t clients[MAX_CLIENTS];
static int server, connect_signal, aio_signal;

static void notification(int sig, siginfo_t *info, void *context)
{
    (void)sig;
    (void)info;
    (void)context;
}

static void *accept_clients(void *arg)
{
    int fd;
    union sigval value;

    (void)arg;

    for (;;) {
        fd = accept(server, NULL, NULL);
        if (fd == -1) {
            if (errno == EINTR)
                continue;
            perror("accept");
            value.sival_int = -1;
            if (sigqueue(getpid(), connect_signal, value) == -1)
                kill(getpid(), SIGTERM);
            return NULL;
        }

        value.sival_int = fd;
        if (sigqueue(getpid(), connect_signal, value) == -1) {
            perror("sigqueue");
            close(fd);
        }
    }

    return NULL;
}

static int start_read(int slot)
{
    client_t *c = &clients[slot];

    memset(&c->request, 0, sizeof c->request);
    c->request.aio_fildes = c->fd;
    c->request.aio_buf = c->buffer;
    c->request.aio_nbytes = sizeof c->buffer;
    c->request.aio_sigevent.sigev_notify = SIGEV_SIGNAL;
    c->request.aio_sigevent.sigev_signo = aio_signal;
    c->request.aio_sigevent.sigev_value.sival_int = slot;

    if (aio_read(&c->request) == -1) {
        perror("aio_read");
        return -1;
    }

    fprintf(stderr, "[ASYNC] fd=%d: aio_read submitted, returned immediately\n",
            c->fd);
    return 0;
}

static void disconnect(int slot)
{
    /* Допечатываем остаток буфера, если клиент закрылся без '\n' в конце */
    if (clients[slot].line_len > 0) {
        fwrite(clients[slot].line_buf, 1, clients[slot].line_len, stdout);
        fputc('\n', stdout);
        fflush(stdout);
        clients[slot].line_len = 0;
    }

    fprintf(stderr, "Disconnected: fd=%d\n", clients[slot].fd);
    close(clients[slot].fd);
    clients[slot].fd = -1;
}

int main(void)
{
    struct sockaddr_un addr = {0};
    struct sigaction action;
    sigset_t signals;
    siginfo_t info;
    pthread_t accept_thread;
    int sig, fd, slot, error, status = EXIT_SUCCESS;
    char ch;
    ssize_t n, i;

    for (slot = 0; slot < MAX_CLIENTS; ++slot) {
        clients[slot].fd = -1;
        clients[slot].line_len = 0;
    }

    connect_signal = SIGRTMIN;
    aio_signal = SIGRTMIN + 1;

    sigemptyset(&signals);
    sigaddset(&signals, connect_signal);
    sigaddset(&signals, aio_signal);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);

    error = pthread_sigmask(SIG_BLOCK, &signals, NULL);
    if (error != 0) {
        errno = error;
        perror("pthread_sigmask");
        return EXIT_FAILURE;
    }

    memset(&action, 0, sizeof action);
    action.sa_sigaction = notification;
    action.sa_flags = SA_SIGINFO;
    sigemptyset(&action.sa_mask);
    if (sigaction(connect_signal, &action, NULL) == -1 ||
        sigaction(aio_signal, &action, NULL) == -1) {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path,
             "/tmp/task32-%lu.sock", (unsigned long)getuid());

    unlink(addr.sun_path);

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

    if (listen(server, MAX_CLIENTS) == -1) {
        perror("listen");
        close(server);
        unlink(addr.sun_path);
        return EXIT_FAILURE;
    }

    error = pthread_create(&accept_thread, NULL, accept_clients, NULL);
    if (error != 0) {
        errno = error;
        perror("pthread_create");
        close(server);
        unlink(addr.sun_path);
        return EXIT_FAILURE;
    }

    fprintf(stderr, "Server listening: %s\n", addr.sun_path);

    for (;;) {
        sig = sigwaitinfo(&signals, &info);
        if (sig == -1) {
            if (errno == EINTR)
                continue;
            perror("sigwaitinfo");
            status = EXIT_FAILURE;
            break;
        }

        if (sig == SIGINT || sig == SIGTERM)
            break;

        if (sig == connect_signal) {
            if (info.si_code != SI_QUEUE || info.si_pid != getpid())
                continue;
            fd = info.si_value.sival_int;
            if (fd == -1) {
                status = EXIT_FAILURE;
                break;
            }

            for (slot = 0; slot < MAX_CLIENTS; ++slot)
                if (clients[slot].fd == -1)
                    break;

            if (slot == MAX_CLIENTS) {
                fprintf(stderr, "Too many clients\n");
                close(fd);
                continue;
            }

            clients[slot].fd = fd;
            clients[slot].line_len = 0;
            fprintf(stderr, "Connected: fd=%d\n", fd);
            if (start_read(slot) == -1)
                disconnect(slot);
            continue;
        }

        if (sig != aio_signal)
            continue;

        slot = info.si_value.sival_int;
        if (slot < 0 || slot >= MAX_CLIENTS || clients[slot].fd == -1)
            continue;

        error = aio_error(&clients[slot].request);
        if (error == EINPROGRESS)
            continue;
        if (error == -1) {
            perror("aio_error");
            status = EXIT_FAILURE;
            break;
        }

        n = aio_return(&clients[slot].request);
        if (error != 0 || n < 0) {
            if (error != 0)
                errno = error;
            perror("aio_read completion");
            disconnect(slot);
            continue;
        }

        fprintf(stderr, "[ASYNC] completion signal: fd=%d, %ld bytes\n",
                clients[slot].fd, (long)n);

        if (n == 0) {
            disconnect(slot);
            continue;
        }

        /* Собираем символы в строковый буфер клиента до '\n' */
        for (i = 0; i < n; ++i) {
            ch = (char)toupper((unsigned char)clients[slot].buffer[i]);

            if (clients[slot].line_len < sizeof(clients[slot].line_buf) - 1) {
                clients[slot].line_buf[clients[slot].line_len++] = ch;
            }

            if (ch == '\n' || clients[slot].line_len == sizeof(clients[slot].line_buf) - 1) {
                if (fwrite(clients[slot].line_buf, 1, clients[slot].line_len, stdout) != clients[slot].line_len ||
                    fflush(stdout) == EOF) {
                    perror("stdout");
                    status = EXIT_FAILURE;
                    goto cleanup;
                }
                clients[slot].line_len = 0;
            }
        }

        if (start_read(slot) == -1)
            disconnect(slot);
    }

cleanup:
    unlink(addr.sun_path);
    for (slot = 0; slot < MAX_CLIENTS; ++slot)
        if (clients[slot].fd != -1)
            shutdown(clients[slot].fd, SHUT_RDWR);
    close(server);
    _exit(status);
}
