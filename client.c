#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
    #define _WIN32_WINNT 0x0600
    #include <winsock2.h>
    #include <ws2tcpip.h>
    typedef SOCKET socket_t;
    #define INVALID_SOCK INVALID_SOCKET
    #define SOCK_ERR SOCKET_ERROR
    #define CLOSESOCKET(s) closesocket(s)
#else
    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    typedef int socket_t;
    #define INVALID_SOCK (-1)
    #define SOCK_ERR (-1)
    #define CLOSESOCKET(s) close(s)
#endif

#define BUFFERSIZE 512
#define IP_MAX_LEN 64

typedef struct _MSG {
    int n1, n2, n3;
} MSG;

static void ErrorHandler(const char *errorMessage) {
    fprintf(stderr, "%s", errorMessage);
}

static int InitSockets(void) {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        ErrorHandler("Errore in WSAStartup().\n");
        return -1;
    }
#endif
    return 0;
}

static void CleanupSockets(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}

static void FlushInputLine(void) {
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {
        /* scarta caratteri residui sulla riga */
    }
}

static int send_all(socket_t s, const char *buf, int len) {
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

static int ReadServerEndpoint(char *ipOut, size_t ipSize, uint16_t *portOut) {
    char ipBuf[IP_MAX_LEN];
    int portInput = 0;

    printf("Inserisci l'indirizzo IP del server: ");
    if (scanf("%63s", ipBuf) != 1) {
        ErrorHandler("Errore nella lettura dell'indirizzo IP.\n");
        return -1;
    }
    FlushInputLine();

    struct in_addr tmpAddr;
    if (inet_pton(AF_INET, ipBuf, &tmpAddr) <= 0) {
        ErrorHandler("Indirizzo IPv4 non valido.\n");
        return -1;
    }

    printf("Inserisci la porta del server (1-65535): ");
    if (scanf("%d", &portInput) != 1) {
        ErrorHandler("Porta non valida: inserisci un numero intero.\n");
        FlushInputLine();
        return -1;
    }
    FlushInputLine();

    if (portInput <= 0 || portInput > 65535) {
        ErrorHandler("Porta fuori intervallo (deve essere tra 1 e 65535).\n");
        return -1;
    }

    snprintf(ipOut, ipSize, "%s", ipBuf);
    *portOut = (uint16_t)portInput;
    return 0;
}

int main(void) {
    if (InitSockets() != 0) {
        return -1;
    }

    char serverIP[IP_MAX_LEN];
    uint16_t serverPort = 0;

    if (ReadServerEndpoint(serverIP, sizeof(serverIP), &serverPort) != 0) {
        CleanupSockets();
        return -1;
    }

    socket_t Csocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (Csocket == INVALID_SOCK) {
        ErrorHandler("Creazione socket fallita.\n");
        CleanupSockets();
        return -1;
    }

    struct sockaddr_in sad;
    memset(&sad, 0, sizeof(sad));
    sad.sin_family = AF_INET;
    sad.sin_port = htons(serverPort);

    if (inet_pton(AF_INET, serverIP, &sad.sin_addr) <= 0) {
        ErrorHandler("Indirizzo IP non valido.\n");
        CLOSESOCKET(Csocket);
        CleanupSockets();
        return -1;
    }

    if (connect(Csocket, (struct sockaddr *)&sad, sizeof(sad)) == SOCK_ERR) {
        ErrorHandler("Connessione fallita.\n");
        CLOSESOCKET(Csocket);
        CleanupSockets();
        return -1;
    }

    char buf[BUFFERSIZE];
    int bytesRcvd = recv(Csocket, buf, BUFFERSIZE - 1, 0);
    if (bytesRcvd <= 0) {
        ErrorHandler("Errore nella ricezione del messaggio iniziale.\n");
        CLOSESOCKET(Csocket);
        CleanupSockets();
        return -1;
    }
    buf[bytesRcvd] = '\0';
    printf("%s\n", buf);

    int n1, n2, n3;

    while (1) {
        printf("\nInserisci tre numeri interi (n1 n2 n3): ");
        int parsed = scanf("%d %d %d", &n1, &n2, &n3);
        if (parsed == EOF) {
            printf("\nInput terminato.\n");
            break;
        }
        if (parsed != 3) {
            printf("Input non valido: inserisci esattamente tre numeri interi.\n");
            FlushInputLine();
            continue;
        }

        MSG outMsg;
        outMsg.n1 = htonl((uint32_t)n1);
        outMsg.n2 = htonl((uint32_t)n2);
        outMsg.n3 = htonl((uint32_t)n3);

        if (send_all(Csocket, (const char *)&outMsg, (int)sizeof(outMsg)) == SOCK_ERR) {
            ErrorHandler("Errore nell'invio dei dati.\n");
            break;
        }

        bytesRcvd = recv(Csocket, buf, BUFFERSIZE - 1, 0);
        if (bytesRcvd <= 0) {
            ErrorHandler("Connessione chiusa dal server.\n");
            break;
        }
        buf[bytesRcvd] = '\0';

        printf("Risposta: %s\n", buf);

        if (strcmp(buf, "QUIT") == 0) {
            break;
        }
    }

    CLOSESOCKET(Csocket);
    CleanupSockets();

#ifdef _WIN32
    system("pause");
#endif
    return 0;
}