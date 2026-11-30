# Schemi Elettrici e Collegamento Filodiffusione (PA)

Questa guida descrive i collegamenti hardware consigliati per interfacciare **ChronoRing** con un amplificatore di filodiffusione scolastico (ingresso `AUX` / `LINE-IN` e contatto `PRIORITY` / `OVERRIDE` / `MUTE`).

---

## 1. Uscite Audio per Architettura Hardware

### A. Freenove ESP32-S3 Display 2.8" (`FNK0104B`) — Codec ES8311 + Amp NS4150B
- La scheda integra il codec I2S **ES8311** (`I2C 0x18`, `SDA=GPIO16`, `SCL=GPIO15`) e lo stadio di potenza **NS4150B** (`AMP_EN=GPIO1`, attivo BASSO) con connettore speaker JST 2-pin onboard.
- **Collegamento verso ingresso LINE-IN dell'amplificatore scolastico:**
  - Non collegare l'uscita altoparlante amplificata (BTL) direttamente a un ingresso LINE-IN senza attenuazione/isolamento!
  - Preleva il segnale audio attraverso un **partitore resistivo + condensatori di disaccoppiamento** oppure usa un **trasformatore isolatore audio 1:1** (vedi Sezione 3) per adattare il livello ed eliminare i ritorni DC.

### B. ESP32 Classic — DAC Interno (`GPIO 25`)
- Il firmware usa il canale DAC1 interno (`GPIO 25`, 8-bit via I2S DMA) per generare il segnale audio analogico direttamente dal microcontrollore senza chip esterni.
- **Filtro RC + Disaccoppiamento DC obbligatorio:**
  ```text
  ESP32 GPIO 25 (DAC1) ──[ 1 kΩ ]──┬──||──( 10 µF )──► Segnale Audio (TIP / Polo Caldo)
                                   │
                               [ 10 nF ]  (filtro passa-basso PWM/DAC ~16 kHz)
                                   │
  ESP32 GND ───────────────────────┴──────────────────► Massa Audio (SLEEVE / GND)
  ```
  - Il condensatore in serie da `10 µF` (elettrolitico o ceramico non polarizzato, positivo verso `GPIO 25`) blocca la componente continua (`~1.65 V` DC) del DAC ESP32 proteggendo l'ingresso `AUX / LINE-IN` dell'amplificatore.

### C. ESP32-C3 — Modulo Esterno DFPlayer Mini (`UART`)
- **Connessioni UART (`9600 baud`, 3.3V):**
  - `ESP32-C3 GPIO 20 (RX)` ◄── `DFPlayer TX`
  - `ESP32-C3 GPIO 21 (TX)` ──[ `1 kΩ` ]──► `DFPlayer RX` (raccomandato per stabilità seriale)
  - `5V` e `GND` dedicati al DFPlayer Mini (condensatore `100 µF` – `470 µF` vicino ai pin di alimentazione del modulo).
- **Uscita Line-Out:**
  - Usa i pin `DAC_R` / `DAC_L` e `GND` del DFPlayer Mini verso l'ingresso `AUX / LINE-IN` dell'amplificatore (oppure `SPK_1` / `SPK_2` solo su altoparlante passivo diretto `3W 4-8Ω`).
- **MicroSD del DFPlayer:**
  - Copia i file audio nella cartella `/mp3/` della microSD nominandoli `0001.mp3` (Campanella), `0002.mp3` (3 Squilli), `0003.mp3` (Sirena), `0004.mp3` (Avviso Evacuazione).

---

## 2. Collegamento Relè Priorità Filodiffusione (`PRIORITY / OVERRIDE`)

ChronoRing attiva il relè **300 ms prima** dell'inizio della traccia audio e lo disattiva **300 ms dopo** la fine della riproduzione:
- Collega i morsetti puliti `COM` e `NO` del relè al morsetto `PRIORITY` / `MUSIC MUTE` / `CHIME TRIGGER` dell'amplificatore di filodiffusione (che normalmente si attiva chiudendo il contatto verso massa).
- Questo permette di abbassare/silenziare automaticamente eventuale musica di sottofondo o microfoni secondari prima che parta la campanella o l'annuncio di evacuazione, evitando tagli all'inizio del suono.
- Se si imposta il profilo **`0 — Solo Relè`**, ChronoRing mantiene il comportamento tradizionale di azionamento impulsivo della campanella elettromeccanica esistente.

---

## 3. Nota Importante: Isolatore Audio di Massa 1:1 (Prevenzione Ronzii AC 50 Hz)

> [!IMPORTANT]
> Negli impianti di filodiffusione scolastici l'amplificatore centrale e l'alimentatore USB/DIN di ChronoRing si trovano spesso su prese o quadri elettrici diversi con potenziali di terra leggermente differenti (**Ground Loop**).

Per evitare **ronzii alternati a 50 Hz / 100 Hz**, fruscii digitali Wi-Fi o disturbi sull'impianto PA della scuola:
- Inserisci **sempre** un piccolo **isolatore audio di massa 1:1 (trasformatore di isolamento audio 600Ω:600Ω, es. modulo jack 3.5mm ground-loop isolator)** tra l'uscita audio di ChronoRing (o dal filtro `GPIO 25` / `DAC_R`) e l'ingresso `AUX / LINE-IN` dell'amplificatore scolastico.
- Questo separa galvanicamente la massa logica dell'ESP32 dalla massa audio dell'amplificatore, garantendo un suono pulito e proteggendo il microcontrollore da eventuali sovratensioni di ritorno sull'impianto di edificio.
