#include "common.h"

void ErrorHandler(const char *errorMessage) {
    fprintf(stderr, "%s", errorMessage);
}

int InitSockets(void) {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        ErrorHandler("Errore in WSAStartup().\n");
        return -1;
    }
#endif
    return 0;
}

void CleanupSockets(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

int send_all(socket_t s, const char *buf, int len) {
    int total = 0;
    while (total < len) {
        int n = send(s, buf + total, len - total, 0);
        if (n == SOCK_ERR || n == 0) {
            return SOCK_ERR;
        }
        total += n;
    }
    return total;
}

int recv_all(socket_t s, char *buf, int len) {
    int total = 0;
    while (total < len) {
        int n = recv(s, buf + total, len - total, 0);
        if (n <= 0) {
            return n;
        }
        total += n;
    }
    return total;
}