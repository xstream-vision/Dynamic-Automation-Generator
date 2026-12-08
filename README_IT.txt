DYNAMIC AUTOMATION GENERATOR (DAG)
Kefren Productions | Beta 1 | Versione 0.8.7 | Windows x64 VST3

COS'È DAG?
DAG converte la dinamica di un segnale audio stereo in automazione
modificabile nella DAW. Puoi copiare la curva generata nella corsia di
un parametro di destinazione: volume, effetti, mandate e altro.
Il segnale audio resta invariato; il plugin dichiara latenza zero.
È progettato per l'automazione musicale, non per la modulazione audio-rate.

INSTALLAZIONE
1. Chiudi la DAW.
2. Estrai lo ZIP e copia l'intera cartella Dynamic Automation Generator.vst3
   in C:\Program Files\Common Files\VST3\
3. Avvia la DAW ed esegui una nuova scansione VST3, se necessario.
4. Inserisci Dynamic Automation Generator (Kefren Productions) come
   effetto audio stereo. Non servono Reaktor o file grafici separati.
Questo pacchetto richiede Windows x64 e una DAW a 64 bit compatibile VST3.
Non è destinato a macOS o Linux. In caso di librerie runtime mancanti,
prova il redistributable Microsoft Visual C++ x64:
https://aka.ms/vc14/vc_redist.x64.exe

GUIDA RAPIDA
1. Inserisci DAG sulla traccia stereo da analizzare.
2. Parti da RMS, Universal, 60 Hz, Threshold -60 dB, Attack 10 ms,
   Hold 0 ms, Release 150 ms, Output Gain 1 e Output Offset 0.
3. Crea una corsia di automazione per il parametro Automation Value di DAG.
4. Attiva una modalità di scrittura dell'automazione adatta nella DAW.
5. Verifica che Enable sia acceso e avvia la riproduzione. Regola Threshold
   e i controlli di scaling per ottenere la curva desiderata.
6. Ferma la riproduzione, disattiva Enable e torna in modalità Read.
7. Copia la curva registrata nella corsia del parametro di destinazione,
   se la DAW supporta questa operazione.

CONTROLLI
Measurement: Peak segue il massimo valore assoluto dei campioni stereo;
RMS segue l'energia stereo; LUFS-M e LUFS-S misurano la loudness con
pesatura K su finestre rispettivamente di 400 ms e 3 secondi.
Attack, Hold e Release sono inattivi nelle modalità LUFS.
Automation Rate: 30, 60, 100 o 200 Hz, frequenza di aggiornamento richiesta.
Transmission: Universal usa notifiche dei parametri all'host; High Precision
usa aggiornamenti VST3 con offset in campioni. Il supporto dipende dalla DAW.
Attack: tempo di salita dell'inviluppo Peak/RMS (0,1-1000 ms).
Hold: tempo prima dell'inizio del decadimento (0-1000 ms).
Release: tempo di decadimento (5-5000 ms).
Threshold: limite inferiore associato a zero (-100 a -5 dB/LUFS).
Il limite superiore è 0 dB/LUFS.
Output Gain: moltiplica l'inviluppo normalizzato (0-4).
Output Offset: trasla il valore risultante (-1 a +1).
Invert: inverte il valore dopo gain e offset. L'uscita è limitata a 0-1.
Enable: abilita la trasmissione durante la riproduzione. Attivo nelle nuove
istanze; progetti e preset ripristinano lo stato salvato.
Dark/Silver: seleziona l'aspetto del pannello.

DISPLAY
L'area grigia rappresenta la dinamica misurata, da Threshold a zero.
La linea arancione rappresenta l'automazione generata (0-1).
Il meter LED mostra il livello indipendentemente da Threshold.

PRESTAZIONI E COMPATIBILITÀ
Inizia con Universal a 60 Hz. Prova High Precision a 200 Hz se la DAW
registra gli aggiornamenti VST3 con offset in campioni. Un grafico in
movimento non garantisce che l'host registri i punti. Se High Precision
non funziona, prova Universal. Preferisci un buffer di elaborazione di
3 ms o meno; disattiva la dropout protection se aumenta il blocco di
elaborazione. 128 campioni a 48 kHz o 256 a 96 kHz equivalgono a circa
2,67 ms. La precisione temporale e la densità dipendono dalla DAW.
Attack sotto 10 ms e Release sotto 150 ms possono introdurre artefatti
di campionamento. Le zone rosse indicano impostazioni particolarmente
rapide (Attack sotto 5 ms, Release sotto 50 ms).

IMPORTANTE
Enable è attivo di default. Se la DAW è già in Write, la scrittura può
iniziare subito durante la riproduzione. Usa un progetto di prova e
conserva copie di sicurezza. Il software è in beta.
Licenza GNU AGPL v3.0: consulta LICENSE.

FEEDBACK BETA
Comunica versione Windows, DAW e versione, frequenza di campionamento,
buffer di elaborazione, modalità Transmission, Automation Rate e passaggi
per riprodurre eventuali problemi. Allega screenshot se utili.
Verifica in particolare la registrazione di Automation Value, la copia
verso altri parametri e il ripristino delle impostazioni alla riapertura.

HELP
HELP apre il manuale inglese integrato.
