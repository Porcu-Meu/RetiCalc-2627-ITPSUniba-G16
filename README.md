# RetiCalc-2627-ITPSUniba-G16

Per la consegna UDP è stato aggiunto un file 'serverdns.c', questo file è da eseguire sullo stesso PC del client.
Bisogna cambiare l'IP del server DNS nelle configurazioni di rete.

In consegnaUDP si troveranno:
- Client UDP (clientUDP_G16.c), il client si occupa di risolvere il nome dell'host e collegarsi al server UDP
- Server UDP (serverUDP_G16.c), il server UDP si occupa di ricevere i messaggi, a differenza dell'ultimo progetto, abbiamo implementate l'asincronia della ricezione dei messaggi utilizzando i thread. ogni volta che viene aperta una comunicazione si apre un thread diverso che gestisce la comunicazione
- dnsserver.c, si occupa di risolvere i nomi dell'host. per avviarlo basta andare nel terminale ed usare il file compilato con dnsserver.exe [porta] [nome host] [indirizzo ip server] (dnsserver 53 server.lan 10.76.75.128)