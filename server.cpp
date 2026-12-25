#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/ip.h>

static void msg(const char *msg) {
    fprintf(stderr, "%s\n", msg);
}

static void die(const char *msg) {
    
    // errno is a special global variable in C that stores an error code from the most recent operation that failed.
    int err = errno;
    
    // fprintf() is similar to printf(), but it lets you specify where the output should go.
    // stdin	Standard input    file descriptor 0
    // stdout	Standard output   file descriptor 1
    // stderr	Standard error    file descriptor 2
    // file descriptor (FD) is a non-negative integer that uniquely identifies an open file or input/output (I/O) resource within a specific process
    fprintf(stderr, "[%d] %s\n", err, msg);

    // immediately terminates the program abnormally.
    // Unlike exit(), abort() does not perform normal program termination and does not flush standard I/O streams as part of normal cleanup.
    abort();

}

static void do_something(int connfd) {
    char rbuf[64] = {};
    ssize_t n = read(connfd, rbuf, sizeof(rbuf) - 1);
    if (n < 0) {
        msg("read() error");
        return;
    }
    fprintf(stderr, "client says: %s\n", rbuf);

    char wbuf[] = "world";
    write(connfd, wbuf, strlen(wbuf));
}

const size_t k_max_msg = 4096;

static int32_t read_all(int fd, char *buf, size_t n) {
    while(n > 0) {
        ssize_t rv = read(fd, buf, n);
        if (rv <= 0) {
            return -1; // error, or unexpected EOF
        }
        assert((size_t)rv <= n);
        n -= size_t(rv);
        buf += rv;
    }
    return 0;
}

static int32_t write_all(int fd, char *buf, size_t n) {
    while(n > 0) {
        ssize_t rv = write(fd, buf, n);
        if (rv <= 0) {
            return -1; // error
        }
        assert((size_t)rv <= n);
        n -= size_t(rv);
        buf += rv;
    }
   return 0; 
}

static int32_t one_request(int connfd) {
    //4 bytes header;
    char rbuf[k_max_msg + 4];
    errno = 0;

    int32_t err = read_all(connfd, rbuf, 4);
    if (err) {
        msg(errno == 0 ? "EOF" : "read() error");
        return err;
    }

    uint32_t len = 0;
    memcpy(&len, rbuf, 4); // assume little endian
    if (len > k_max_msg) {
        msg("too long");
        return -1;
    }

    // request body
    err = read_all(connfd, &rbuf[4], len);
    if (err) {
        msg("read() error");
        return err;
    }

    // do something
    fprintf(stderr, "client says : %.*s\n", len, &rbuf[4]);

    // reply using the same protocol
    const char reply[] = "world";
    char wbuf[4 + sizeof(reply)];
    len = (uint32_t)strlen(reply);
    memcpy(wbuf, &len, 4);
    memcpy(&wbuf[4], reply, len);
    return write_all(connfd, wbuf, 4+len);
}

int main() {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        die("socket()");
    }

    int val = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &val, sizeof(val));

    // You can specify from which network interface you want to listen



    // Bind
    struct sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(1234);

    // You can specify from which network you want to listen
    // loopback, public, private
    addr.sin_addr.s_addr = ntohl(0);

    // Specify the local IP address (network interface) on which the server listens.
    // INADDR_ANY (0.0.0.0) listens on all available local IPv4 interfaces.
    // Alternatively, specify a particular IP address assigned to this machine.
    // inet_pton(AF_INET, "10.113.12.97", &addr.sin_addr);
    

    int rv = bind(fd, (const struct sockaddr *)&addr, sizeof(addr));
    if (rv) {
        die("bind()");
    }

    // SOMAXCONN is 4096 on linux.
    // Sets the maximum number of pending (unaccepted) connections waiting in the queue,
    rv = listen(fd, SOMAXCONN);
    if (rv) {
        die("listen()");
    }

    while(true) {
        struct sockaddr_in client_addr = {};
        socklen_t addrlen = sizeof(client_addr);
        int connfd = accept(fd, (struct sockaddr *)&client_addr, &addrlen);
        if (connfd < 0) {
            continue;
        }

        while(true) {
            int32_t err = one_request(connfd);
            if (err) {
                break;
            }
        }

        // do_something(connfd);
        close(connfd);
    }
    return 0;
}