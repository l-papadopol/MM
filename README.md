# MadModem 0.6.6

**MadModem (MM)** è un'applicazione libera per radioamatori: modi digitali, audio,
waterfall, controllo radio e rotore, logbook QLog e mappe in un unico programma Qt.
Sviluppato da **Lucian-Ioan Papadopol, IZ6NNH** — [madexp.it](https://www.madexp.it).

Free amateur-radio software combining digital modes, CAT/PTT, antenna rotator
control and logging. Interface and built-in help are available in six languages.

## Più decodifiche con impulsi e Doppler

MadModem combina **Auto-NB2**, recupero dei segnali deboli e correzione
Doppler in ricezione. Nel banco sintetico FT8 con rumore impulsivo ha
recuperato **148 messaggi corretti contro 128 di JTDX (+16%)**. Nei periodi
con deriva, MadModem ha recuperato **114 FT8 e 104 FT4**, contro **101 FT8
e 81 FT4** di JTDX.

| Messaggi corretti nel banco sintetico | **MadModem R10** | JTDX | MSHV | WSJT-X |
| --- | ---: | ---: | ---: | ---: |
| FT8, combinazioni di disturbi | **303** | 283 | 242 | 241 |
| FT4, combinazioni di disturbi | **236** | 176 | 186 | 183 |
| FT8, prova estrema da 48 portanti per periodo | **7** | 3 | 3 | 3 |
| FT4, prova estrema da 48 portanti per periodo | **3** | 0 | 0 | 0 |

Il confronto usa gli stessi ingressi per tutti i decoder. Il banco
incrocia impulsi, QSB globale e selettivo, sovrapposizioni e Doppler.
Il banco con deriva usa un contesto VHF. Nelle combinazioni di disturbi
in FT4 MadModem ha recuperato il 34% di messaggi in più rispetto a JTDX.
Nel fattoriale FT8 la R10 ha emesso un falso, mentre JTDX, MSHV e
WSJT-X ne hanno emessi zero. La R10 ha richiesto in media 5,11 s di
CPU per periodo FT8 e 1,22 s per FT4, contro 2,95 s e 0,42 s di JTDX.

Sulle [registrazioni di IC8TEM](https://github.com/ic8tem/MadModem-test-recordings/tree/47b3538d2f997f878811986ba599b8e72ab10631)
la R10 ha mantenuto i 2.153 riscontri FT8 della R9 sui 40 m e ha scartato
i due sospetti rimasti tra i sei verificati sull'audio. In una prova in
stazione del 29 novembre 2026 sui 20 m, alle 18:42:45 UTC, MadModem ha mostrato
quattro decodifiche contro tre di JTDX. Il messaggio in più era
`CQ IK4LZH JN54` a −19 dB.

## Funzioni

- FT8, FT4, MSK144, Q65, CW, RTTY, BPSK/QPSK, MFSK, Feld Hell, SSTV e WEFAX.
- Sequencer FT8/FT4, code CQ con priorità, Evil Auto QSO e correzione Doppler.
- Noise blanker RX NB2 per FT8, FT4, CW, RTTY e altri modi, e notch delle portanti MSK144; durata dei ping.
- CAT/PTT Hamlib, split Rig/Fake It, potenza RF per banda e strumenti Po/ROS/ALC.
- Ricevitori CW nativo e neurale, skimmer CW/RTTY, manipolazione audio e seriale.
- Registro QLog con profili di stazione, filtri, statistiche, diplomi, QSL, contest e servizi online.
- Fonti del locatore, indicatori e filtro LoTW.
- Mappe QSO, inseguimento rotore, scheduler UTC, macro, registrazione e analisi WAV.
- Temi grafici, incluso YA-NEC; log operativo e diagnostica di sessione compressa.

I contributi di **Costantino Cerrotta, IC8TEM** sono integrati in MadModem.
Funzioni e comandi sono descritti nella [guida agli strumenti](docs/FEATURES.md).
Crediti completi in [AUTHORS.md](AUTHORS.md).

## Registro QLog

MadModem avvia QLog in background e apre la sua finestra con **Ctrl+L**.
I QSO e gli indicatori di attività usano il database SQLite di QLog. Al
primo avvio, MadModem legge il percorso ADIF salvato nelle impostazioni
precedenti o cerca il consueto `logbook.adi`. L'importazione avviene in
background. Il file ADIF resta disponibile e le importazioni successive
si avviano dal menu **File** di QLog.

La finestra mostra la tabella e i filtri nativi di QLog con l'inserimento
dei QSO nel pannello sottostante. Riprende tema, font e lingua da MadModem.
Nominativo, nome, QTH, locatore, radio e antenna provengono dalle impostazioni
di MM. Dal menu **Registro** puoi aprire le impostazioni di stazione oppure
modificare i riferimenti per diplomi e attivazioni associati a quel QTH.
Il registro conserva i dati di stazione acquisiti all’inizio di un QSO
manuale anche se cambi stazione prima di salvarlo.

Il menu **Servizi online e QSL**
gestisce HamQTH, QRZ.com, LoTW, eQSL, Club Log, HRDLog.net, Cloudlog e Wavelog.
**Vista** apre i pannelli statistiche e ON4KST. QLog riutilizza l’account
callbook QRZ.com configurato in MM. Le credenziali proprie dei servizi QLog,
compresa la chiave separata di QRZ Logbook, usano il portachiavi del sistema.

## Download e installazione

Scaricare i pacchetti da [GitHub Releases](https://github.com/l-papadopol/MM/releases).
Anche il controllo aggiornamenti del programma utilizza questo repository.

| Sistema | Installer | Portabile |
| --- | --- | --- |
| Windows x64 | EXE AutoCPU | ZIP Compatible o AVX2/FMA |
| Ubuntu 24.04 / Mint 22.x x64 | RUN, DEB | TAR.GZ, ZIP |
| Fedora 43 x64 | RUN, RPM | TAR.GZ, ZIP |
| macOS 15+ Intel / Apple Silicon | PKG | App ZIP, DMG |

Su Windows l'installer usa il nome **MadModem**, il percorso predefinito
`%LOCALAPPDATA%\Programs\MadModem` e le cartelle dati personali di sistema.
Percorsi, aggiornamenti e passaggio da precedenti installazioni:
[installazione](docs/INSTALLATION.md).

I pacchetti Linux richiedono una base compatibile con quella indicata.
Per la versione portabile Linux, estrarre l'archivio e avviare `AppRun`.

## Primo avvio

1. Inserire nominativo e locatore in Settings → User/QTH.
2. Configurare audio, CAT e PTT; verificare ricezione e controllo radio.
3. Selezionare il modo, avviare RX e regolare il livello senza saturazione.
4. Per FT8/FT4 sincronizzare UTC e controllare interlocutore e messaggio TX.
5. Consultare l'Aiuto integrato per i singoli modi e le automazioni.

Il titolo mostra versione e build. Le decisioni di Evil Auto QSO sono consultabili
nel Runtime log; la diagnostica completa si abilita in Settings → Diagnostics.
Consultare [risoluzione dei problemi](docs/TROUBLESHOOTING.md).

## Sorgenti e documentazione

- [Compilazione](docs/BUILDING.md)
- [Pacchetti e workflow GitHub](docs/DISTRIBUTION.md)
- [Documentazione](docs/README.md) · [Novità](RELEASE_NOTES.md)

Licenza GNU GPLv3: [COPYING](COPYING), [LICENSE.md](LICENSE.md) e
[attribuzioni dei componenti](THIRD_PARTY_NOTICES.md).
