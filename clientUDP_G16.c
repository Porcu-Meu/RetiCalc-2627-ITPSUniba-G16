#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32

    #define WIN32_LEAN_AND_MEAN
    #include <winsock2.h>
    #include <ws2tcpip.h>

    typedef SOCKET socket_t;
    typedef int socket_len_t;

    #define CLOSE_SOCKET closesocket
    #define INVALID_SOCK INVALID_SOCKET

#else

    #include <sys/types.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <unistd.h>

    typedef int socket_t;
    typedef socklen_t socket_len_t;

    #define CLOSE_SOCKET close
    #define INVALID_SOCK (-1)

#endif


// Legge una riga da tastiera
// Restituisce 1 se va tutto bene, 0 se termina l'input, -1 se troppo lunga
int leggi_riga(char *buffer, int dimensione) {

    if (fgets(buffer, dimensione, stdin) == NULL) {
        return 0;
    }

    // Controlla se la riga entra nel buffer
    if (strchr(buffer, '\n') == NULL && !feof(stdin)) {

        int c;

        while ((c = getchar()) != '\n' && c != EOF);

        return -1;
    }

    // Elimina Invio ed eventuale ritorno carrello
    buffer[strcspn(buffer, "\r\n")] = '\0';

    return 1;
}


int main() {

    socket_t sockfd = INVALID_SOCK;

    char host[100];
    char porta[10];
    char buffer[1024];

    struct addrinfo hints;
    struct addrinfo *server = NULL;
    struct addrinfo *p;

    int n;
    int risultato;
    int stato = 1;

#ifdef _WIN32

    WSADATA wsa;

    // Inizializza Winsock su Windows
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Errore inizializzazione Winsock\n");
        return 1;
    }

#endif


    // 1. Legge host e porta

    printf("Inserisci host: ");

    if (leggi_riga(host, sizeof(host)) != 1 || host[0] == '\0') {
        printf("Host non valido\n");
        goto fine;
    }

    printf("Inserisci porta: ");

    if (leggi_riga(porta, sizeof(porta)) != 1 || porta[0] == '\0') {
        printf("Porta non valida\n");
        goto fine;
    }


    // 2. Risolve il nome del server

    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;

    risultato = getaddrinfo(host, porta, &hints, &server);

    if (risultato != 0) {
        printf("Errore nella risoluzione DNS\n");
        goto fine;
    }


    // 3. Crea la socket UDP

    // Prova gli indirizzi restituiti dal DNS
    for (p = server; p != NULL; p = p->ai_next) {

        sockfd = socket(p->ai_family,
                        p->ai_socktype,
                        p->ai_protocol);

        if (sockfd != INVALID_SOCK) {
            break;
        }
    }

    if (sockfd == INVALID_SOCK) {
        printf("Impossibile creare la socket\n");
        goto fine;
    }


    // 4. Contatta il server

    strcpy(buffer, "HELLO");

    n = sendto(sockfd, buffer, (int)strlen(buffer), 0,
               p->ai_addr, (socket_len_t)p->ai_addrlen);

    if (n != (int)strlen(buffer)) {
        printf("Errore durante l'invio\n");
        goto fine;
    }


    // 5. Riceve la risposta OK

    n = recvfrom(sockfd, buffer, sizeof(buffer) - 1,
                 0, NULL, NULL);

    if (n < 0) {
        printf("Errore durante la ricezione\n");
        goto fine;
    }

    buffer[n] = '\0';

    printf("Risposta del server: %s\n", buffer);

    if (strcmp(buffer, "OK") != 0) {
        printf("Risposta del server non valida\n");
        goto fine;
    }


    // 6. Legge e invia le stringhe

    while (1) {

        printf("\nInserisci una stringa (vuota per uscire): ");

        risultato = leggi_riga(buffer, sizeof(buffer));

        if (risultato == 0) {
            break;
        }

        if (risultato == -1) {
            printf("Stringa troppo lunga, riprova\n");
            continue;
        }

        // Se la stringa è vuota termina il programma
        if (buffer[0] == '\0') {
            break;
        }


        // Invia la stringa al server

        n = sendto(sockfd, buffer, (int)strlen(buffer), 0,
                   p->ai_addr, (socket_len_t)p->ai_addrlen);

        if (n != (int)strlen(buffer)) {
            printf("Errore durante l'invio\n");
            break;
        }


        // Riceve la stringa modificata

        n = recvfrom(sockfd, buffer, sizeof(buffer) - 1,
                     0, NULL, NULL);

        if (n < 0) {
            printf("Errore durante la ricezione\n");
            break;
        }

        buffer[n] = '\0';


        // 7. Stampa solamente le vocali

        printf("Vocali ricevute: ");

        for (int i = 0; i < n; i++) {

            if (strchr("aeiouAEIOU", buffer[i]) != NULL) {
                printf("%c ", buffer[i]);
            }
        }

        printf("\n");
    }


fine:

    // 8. Chiude la socket

    if (sockfd != INVALID_SOCK) {
        CLOSE_SOCKET(sockfd);
    }

    if (server != NULL) {
        freeaddrinfo(server);
    }

#ifdef _WIN32

    // Chiude Winsock su Windows
    WSACleanup();

#endif

    printf("\nClient terminato.\n");

    return stato;
}