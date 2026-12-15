/*
 * clientUDP_G16.c - client UDP
 * Il nome dell'host inserito dall'utente viene risolto con gethostbyname().
 */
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

int main(void) {

    socket_t sockfd = INVALID_SOCK;

    char host[100];
    char porta[10];
    char buffer[1024];

    struct hostent *remoteHost;
    struct sockaddr_in dest;
    struct in_addr ip;
    int porta_num;

    int n;
    int risultato;
    int stato = EXIT_FAILURE;

#ifdef _WIN32

    WSADATA wsa;

    // Inizializza Winsock su Windows
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("Errore inizializzazione Winsock\n");
        return EXIT_FAILURE;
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

    porta_num = atoi(porta);
    if (porta_num <= 0 || porta_num > 65535) {
        printf("Porta non valida\n");
        goto fine;
    }


    // 2. Risolve il nome del server con gethostbyname()

    remoteHost = gethostbyname(host);

    if (remoteHost == NULL || remoteHost->h_addrtype != AF_INET
            || remoteHost->h_addr_list[0] == NULL) {
        printf("Errore nella risoluzione del nome \"%s\"\n", host);
        goto fine;
    }

    memcpy(&ip, remoteHost->h_addr_list[0], sizeof(ip));
    printf("Risultato di gethostbyname(%s): %s\n", host, inet_ntoa(ip));


    // 3. Crea la socket UDP

    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;
    dest.sin_port = htons((unsigned short) porta_num);
    dest.sin_addr = ip;

    sockfd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    if (sockfd == INVALID_SOCK) {
        printf("Impossibile creare la socket\n");
        goto fine;
    }


    // 4. Contatta il server

    strcpy(buffer, "HELLO");

    n = (int) sendto(sockfd, buffer, (int) strlen(buffer), 0,
                     (struct sockaddr *) &dest, (socket_len_t) sizeof(dest));

    if (n != (int) strlen(buffer)) {
        printf("Errore durante l'invio\n");
        goto fine;
    }


    // 5. Riceve la risposta OK

    n = (int) recvfrom(sockfd, buffer, sizeof(buffer) - 1, 0, NULL, NULL);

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

    stato = EXIT_SUCCESS;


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

        // Se la stringa e' vuota termina il programma
        if (buffer[0] == '\0') {
            break;
        }


        // Invia la stringa al server

        n = (int) sendto(sockfd, buffer, (int) strlen(buffer), 0,
                         (struct sockaddr *) &dest, (socket_len_t) sizeof(dest));

        if (n != (int) strlen(buffer)) {
            printf("Errore durante l'invio\n");
            stato = EXIT_FAILURE;
            break;
        }


        // Riceve la stringa modificata

        n = (int) recvfrom(sockfd, buffer, sizeof(buffer) - 1, 0, NULL, NULL);

        if (n < 0) {
            printf("Errore durante la ricezione\n");
            stato = EXIT_FAILURE;
            break;
        }

        buffer[n] = '\0';


        // 7. Stampa solamente le vocali MAIUSCOLE

        printf("Vocali maiuscole ricevute: ");

        for (int i = 0; i < n; i++) {

            if (buffer[i] != '\0' && strchr("AEIOU", buffer[i]) != NULL) {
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

#ifdef _WIN32

    // Chiude Winsock su Windows
    WSACleanup();

#endif

    printf("\nClient terminato.\n");

    return stato;
}