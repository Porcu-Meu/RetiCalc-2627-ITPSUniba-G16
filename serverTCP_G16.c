#ifdef _WIN32
    #ifndef _WIN32_WINNT
        #define _WIN32_WINNT 0x0600
    #endif
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef SOCKET sock_t;
    typedef int socklen_p_t;
    #define INVALID_S INVALID_SOCKET
    #define SOCK_ERR SOCKET_ERROR
    #define CLOSE_S closesocket
    #define LAST_ERR WSAGetLastError()
#else
    #include <arpa/inet.h>
    #include <errno.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <unistd.h>
    typedef int sock_t;
    typedef socklen_t socklen_p_t;
    #define INVALID_S (-1)
    #define SOCK_ERR (-1)
    #define CLOSE_S close
    #define LAST_ERR errno
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//definisco messaggio che arriverà dal client
typedef struct _MSG{
    int n1,n2,n3;
} MSG;

static int recv_all(sock_t s, char *buf, int len) {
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

static int send_all(sock_t s, const char *buf, int len) {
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

int main (int argc, char* argv[]){
    (void)argc;
    (void)argv;

#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "WSAStartup error\n");
        exit(-1);
    }
#endif

    sock_t sock;
    struct sockaddr_in server,client;
    socklen_p_t lenght;
    sock_t current_sock;
    int porta=5000;

    sock=socket(PF_INET, SOCK_STREAM, 0); //inizializzazione socket
    if(sock==INVALID_S){
        fprintf(stderr, "Socket error: %d\n", LAST_ERR);
#ifdef _WIN32
        WSACleanup();
#endif
        exit(-1);
    }

    int opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    memset(&server, 0, sizeof(server));
    server.sin_family = PF_INET; //specifica l'address family
    server.sin_addr.s_addr = htonl(INADDR_ANY); //sceglie un qualsiasi indirizzo disponibile
    server.sin_port = htons(porta); //converte l'intero in byte ricordando l'ordinamento di byte che sfrutta il sistema operativo 

    //Binding
    if(bind(sock, (struct sockaddr *)&server, sizeof(server))==SOCK_ERR){
        fprintf(stderr, "Binding error: %d\n", LAST_ERR);
        CLOSE_S(sock);
#ifdef _WIN32
        WSACleanup();
#endif
        exit(-1);
    }

    //getsockname
    socklen_p_t server_len = sizeof(server);
    if(getsockname(sock, (struct sockaddr *)&server, &server_len)==SOCK_ERR){
        fprintf(stderr, "Error: %d\n", LAST_ERR);
        CLOSE_S(sock);
#ifdef _WIN32
        WSACleanup();
#endif
        exit(-1);
    }

    //listen
    if(listen(sock, 3)==SOCK_ERR){
        fprintf(stderr, "Listen error: %d\n", LAST_ERR);
        CLOSE_S(sock);
#ifdef _WIN32
        WSACleanup();
#endif
        exit(-1);
    }

    //accept
    while(1){
        lenght = sizeof(client);
        current_sock = accept(sock, (struct sockaddr *)&client, &lenght);
        if(current_sock == INVALID_S){
            fprintf(stderr, "Accept error: %d\n", LAST_ERR);
            continue;
        }

        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client.sin_addr, ip_str, sizeof(ip_str));
        printf("connesso con il client il cui nome IP: %s\n", ip_str);

        const char *conn_msg = "connessione avvenuta";
        if (send_all(current_sock, conn_msg, (int)strlen(conn_msg)) == SOCK_ERR) {
            fprintf(stderr, "Send error: %d\n", LAST_ERR);
            CLOSE_S(current_sock);
            continue;
        }

        while (1) {
            MSG messaggio;
            int ricevuti = recv_all(current_sock, (char *)&messaggio, (int)sizeof(messaggio));
            if (ricevuti <= 0) {
                break;
            }

            int n1 = ntohl(messaggio.n1);
            int n2 = ntohl(messaggio.n2);
            int n3 = ntohl(messaggio.n3);
            int res = n1 + n2 - n3;

            printf("la somma di %d+%d-%d=%d\n", n1, n2, n3, res);

            char risp[64];
            if (res == 100) {
                snprintf(risp, sizeof(risp), "QUIT");
                if (send_all(current_sock, risp, (int)strlen(risp)) == SOCK_ERR) {
                    fprintf(stderr, "Send error: %d\n", LAST_ERR);
                }
                break;
            } else {
                snprintf(risp, sizeof(risp), "%d", res);
                if (send_all(current_sock, risp, (int)strlen(risp)) == SOCK_ERR) {
                    fprintf(stderr, "Send error: %d\n", LAST_ERR);
                    break;
                }
            }
        }

        CLOSE_S(current_sock);
    }

    CLOSE_S(sock);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
