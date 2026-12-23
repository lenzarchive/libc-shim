#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstddef>

namespace shim {
namespace win {

struct guest_pollfd {
    int fd;
    short events;
    short revents;
};

int poll(void *fds, size_t nfds, int timeout);
int select(int nfds, void *rd, void *wr, void *ex, const void *timeout);
bool set_nonblock(int fd);
int set_timeout(int fd, int option, const void *value, size_t len);

}
}
