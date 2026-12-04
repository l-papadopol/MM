# MadModem 0.6.6

Questa versione integra i contributi di **Costantino Cerrotta, IC8TEM** nel
progetto MadModem di **Lucian-Ioan Papadopol, IZ6NNH**.

### Revisione R15

In FT8 e FT4 il cambio di banda da MM o dal CAT mette in pausa l’automazione
e cancella il TX preparato e le code della banda precedente. La coda chiamanti
mostra l’età in slot e dà precedenza alle chiamate dirette recenti. Nella lista
CQ, o dal menu contestuale di STOP, «Ferma e rimetti in coda» conserva il
corrispondente fino a un nuovo CQ. Per ripartire usare Avvia lista.

Il CAT di rete ritenta la connessione ogni cinque secondi e rilegge lo stato
della radio. Il pannello CAT mostra il modo richiesto e quello ricevuto.
Dopo dieci secondi senza blocchi audio in RX, MM tenta un riavvio dell’ingresso.
Le impostazioni includono una prova UDP mediante heartbeat e la protezione
della rotella nei dialoghi. Il controllo automatico degli aggiornamenti è
giornaliero e mostra una proposta non modale.

### Revisione R14

Il registro usa la stazione attiva di MadModem. Dal menu Registro si apre
la pagina Utente / QTH / Macro di MM. Un QSO manuale conserva la stazione
con cui è iniziata la compilazione. Il successivo usa la nuova stazione.
Il registro propone il modo corrente e, con CAT collegato, la frequenza
letta dalla radio quando si apre la finestra. Il comando contest apre i
campi di scambio. Cabrillo propone il QTH attivo anche se più profili
hanno lo stesso nominativo.

### Revisione R13

QLog importa automaticamente il registro ADIF della versione precedente
usando il percorso salvato in MadModem. Il file originale resta intatto.
La finestra adotta tema, font e lingua di MadModem e riprende la
disposizione di QLog con tabella, filtri e inserimento QSO in basso.

### Revisione R12

Il registro usa la tabella, i filtri e i dialoghi originali di QLog
0.54.2. **Ctrl+L** apre la finestra con profili di stazione, statistiche,
diplomi, Cabrillo, QSL, callbook e ON4KST. QLog parte in un processo dedicato
e MadModem aggiorna il proprio indice in background. L'importazione e
l'esportazione ADIF si gestiscono dalla finestra QLog.

### Revisione R10

In FT8 la R10 controlla i recuperi deboli sovrapposti a un segnale più forte
verificando il messaggio sull'audio residuo. Controlla anche la forma dei
nominativi lunghi nei CQ non standard recuperati via OSD.

In Impostazioni → User / QTH / Macros, con Contest attivo in CW o RTTY,
si apre la scheda **Macro del contest** del profilo in uso. Le modifiche
aggiornano le etichette e il testo trasmesso dai pulsanti di quel profilo.
La scheda **Macro standard** consente di modificare il banco condiviso.

Il [confronto tra decoder FT8 e FT4](README.md#più-decodifiche-con-impulsi-e-doppler)
riporta i vantaggi misurati con impulsi, deriva e banda affollata.

### Novità della 0.6.6

- Con CAT Hamlib, la preferenza USB o Data/Pkt si applica anche in ricezione
  per FT8, FT4, Q65 e MSK144. Vale al collegamento, al cambio di modo e durante
  il QSY delle bande FT.
- Recupero CQ in FT8 e FT4 tramite combinazione delle metriche di due slot della stessa parità.
- NB2 Auto rileva i possibili impulsi e avvia NB2 solo nelle finestre interessate.
  Il ritardo audio resta costante.
- Noise blanker NB2 ottimizzato anche per CW, RTTY e i loro skimmer. LPC viene
  sostituito da NB2 normale nelle configurazioni esistenti. Notch delle portanti MSK144.
- Strumenti potenza/ROS/ALC, preset e memoria RF per banda, potenza Tune e protezione ROS.
- Fonti del locatore, lista utenti LoTW con indicatori e filtro FT.
- Richiamo FT del DX decodificato, reset dei soli indicatori già lavorato,
  durata dei ping MSK144 e tema YA-NEC.
- Split Rig/Fake It anche per MSK144 e Q65 e miglioramenti CAT Icom.
- Ripristino dell'identità Windows originale: MadModem, stesso AppId,
  installazione predefinita in `%LOCALAPPDATA%\Programs\MadModem` e dati personali
  nelle cartelle AppData di sistema.
- Aggiornamenti dal repository `l-papadopol/MM`, crediti aggiornati e documentazione consolidata.
- STOP FT8/FT4 resta attivo durante il richiamo automatico. Il blocco ROS si applica
  anche al CW seriale e richiede misure valide consecutive per scattare.
- Tune attende la conferma CAT della potenza ridotta. MSK144 e Q65 verificano
  la scadenza del periodo prima di avviare l'audio.
- GitHub pubblica i pacchetti dopo le verifiche di tutte le piattaforme selezionate.

Sono mantenuti correzione Doppler, decoder, sequencer, Evil Auto QSO, tracce
operative e numero di build nel titolo. Il numero di build viene assegnato dal
workflow di distribuzione GitHub.

Consultare la [guida agli strumenti](docs/FEATURES.md) e le
[istruzioni sui dati di installazioni precedenti](docs/INSTALLATION.md).
