#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifdef _WIN32
    #ifndef _WIN32_WINNT
        #define _WIN32_WINNT 0x0600
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #ifdef _MSC_VER
        #pragma comment(lib, "ws2_32.lib")
    #endif
    typedef SOCKET socket_t;
typedef int socklen_p_t;
#define INVALID_SOCK INVALID_SOCKET
#define SOCK_ERR SOCKET_ERROR
#define CLOSESOCKET(s) closesocket(s)
#define LAST_ERR WSAGetLastError()
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>
#include <unistd.h>
typedef int socket_t;
typedef socklen_t socklen_p_t;
#define INVALID_SOCK (-1)
#define SOCK_ERR (-1)
#define CLOSESOCKET(s) close(s)
#define LAST_ERR errno
#endif

/* Struttura messaggio client-server */
typedef struct _MSG {
    int32_t n1, n2, n3;
} MSG;

/* Errore su stderr */
void ErrorHandler(const char *errorMessage);

/* Gestione socket Windows/Unix */
int InitSockets(void);
void CleanupSockets(void);

/* Invio dati */
int send_all(socket_t s, const char *buf, int len);

/* Ricezione dati */
int recv_all(socket_t s, char *buf, int len);

#endif /* COMMON_H */