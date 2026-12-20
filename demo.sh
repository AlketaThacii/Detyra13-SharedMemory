#!/bin/bash
# demo.sh - Demonstrimi hap pas hapi i Detyrës 13 (Shared Memory klient-server)
# Përdorimi: në Terminalin 1 nisni ./server, pastaj në Terminalin 2: ./demo.sh
# Pas çdo hapi shtypni Enter për të vazhduar.

cd "$(dirname "$0")" || exit 1

pauze() { echo; read -r -p ">>> Shtyp Enter per hapin tjeter..." _; echo; }
hapi()  { echo "=================================================="; echo " $1"; echo "=================================================="; }

# Kompajlo nëse mungojnë programet
if [ ! -x ./server ] || [ ! -x ./client ]; then
    echo "Duke kompajluar..."; make || exit 1
fi

# Kontrollo nëse serveri është aktiv
if ! ./client TIME >/dev/null 2>&1; then
    echo "Serveri nuk eshte aktiv. Hapni nje terminal tjeter dhe ekzekutoni:  ./server"
    echo "(ose 'sudo ./server' nese SHM_LOCK deshton)"
    exit 1
fi

hapi "1. Resurset IPC ne kernel (ipcs): segmenti 660, locked, 3 semafore"
ipcs -m -s
pauze

hapi "2. Kerkesa te ndryshme nga klienti"
for cmd in "UPPER pershendetje nga FIEK" "REVERSE Sisteme Operative" \
           "COUNT memoria e perbashket eshte e shpejte" "SUM 10 20 30.5" "TIME"; do
    echo "$ ./client \"$cmd\""
    ./client "$cmd"
    sleep 0.3
done
pauze

hapi "3. Gjendja e segmentit me IPC_STAT (komanda STAT)"
./client STAT
pauze

hapi "4. Tre kliente njekohesisht (sinkronizimi me semafore)"
for i in 1 2 3; do ./client "UPPER paralel $i" & done
wait
pauze

hapi "5. Ndalimi i serverit: SHM_UNLOCK dhe IPC_RMID (shih Terminalin 1)"
./client SHUTDOWN
sleep 0.5
pauze

hapi "6. Verifikimi: ipcs duhet te jete bosh"
ipcs -m -s
echo "Demonstrimi perfundoi."
