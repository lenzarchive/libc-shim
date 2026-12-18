#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
static inline struct hostent* gethostent(void) { return NULL; }
static inline struct hostent* gethostbyname2(const char* n, int af) { return gethostbyname(n); }
