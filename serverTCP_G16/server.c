#include "../comune/common.h"
#define PORTA 5000

int main(void) {
    if (InitSockets() != 0) {
        exit(-1);
    }

    socket_t sock;
    socket_t current_sock;
    struct sockaddr_in server, client;
    socklen_p_t length;

    sock = socket(PF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCK) {
        fprintf(stderr, "Socket error: %d\n", LAST_ERR);
        CleanupSockets();
        exit(-1);
    }

    int opt = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    memset(&server, 0, sizeof(server));
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = htonl(INADDR_ANY);
    server.sin_port = htons(PORTA);

    if (bind(sock, (struct sockaddr *)&server, sizeof(server)) == SOCK_ERR) {
        fprintf(stderr, "Binding error: %d\n", LAST_ERR);
        CLOSESOCKET(sock);
        CleanupSockets();
        exit(-1);
    }

    if (listen(sock, 3) == SOCK_ERR) {
        fprintf(stderr, "Listen error: %d\n", LAST_ERR);
        CLOSESOCKET(sock);
        CleanupSockets();
        exit(-1);
    }

    printf("Server in ascolto sulla porta %d...\n", PORTA);

    while (1) {
        length = sizeof(client);
        current_sock = accept(sock, (struct sockaddr *)&client, &length);
        if (current_sock == INVALID_SOCK) {
            fprintf(stderr, "Accept error: %d\n", LAST_ERR);
            continue;
        }

        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client.sin_addr, ip_str, sizeof(ip_str));
        printf("connesso con il client il cui nome IP: %s\n", ip_str);

        const char *conn_msg = "connessione avvenuta";
        if (send_all(current_sock, conn_msg, (int)strlen(conn_msg)) == SOCK_ERR) {
            fprintf(stderr, "Send error: %d\n", LAST_ERR);
            CLOSESOCKET(current_sock);
            continue;
        }

        while (1) {
            MSG messaggio;
            int ricevuti = recv_all(current_sock, (char *)&messaggio, (int)sizeof(messaggio));
            if (ricevuti <= 0) {
                break;
            }

            int n1 = (int32_t)ntohl((uint32_t)messaggio.n1);
            int n2 = (int32_t)ntohl((uint32_t)messaggio.n2);
            int n3 = (int32_t)ntohl((uint32_t)messaggio.n3);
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

        CLOSESOCKET(current_sock);
    }

    CLOSESOCKET(sock);
    CleanupSockets();
    return 0;
}