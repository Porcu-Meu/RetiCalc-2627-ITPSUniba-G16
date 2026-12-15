/*
 * clientUDP_G16.c - client UDP
 * Uso: clientUDP_G16 [ip_dns[:porta_dns]]      (default: 127.0.0.1:5300)
 * Il nome dell'host viene risolto ESCLUSIVAMENTE interrogando il server DNS.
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
    #include <sys/time.h>

    typedef int socket_t;
    typedef socklen_t socket_len_t;
    #define CLOSE_SOCKET close
    #define INVALID_SOCK (-1)
#endif

#define DNS_DEFAULT_PORT 5300

static void imposta_timeout(socket_t s, int ms) {
#ifdef _WIN32
    DWORD t = (DWORD) ms;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *) &t, sizeof(t));
#else
    struct timeval t;
    t.tv_sec = ms / 1000;
    t.tv_usec = (ms % 1000) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof(t));
#endif
}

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

// Salta un nome DNS (etichette o puntatore) e restituisce la nuova posizione, -1 se errore
static int salta_nome(const unsigned char *r, int n, int pos) {
    while (pos < n) {
        int c = r[pos];
        if (c == 0) return pos + 1;
        if ((c & 0xC0) == 0xC0) return pos + 2;
        pos += c + 1;
    }
    return -1;
}

// Chiede al server DNS (ip_dns:porta_dns) l'indirizzo IPv4 di "name".
// Restituisce 0 se ok, -1 in caso di errore.
static int dns_resolve(const char *name, const char *ip_dns, int porta_dns, struct in_addr *out) {
    unsigned char q[512], r[512];
    int len = 12, n, pos, an;
    struct sockaddr_in dns;
    socket_t s;

    memset(q, 0, sizeof(q));
    q[0] = 0x12; q[1] = 0x34;          // ID
    q[2] = 0x01;                       // RD
    q[5] = 1;                          // QDCOUNT

    // nome in formato a etichette
    const char *p = name;
    while (*p) {
        const char *dot = strchr(p, '.');
        int l = dot ? (int) (dot - p) : (int) strlen(p);
        if (l <= 0 || l > 63 || len + l + 1 > 500) return -1;
        q[len++] = (unsigned char) l;
        memcpy(q + len, p, (size_t) l);
        len += l;
        p += l;
        if (*p == '.') p++;
    }
    q[len++] = 0;
    q[len++] = 0; q[len++] = 1;        // TYPE A
    q[len++] = 0; q[len++] = 1;        // CLASS IN

    memset(&dns, 0, sizeof(dns));
    dns.sin_family = AF_INET;
    dns.sin_port = htons((unsigned short) porta_dns);
    if (inet_pton(AF_INET, ip_dns, &dns.sin_addr) != 1) return -1;

    s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCK) return -1;
    imposta_timeout(s, 3000);

    if (sendto(s, (const char *) q, len, 0, (struct sockaddr *) &dns, sizeof(dns)) != len) {
        CLOSE_SOCKET(s);
        return -1;
    }
    n = (int) recvfrom(s, (char *) r, sizeof(r), 0, NULL, NULL);
    CLOSE_SOCKET(s);

    if (n < 12 || r[0] != q[0] || r[1] != q[1]) return -1;
    if (!(r[2] & 0x80) || (r[3] & 0x0F) != 0) return -1;     // non e' una risposta OK
    an = r[6] << 8 | r[7];
    if (an < 1) return -1;

    pos = salta_nome(r, n, 12);
    if (pos < 0) return -1;
    pos += 4;                                                // QTYPE + QCLASS

    for (int i = 0; i < an; i++) {
        pos = salta_nome(r, n, pos);
        if (pos < 0 || pos + 10 > n) return -1;
        int type = r[pos] << 8 | r[pos + 1];
        int rdlen = r[pos + 8] << 8 | r[pos + 9];
        pos += 10;
        if (pos + rdlen > n) return -1;
        if (type == 1 && rdlen == 4) {
            memcpy(out, r + pos, 4);
            return 0;
        }
        pos += rdlen;
    }
    return -1;
}

int main(int argc, char *argv[]) {

    socket_t sockfd = INVALID_SOCK;

    char host[100];
    char porta[10];
    char buffer[1024];

    struct sockaddr_in dest;
    struct in_addr ip;
    int porta_num;

    char dns_ip[64] = "127.0.0.1";
    int dns_port = DNS_DEFAULT_PORT;

    int n;
    int risultato;
    int stato = EXIT_FAILURE;

    // Argomento opzionale: server DNS (ip[:porta])
    if (argc > 1) {
        char *due_punti;
        strncpy(dns_ip, argv[1], sizeof(dns_ip) - 1);
        dns_ip[sizeof(dns_ip) - 1] = '\0';
        due_punti = strchr(dns_ip, ':');
        if (due_punti != NULL) {
            *due_punti = '\0';
            dns_port = atoi(due_punti + 1);
        }
        if (dns_port <= 0 || dns_port > 65535) {
            printf("Porta DNS non valida\n");
            return EXIT_FAILURE;
        }
    }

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

    porta_num = atoi(porta);
    if (porta_num <= 0 || porta_num > 65535) {
        printf("Porta non valida\n");
        goto fine;
    }


    // 2. Risolve il nome del server usando solo il server DNS

    if (dns_resolve(host, dns_ip, dns_port, &ip) != 0) {
        printf("Impossibile risolvere \"%s\" tramite il server DNS %s:%d\n",
               host, dns_ip, dns_port);
        goto fine;
    }

    printf("DNS %s:%d -> %s = %s\n", dns_ip, dns_port, host, inet_ntoa(ip));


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

            if (strchr("AEIOU", buffer[i]) != NULL && buffer[i] != '\0') {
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