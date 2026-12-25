// SPDX-License-Identifier: MIT
#include "SocketConnect.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static double now()
{
    struct timeval t;
    gettimeofday(&t, 0);
    return double(t.tv_sec) + double(t.tv_usec) / 1e6;
}

// A socket on a free local port; its number goes to port and address.
static int localSocket(char *port, struct sockaddr_in *address, bool listening)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    memset(address, 0, sizeof *address);
    address->sin_family = AF_INET;
    address->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    CHECK(bind(fd, reinterpret_cast<struct sockaddr *>(address), sizeof *address) == 0);
    socklen_t len = sizeof *address;
    getsockname(fd, reinterpret_cast<struct sockaddr *>(address), &len);
    sprintf(port, "%d", ntohs(address->sin_port));
    if (listening)
        CHECK(listen(fd, 0) == 0);
    return fd;
}

static bool stopLater(void *at) { return now() > *static_cast<double *>(at); }

int main()
{
    char port[16];
    struct sockaddr_in address;
    SocketConnect::Error error = SocketConnect::Failed;

    int server = localSocket(port, &address, true);
    int fd = SocketConnect::open("127.0.0.1", port, 2000, 0, 0, &error);
    CHECK(fd >= 0 && error == SocketConnect::Ok);
    CHECK((fcntl(fd, F_GETFL, 0) & O_NONBLOCK) == 0);
    close(fd);
    close(server);

    // Refused: fails at once.
    server = localSocket(port, &address, false);
    double start = now();
    CHECK(SocketConnect::open("127.0.0.1", port, 5000, 0, 0, &error) == -1);
    CHECK(error == SocketConnect::Failed && now() - start < 1.0);
    close(server);

    // With its queue full a listening socket ignores new connections: time limit and stop.
    server = localSocket(port, &address, true);
    int fill[8];
    for (int i = 0; i < 8; ++i) {
        fill[i] = socket(AF_INET, SOCK_STREAM, 0);
        fcntl(fill[i], F_SETFL, O_NONBLOCK);
        if (connect(fill[i], reinterpret_cast<struct sockaddr *>(&address), sizeof address) == 0)
            continue;
    }
    usleep(100000);
    start = now();
    CHECK(SocketConnect::open("127.0.0.1", port, 1000, 0, 0, &error) == -1);
    CHECK(error == SocketConnect::TimedOut && now() - start > 0.8 && now() - start < 2.0);
    start = now();
    double stopAt = start + 0.3;
    CHECK(SocketConnect::open("127.0.0.1", port, 10000, stopLater, &stopAt, &error) == -1);
    CHECK(error == SocketConnect::Stopped && now() - start < 1.0);
    for (int i = 0; i < 8; ++i)
        close(fill[i]);
    close(server);

    if (!failures)
        printf("all tests passed\n");
    return failures ? 1 : 0;
}
