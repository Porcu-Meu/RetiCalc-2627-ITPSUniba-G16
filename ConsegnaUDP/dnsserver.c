#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#define BUF_SIZE 512

/* Decodifica un nome DNS (es. \x0aserver-udp\x03lan\x00) in "server-udp.lan" */
static int decode_qname(const unsigned char *buf, int buf_len, int offset, char *out, int out_size) {
    int pos = offset;
    int out_idx = 0;
    int jumped = 0;
    int next_offset = offset;

    while (pos < buf_len) {
        unsigned char len = buf[pos];

        /* Puntatore di compressione DNS (due bit piu' alti a 1) */
        if ((len & 0xC0) == 0xC0) {
            if (pos + 1 >= buf_len) return -1;
            if (!jumped) next_offset = pos + 2;
            pos = ((len & 0x3F) << 8) | buf[pos + 1];
            jumped = 1;
            continue;
        }

        if (len == 0) {
            if (!jumped) next_offset = pos + 1;
            if (out_idx == 0 && out_size > 0) out[0] = '\0';
            return next_offset;
        }

        pos++;
        if (pos + len > buf_len) return -1;

        if (out_idx > 0) {
            if (out_idx + 1 >= out_size) return -1;
            out[out_idx++] = '.';
        }
        if (out_idx + len >= out_size) return -1;

        memcpy(out + out_idx, buf + pos, len);
        out_idx += len;
        out[out_idx] = '\0';
        pos += len;
    }

    return -1;
}

int main(int argc, char *argv[]) {
    if (argc < 4) {
        fprintf(stderr, "Uso: %s <porta> <hostname> <ip_risposta>\n", argv[0]);
        fprintf(stderr, "Esempio: %s 5353 server-udp.lan 127.0.0.1\n", argv[0]);
        return EXIT_FAILURE;
    }

    int port = atoi(argv[1]);
    const char *target_host = argv[2];
    const char *target_ip_str = argv[3];

    struct in_addr target_ip;
    if (inet_pton(AF_INET, target_ip_str, &target_ip) != 1) {
        fprintf(stderr, "Indirizzo IP non valido: %s\n", target_ip_str);
        return EXIT_FAILURE;
    }

    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons((uint16_t) port);
    serv_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sock, (struct sockaddr *) &serv_addr, sizeof(serv_addr)) < 0) {
        perror("bind (su porta 53 serve sudo)");
        close(sock);
        return EXIT_FAILURE;
    }

    printf("Mini DNS in ascolto su porta %d: %s -> %s\n", port, target_host, target_ip_str);

    for (;;) {
        unsigned char req[BUF_SIZE];
        struct sockaddr_in cli_addr;
        socklen_t cli_len = sizeof(cli_addr);

        ssize_t n = recvfrom(sock, req, sizeof(req), 0, (struct sockaddr *) &cli_addr, &cli_len);
        if (n < 12) continue;

        uint16_t qdcount = ntohs(*(uint16_t *) &req[4]);
        if (qdcount < 1) continue;

        char qname[256];
        int q_end = decode_qname(req, (int) n, 12, qname, sizeof(qname));
        if (q_end < 0 || q_end + 4 > n) continue;

        uint16_t qtype  = ntohs(*(uint16_t *) &req[q_end]);
        uint16_t qclass = ntohs(*(uint16_t *) &req[q_end + 2]);
        int question_len = (q_end + 4) - 12;

        printf("Query per \"%s\" (QTYPE=%u, QCLASS=%u)\n", qname, qtype, qclass);

        unsigned char resp[BUF_SIZE];
        memset(resp, 0, sizeof(resp));

        /* Copia ID transazione */
        resp[0] = req[0];
        resp[1] = req[1];

        /* Copia sezione Question */
        memcpy(&resp[12], &req[12], (size_t) question_len);

        /* QDCOUNT = 1 */
        resp[4] = 0;
        resp[5] = 1;

        if (qtype == 1 && qclass == 1 && strcmp(qname, target_host) == 0) {
            /* Standard query response, No error: flags = 0x8180 */
            resp[2] = 0x81;
            resp[3] = 0x80;
            /* ANCOUNT = 1 */
            resp[6] = 0;
            resp[7] = 1;

            int idx = 12 + question_len;
            /* Puntatore al nome nella Question (offset 12 -> 0xC00C) */
            resp[idx++] = 0xC0;
            resp[idx++] = 0x0C;

            /* TYPE = A (1), CLASS = IN (1) */
            resp[idx++] = 0x00; resp[idx++] = 0x01;
            resp[idx++] = 0x00; resp[idx++] = 0x01;

            /* TTL = 60 secondi */
            uint32_t ttl = htonl(60);
            memcpy(&resp[idx], &ttl, 4);
            idx += 4;

            /* RDLENGTH = 4 e RDATA = IPv4 */
            resp[idx++] = 0x00; resp[idx++] = 0x04;
            memcpy(&resp[idx], &target_ip.s_addr, 4);
            idx += 4;

            sendto(sock, resp, (size_t) idx, 0, (struct sockaddr *) &cli_addr, cli_len);
        } else {
            /* Risposta con RCODE = 3 (NXDOMAIN) per nomi/tipi non gestiti */
            resp[2] = 0x81;
            resp[3] = 0x83;
            sendto(sock, resp, (size_t) (12 + question_len), 0, (struct sockaddr *) &cli_addr, cli_len);
        }
    }

    close(sock);
    return EXIT_SUCCESS;
}