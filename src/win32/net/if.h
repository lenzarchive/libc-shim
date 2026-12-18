#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#define IFNAMSIZ 16
struct if_nameindex { unsigned int if_index; char* if_name; };
static inline unsigned int if_nametoindex(const char* n) { return 0; }
static inline char* if_indextoname(unsigned int i, char* n) { return NULL; }
static inline struct if_nameindex* if_nameindex(void) { return NULL; }
static inline void if_freenameindex(struct if_nameindex* p) {}
