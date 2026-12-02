# Changelog

Tutte le modifiche rilevanti al progetto **ChronoRing** sono documentate in questo file.

Il formato è basato su [Keep a Changelog](https://keepachangelog.com/it/1.0.0/),
e questo progetto aderisce al [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.6.8] - 2026-12-02

### Changed
- **Riorganizzazione e restyling Dashboard Web (`WebServerHandler`)**:
  - Layout bilanciato a **6 card simmetriche (3 × 2)** su desktop, eliminando la riga finale spaiata da 2 box su 3.
  - Separata nettamente la card **Campanella Relè & Sospensione** (pulsante principale `SUONA CAMPANELLA (RELÈ)`, Sospensione Globale, Durata Impulso Relè) dalla card **Filodiffusione Audio (PA)** (traccia manuale, Riproduci/Stop, Anteprima Browser, Volume PA).
  - Ridisegnata la card **Emergenza & Evacuazione (PA)** con titolo allineato, icone SVG minimali e gerarchia cromatica coerente (ambra avviso, rosso emergenza, slate neutro per Stop).
  - Caricamento sequenziale di `/api/audio-list` al termine di `loadConfig()` per evitare errori di rete da richieste parallele su ESP32 senza PSRAM.

## [1.6.7] - 2026-12-02

### Changed
- **Web UI Headless (`WebServerHandler`)**: nascosta automaticamente la card **"Personalizzazione Istituto & Risparmio Display"** (timeout schermo, spegnimento display, logo e nome in standby) sui dispositivi **Headless** (`has_display == false`).

## [1.6.6] - 2026-12-02

### Fixed
- **Ripristino azionamento Relè predefinito (`ConfigManager`, `GuiManager`, `WebServerHandler`)**:
  - Impostato `0` (`RELAY_ONLY` — *Campanella Relè Classica*) come profilo predefinito per gli orari di default, per i JSON esistenti privi del campo `audio_profile`, per i nuovi orari aggiunti da Web UI e per il selettore manuale.
  - Ripristinata l'attivazione del relè (`RelayController::trigger`) sul pulsante touch `SUONA` del display LVGL quando non è in corso una riproduzione audio PA.

## [1.6.5] - 2026-11-30

### Fixed
- **Risolto boot loop e mancata risoluzione `chronoring.local` su ESP32 Classic (`AudioManager`, `WebServerHandler`)**:
  - Rimosso il provisioning su `LittleFS` al boot (che esauriva la partizione LittleFS da `128 KB` su `ESP32 Classic`, causando `IntegerDivideByZero` in `lfs` e riavvii continui prima dell'avvio stabile di mDNS/WebServer).
  - I 3 file `.wav` predefiniti vengono ora letti e serviti direttamente da `PROGMEM` (`embedded_audio.h`), mantenendo l'override automatico su LittleFS solo se l'utente carica file personalizzati via Web.

## [1.6.4] - 2026-11-30

### Fixed
- **Layout Display LVGL durante riproduzione audio (`GuiManager`)**: impostato `LV_LABEL_LONG_CLIP` su `_lblEventSub` (larghezza `150 px`) e sostituite le stringhe lunghe con etichette compatte a riga singola (`CAMPANELLA`, `CAMPANELLA 2`, `ALLARME 3x`, `EVACUAZIONE`, `RING`), evitando il wrap multilinea sotto l'orologio.

## [1.6.3] - 2026-11-30

### Fixed
- **Provisioning automatico dei file `.wav` su LittleFS da `PROGMEM` (`AudioManager`, `embedded_audio.h`)**: al boot il firmware verifica la presenza di `bell_standard.wav`, `bell_alt.wav` e `voice_evacuate.wav` su LittleFS e li scrive automaticamente se mancanti, risolvendo l'errore di file audio mancante dopo aggiornamenti OTA senza `uploadfs`.
- **Anteprima audio nel browser (`WebServerHandler`)**: sostituita la sorgente diretta con `fetch()` → `Blob` + `URL.createObjectURL()` con stato di caricamento ed errore HTTP esplicito.

## [1.6.2] - 2026-11-30

### Changed
- **Separazione Audio PA / Relè (`AudioManager`)**: la riproduzione dei profili audio (`1`..`4`) non attiva più il relè; il relè viene azionato esclusivamente quando si sceglie il profilo `0` (*Solo Relè*) o il comando dedicato.
- **Restyling UI Menu Audio & Pulsanti (`WebServerHandler`)**: aggiunti gli stili dark theme su `<select>`, `<option>`, `input[type="range"]` (`color-scheme: dark`, sfondo `#071022`, bordi cyan) e definita la classe `.btn-red` per i pulsanti **STOP AUDIO** e **Allarmi & Emergenza**.

## [1.6.1] - 2026-11-30

### Changed
- **Sostituzione tracce audio PA con i 3 file reali (`data/audio/`)**:
  - `voice_evacuate.wav` (`32.0 KB`): messaggio vocale reale *"Allarme. Evacuare l'istituto."*
  - `bell_standard.wav` (`44.2 KB`): campanella scolastica 1 (normale).
  - `bell_alt.wav` (`75.0 KB`): campanella scolastica 2 (alternativa).
- **Profilo `BELL_3_RINGS_EMERGENCY`**: implementata la sequenza italiana di allarme triplo ripetendo **3 volte** `bell_standard.wav` con pausa di `600 ms` sotto priorità relè PA continua.

### Removed
- Rimossi i vecchi suoni sintetici (`bell_3_rings.wav`, `siren_emergency.wav`), il profilo sirena sintetica e lo script `tools/generate_audio_wavs.py`.

## [1.6.0] - 2026-11-30

### Added
- **Sistema Audio Multi-Traccia per Filodiffusione Scolastica PA (`AudioManager`)**:
  - Supporto completo a 5 profili audio: `0` Solo Relè (retrocompatibile), `1` Campanella Standard (`bell_standard.wav`), `2` 3 Squilli Emergenza (`bell_3_rings.wav`), `3` Sirena Emergenza (`siren_emergency.wav`), `4` Avviso Vocale Evacuazione (`voice_evacuate.wav`) con modalità loop fino a stop manuale.
  - Architettura multi-backend selezionabile in `hardware_pins.h`: I2S + codec `ES8311` + amp `NS4150B` su Freenove ESP32-S3, DAC interno `GPIO 25` su ESP32 Classic, e modulo seriale `DFPlayer Mini` (`GPIO 20/21`) su ESP32-C3.
  - Sincronizzazione automatica con relè di priorità PA (`RelayController::setAudioPriorityActive`): attivazione 300 ms prima dell'audio e rilascio 300 ms dopo il termine.
  - Script `tools/generate_audio_wavs.py` e file `.wav` base pronti all'uso in `data/audio/`.
  - **Web UI & API (`WebServerHandler`)**: selettore suono per singola fascia oraria (`audio_profile`), controllo manuale con regolazione volume, **Anteprima nel Browser** senza attivare il relè PA, sezione dedicata **Allarmi & Emergenza** con conferma anti-pressione accidentale, pulsante **STOP AUDIO**, lista e upload `.wav` personalizzati su LittleFS (`/api/audio-*`).
  - **Display Touch LVGL (`GuiManager`)**: visualizzazione stato `"Riproduzione in corso"` o errore esplicito se il file `.wav` manca su LittleFS, con conversione dinamica del pulsante rapido in `STOP` durante la riproduzione.
  - Documentazione hardware e cablaggio filodiffusione con isolatore di massa 1:1 in `hardware/schematics/README.md`.

## [1.5.3] - 2026-11-30

### Added
- **Aggiornamento automatico OTA da GitHub con Manifest JSON (`OtaUpdater`, `WebServerHandler`, `export_firmwares.py`)**:
  - Definite in modo univoco le macro `FW_VERSION` e `FW_TARGET_ID` (`freenove_esp32s3_display`, `esp32_classic_headless`, `esp32_c3_headless`) in `platformio.ini` e `hardware_pins.h`.
  - Aggiornato `export_firmwares.py` per generare automaticamente `firmware/manifest.json` con versione, note di rilascio, URL `raw.githubusercontent.com` e dimensione in byte di ciascuno dei 3 target.
  - Nuovo client HTTPS asincrono `OtaUpdater` (`/api/ota-check`, `/api/ota-install`, `/api/ota-status`) e sezione **"Aggiornamento Automatico da GitHub"** in `/update` che scarica ed esegue il flash esclusivamente del binario compatibile con `FW_TARGET_ID`.

## [1.5.1] - 2026-11-27

### Changed
- **Ottimizzazione target Headless 4 MB (`platformio.ini`, `src/gui/`)**: imposti esplicitamente `min_spiffs.csv`, `littlefs` e `lib_ignore = LovyanGFX, lvgl` (`-DCHRONO_HEADLESS_BUILD=1`) su `esp32_classic` ed `esp32_c3` per evitare l'errore `OTA: Not Enough Space` e ridurre drasticamente l'occupazione Flash dei binari headless.
- Versione firmware incrementata a **`1.5.1`** (`CHRONORING_FW_VERSION`, firma binaria `FW_VER=1.5.1`).

### Fixed
- **Risolto blocco post-wizard `/setup-super` su ESP32 Classic senza PSRAM (`WebServerHandler`, `ConfigManager`)**:
  - Streaming HTTP zero-copy direttamente da Flash (`PROGMEM`) per tutte le pagine HTML (`DASHBOARD_HTML`, `LOGIN_HTML`, `SETUP_SUPER_HTML`, `OTA_HTML`), eliminando la copia in heap contiguo (~`60 KB`) dentro `AsyncTCP`.
  - Cache in RAM delle ultime informazioni di rete (`_lastNetSsid`, `_lastNetIp`, `_lastNetGw`, `_lastNetMask`) caricate da NVS (`cr_net`) al boot, rimuovendo letture NVS al secondo su `GET /api/status`.
  - Esposizione esplicita dello stato `HEADLESS` (`weather.enabled`) nella card Meteo della Web Dashboard.
- **Risolto blocco `chronoring.local` e NetBIOS `chronoring` dopo ~1 ora in assenza di altri peer mDNS (`NetworkManager`, `main.cpp`)**:
  - Aggiunto hook leggero L2 su `netif->input` (`s_staGroupRxSpyInput`) per rilevare la reale ricezione di qualsiasi frame Ethernet Broadcast/Multicast senza dipendere da altri responder `_http._tcp` sulla LAN.
  - Introdotto watchdog GTK auto-riparante a 2 fasi: IGMP rejoin + riavvio mDNS/NetBIOS (`NBNS.end()` + `NBNS.begin()`) dopo `2` minuti senza frame di gruppo e riassociazione STA dopo `4` minuti per rinnovare la chiave WPA2 GTK.
  - Aggiornato il comando diagnostico seriale `'p'` con contatore ed età `rxGroupPkts`.

## [1.5.0] - 2026-11-24

### Added
- **Macchina a stati esplicita e diagnosi errori Meteo (`WeatherService`, `GuiManager`, `WebServerHandler`)**:
  - Stati espliciti `IDLE` → `LOADING` → `SUCCESS` | `ERROR` senza più campi vuoti o silenziosi sulla rete scolastica.
  - Classificazione dettagliata degli errori reali (`WIFI_DISCONNECTED`, `DNS_NO_INTERNET`, `TIMEOUT`, `HTTP_STATUS`, `JSON_INVALID`) con etichetta sintetica su display LVGL da 2.8" (es. `No Internet / FW`, `API Timeout`) e dettaglio completo con codice HTTP, età dell'ultima verifica e pulsante **"Aggiorna / Riprova Meteo"** (`POST /api/weather-refresh`) nella nuova card Web **"Stato Meteo & Internet"**.
- **Salvataggio persistente ultimo IP e accesso diretto senza `.local` (`ConfigManager`, `NetworkManager`, `GuiManager`, `WebServerHandler`)**:
  - Salvataggio automatico su **NVS** (`cr_net`) di `last_ssid`, `last_ip`, `last_gw`, `last_mask` alla ricezione IP (`ARDUINO_EVENT_WIFI_STA_GOT_IP`), scrivendo solo su variazione per preservare la Flash.
  - Box in evidenza nella Web Dashboard con **URL diretto `http://<IP>`**, pulsante **"Copia URL diretto"** (con fallback per browser su HTTP LAN), visualizzazione dell'ultimo IP memorizzato e avviso per reti che filtrano mDNS `.local`.
  - Visualizzazione automatica dell'indirizzo `http://<IP>` per `20` secondi nell'header del display touch alla connessione (oltre al tocco manuale sull'header) e nel pannello meteo in caso di errore Internet.
- **Configurazione IP Statico opzionale da Web Dashboard**:
  - Nuovo toggle **"Configurazione IP Statico (opzionale)"** in card Wi-Fi (`POST /api/static-ip`), disattivato di default (DHCP), con pulsante **"Precompila con DHCP attuale"** e applicazione automatica tramite `WiFi.config(...)` alla connessione STA.
- **Cronologia ultime `10` reti Wi-Fi salvate (`ConfigManager`, `NetworkManager`, `WebServerHandler`)**:
  - Salvataggio persistente fino alle ultime `10` reti Wi-Fi in ordine MRU (`wifi_networks` in `/config.json` e backup), con scansione multi-rete automatica, ordinamento per potenza segnale RSSI e connessione/promozione della rete migliore.
  - Lista interattiva nella card Wi-Fi della Web Dashboard con selezione rapida con un clic e rimozione singola (`POST /api/wifi-delete`).
- **Tasto `RST` su Display Touch per Ripristino di Fabbrica protetto (`GuiManager`, `lv_conf.h`)**:
  - Aggiunto pulsante `RST` nella barra inferiore del display touch da 2.8" con modale dedicata e tastierino LVGL (`LV_USE_KEYBOARD`) protetto sia dalla **Password Scuola** sia dalla **Super Password Tecnico** (con blocco anti brute-force `5` tentativi / `60s`), eseguendo il ripristino alle impostazioni di fabbrica preservando la Super Password in NVS.

### Changed
- **Frequenza adattiva richieste API Open-Meteo (`WeatherService`)**: polling ogni **`1` ora** nella fascia scolastica mattutina (`07:00–13:59`), ogni **`3` ore** nel resto della giornata (`14:00–06:59` o in assenza di NTP) e backoff progressivo sugli errori (`1m -> 2m -> 4m -> 8m -> 15m`, oppure `15m` immediati su HTTP `429`) per evitare rate-limiting.
- **Export automatico multi-scheda in `firmware/` (`export_firmwares.py`, `platformio.ini`, `firmware/README.md`)**: generati e versionati automaticamente i 3 binari nominali (`chronoring_freenove_esp32s3_display.bin`, `chronoring_esp32_classic_headless.bin`, `chronoring_esp32c3_headless.bin`), rimosso il vecchio `firmware/firmware.bin` generico e riorganizzata la prima riga della Web Dashboard in 3 card bilanciate.
- Versione firmware incrementata a **`1.5.0`** (`CHRONORING_FW_VERSION`, firma binaria `FW_VER=1.5.0`).

## [1.4.0] - 2026-11-22

### Added
- **Super Password Tecnico / Manutentore (`ConfigManager`, `WebServerHandler`, `main.cpp`)**:
  - Salvataggio isolato nella partizione **NVS** (`cr_sec`) tramite **salt casuale da 16 byte** (`esp_fill_random`) e **SHA-256 iterato (`1000` round)** con confronto a tempo costante (`mbedtls`). Non viene mai esposta in `chronoring-backup.json`, non è hardcoded nel firmware e sopravvive al normale *Ripristino di Fabbrica* della scuola.
  - **Wizard Una Tantum (`/setup-super`, `POST /api/super-setup`)**: dopo il primo login (su scheda vergine o appena aggiornata), guida il tecnico all'impostazione obbligatoria della Super Password (`8..63` caratteri) e opzionalmente della password gestori scuola, autobloccandosi poi in modo permanente.
  - **Login trasparente a doppio ruolo (`ADMIN` / `SUPERADMIN`)** con protezione **Anti Brute-Force** (`5` tentativi falliti → blocco per `60` secondi con HTTP `429`).
  - **Area Riservata Tecnico** in Dashboard (visibile esclusivamente in sessione `SUPERADMIN` con badge `🛠️ MODALITÀ TECNICO`): consente di reimpostare la password dimenticata dalla scuola senza perdere la sessione, ruotare la Super Password (`POST /api/super-password`) o eseguire il **Reset Totale** inclusa la NVS (`POST /api/factory-reset-full`).
  - **Recupero fisico USB-C** tramite doppio invio seriale di `'R'` maiuscolo entro 5 secondi e inclusione della firma binaria `FW_VERSION_SIGNATURE` nel `.bin`.

## [1.3.2] - 2026-11-22

### Fixed
- **Risolto il blocco del multicast `chronoring.local` dopo ~2 ore (IGMP Snooping Pruning & GTK Rekey)**:
  - Diagnosi diretta sulla scheda in rete (`192.168.8.76`): confermato che server HTTP, ping e query mDNS unicast sulla porta `5353` continuavano a rispondere, mentre il router/AP smetteva di inoltrare i pacchetti multicast `224.0.0.251:5353` verso l'ESP32-S3 dopo il timeout della tabella IGMP snooping (e dopo eventuali rotazioni chiave Wi-Fi GTK / `MDNS.end()` periodici).
  - Rimosso il teardown periodico `MDNS.end()` che inviava pacchetti `IGMP Leave` al router e risolto il race condizionale post-boot di `_mdnsRefreshRequested`.
  - Aggiunto keepalive nativo ogni **45 secondi** sul thread TCPIP lwIP (`s_mdnsIgmpKeepaliveCb`): verifica/ripristina l'iscrizione a `224.0.0.251`, trasmette un `IGMP Membership Report` (`igmp_report_groups`) e invia un annuncio mDNS *unsolicited* A-record conforme RFC 6762 (`TTL 120s`, `TTL IP 255`) senza conflitti con il PCB di `ESPmDNS`.
  - Esteso il Watchdog ogni **5 minuti** con sonda reale di ricezione multicast (`mdns_query_ptr("_http", "_tcp")`): se altri responder nella LAN diventano improvvisamente irraggiungibili (`3` controlli consecutivi, dopo almeno un riscontro positivo), forza `IGMP rejoin` prima ed eventuale riassociazione STA poi per ripristinare il filtro/chiave WPA2 GTK.

### Added
- **Fallback NetBIOS (`NBNS`) per Windows (`NetworkManager`)**:
  - Avviato `NBNS.begin("chronoring")` in modalità STA per consentire l'accesso dalla LAN Windows anche tramite `http://chronoring/` (UDP 137 broadcast) oltre a `http://chronoring.local/`.
- **Diagnostica IGMP/Multicast nel Report Seriale (`main.cpp`)**:
  - Aggiunti il contatore `keepalive IGMP/mDNS` e lo stato `peer mDNS RX` al comando seriale `'p'`.

## [1.3.1] - 2026-11-22

### Fixed
- **Stabilità Rete Wi-Fi & Raggiungibilità `chronoring.local` su Uptime H24 (`NetworkManager`)**:
  - Disattivato il risparmio energetico radio Modem Sleep (`WiFi.setSleep(false)` e `esp_wifi_set_ps(WIFI_PS_NONE)`) all'avvio, alla riconnessione e allo spegnimento SoftAP per impedire la perdita dei pacchetti multicast mDNS (`224.0.0.251:5353`) su sessioni prolungate di più giorni.
  - Registrato handler eventi Wi-Fi (`ARDUINO_EVENT_WIFI_STA_GOT_IP`, `LOST_IP`, `DISCONNECTED`) con riavvio automatico e pulito di `MDNS` (`MDNS.end()` + `MDNS.begin()` + `addService`) ad ogni rinnovo DHCP/cambio IP e periodicamente ogni 30 minuti (`MDNS_REFRESH_INTERVAL_MS`).
  - Verifica esplicita di `WiFi.localIP() != 0.0.0.0` in `isStaConnected()` e mantenimento di `WiFi.setAutoReconnect(true)` quando l'Hotspot AP è bloccato (`isApLocked()`), evitando stalli nella riconnessione automatica.
  - Aggiunto **Watchdog adattivo anti-stato "zombie"** (`WIFI_HEALTH_CHECK_INTERVAL_MS` = 5 min): rileva eventuali espulsioni silenti dal router/DHCP dopo che la rete era funzionante e forza il ripristino pulito della sessione STA.
- **Hardening HTTPS Meteo & Riduzione Frammentazione Heap GUI (`WeatherService`, `GuiManager`)**:
  - Aumentato lo stack di `ChronoWeatherTask` a `8192` byte e forzato `http.setReuse(false)` + `client.stop()` su ogni percorso di uscita in `fetchFromOpenMeteo()`.
  - Portato il refresh testuale LVGL in `GuiManager::refreshDynamicData()` a max `1 Hz` tramite buffer su stack e controllo `strcmp` prima di aggiornare le label, saltando i ridisegni quando il display è spento al `0%`.

### Added
- **Mostra Indirizzo IP su Display Touch & Diagnostica Seriale Estesa (`GuiManager`, `main.cpp`)**:
  - Toccando la barra superiore (Header) sul display touch da 2.8", la data lascia temporaneamente spazio per 10 secondi all'indirizzo `IP: xxx.xxx.xxx.xxx` (utile nelle reti scolastiche che filtrano `.local`).
  - Aggiunto comando seriale `'m'` per forzare il riavvio mDNS e arricchito il comando `'p'` con uptime, Heap libero/minimo storico, RSSI e contatori disconnessioni Wi-Fi/mDNS.

## [1.3.0] - 2026-11-20

### Added
- **Gestione Timeout Display Configurabile (Standby vs Spegnimento Totale)**:
  - Aggiunti `display_timeout_sec` (`10..3600` secondi, default `60 s`) e `display_sleep_off` (`false` = Standby orologio/logo a luminosità ridotta, `true` = Spegnimento totale retroilluminazione `0%` su schermo nero) in `/config.json` e nella Dashboard Web (`POST /api/display-settings`).
  - Risveglio immediato dello schermo in entrambe le modalità tramite tocco touch oppure al verificarsi di un evento (attivazione relè campanella o cambio stato da Web).
- **Backup & Ripristino Configurazione (`Export / Import JSON`)**:
  - Endpoint `GET /api/backup` e pulsante **Scarica Backup (.json)** per esportare orari, etichette e tutte le impostazioni in `chronoring-backup.json`.
  - Endpoint `POST /api/restore` (upload multipart con validazione rigorosa e controllo campi) e pulsante **Ripristina da Backup** nella Dashboard Web, con riavvio automatico al termine.
- **Blocco / Timeout Sicurezza dell'Hotspot Access Point (`NetworkManager`)**:
  - Aggiunti `ap_lock_after_sta` (`true` di default: spegne totalmente la SoftAP in modalità STA e blocca la riapertura automatica di hotspot non presidiati se cade temporaneamente la rete scolastica) e `ap_timeout_min` (`0..120` min, default `15 min`: spegne l'hotspot dopo il timeout senza client connessi), configurabili da Web (`POST /api/ap-policy`) e riattivabili via comando seriale `'a'`.
- **Programmazione Orari & Giorni per Singola Campanella (`Dashboard Web`, `Scheduler`)**:
  - Il pulsante `+ Aggiungi Orario` crea ora una riga pulita (orario ed etichetta vuoti con placeholder guida), evidenzia visivamente la riga in modifica (`.editing-row` + animazione) e sposta automaticamente scroll e focus sul campo orario; aggiunta validazione prima del salvataggio.
  - Selettore giorni per singola campanella (`Lun`–`Dom`) con 7 pillole cliccabili e 4 preset rapidi 1-clic (`Lun-Ven`, `Lun-Sab`, `Lun-Mer-Ven`, `Mar-Gio-Sab`), con supporto bitmask completo a 7 giorni nello `Scheduler` e chunking multi-pacchetto su `POST /api/schedule`.

## [1.2.0] - 2026-11-18

### Added
- **Sicurezza Hotspot Access Point (SSID & Password WPA2 Personalizzabili)**:
  - Aggiunti `ap_ssid` e `ap_password` in `SystemConfig` / `/config.json` con validazione WPA2 (almeno 8 caratteri oppure vuoto per AP aperto).
  - Nuova sezione nella Dashboard Web e endpoint `POST /api/ap-config` per personalizzare il nome e la password dell'hotspot integrato con riavvio automatico dell'AP (`NetworkManager::requestApRestart()`).
- **Ripristino Impostazioni di Fabbrica (Factory Reset)**:
  - Aggiunto pulsante con doppia conferma nella Dashboard Web ed endpoint `POST /api/factory-reset` (`ConfigManager::resetToFactoryDefaults()`) che elimina logo/personalizzazioni, ripristina orari e credenziali di fabbrica (`ChronoRing-Setup` aperto, password web `admin`) e riavvia in sicurezza il dispositivo.

## [1.1.0] - 2026-11-18

### Added
- **Etichette Personalizzabili per ogni Campanella**:
  - Aggiunto campo `label` (max 30 caratteri visibili / buffer 32 byte) per ciascuna voce in `BellScheduleItem` e persistenza su `/config.json` in LittleFS, con fallback automatico a `"Campanella"` per configurazioni preesistenti.
  - Nuova colonna **Etichetta / Evento** modificabile nella tabella orari della Dashboard Web (`/api/config` e `/api/schedule`).
  - Scorrimento automatico (`LV_LABEL_LONG_SCROLL_CIRCULAR`) sul display touch LVGL per etichette lunghe nel box del prossimo suono.
- **Hotspot Wi-Fi `ChronoRing-Setup` Stabile, Pre-Scan & Captive Portal (`NetworkManager`, `WebServerHandler`)**:
  - Scansione preventiva all'avvio (`isSavedNetworkVisible`): se la rete Wi-Fi salvata non è presente nell'etere, attiva subito l'hotspot aperto `ChronoRing-Setup` senza attese inutili e senza channel-hopping STA in background.
  - Configurazione esplicita `192.168.4.1` (Gateway e Subnet `255.255.255.0`, canale fisso 1) con DHCP Server attivo e sospensione dei retry STA mentre un dispositivo è connesso all'hotspot.
  - Server DNS Captive Portal (`DNSServer` su porta 53 + route di rilevamento Android/iOS/Windows) per aprire automaticamente il pannello di ChronoRing appena ci si collega all'hotspot.
  - Scansione Wi-Fi asincrona non-bloccante (`WiFi.scanNetworks(true, ...)` protetta da grace period e debounce) con **riquadro popup modale** nella Dashboard Web (`🔍 Cerca Reti`) per selezionare la rete rilevata senza interrompere la connessione attiva.
- **Versione Firmware Integrata (`CHRONORING_FW_VERSION`)**:
  - Definito il numero di versione centralizzato in `hardware_pins.h` (`1.1.0`), stampato nel banner seriale all'avvio ed esposto via `/api/status` su Dashboard Web, pagina Login e pagina di aggiornamento OTA (`/update`).

### Changed
- **Scheduler Dinamico (`Scheduler`)**:
  - Rimossa la funzione con nomi cablati (`Scheduler::getBellEventName`): lo Scheduler utilizza ora esclusivamente l'etichetta definita dall'utente sia per il prossimo evento sul display sia per lo storico dell'ultimo squillo (`HH:MM (Etichetta)`).

## [1.0.0] - 2026-11-15

### Added
- **Architettura Core & Fail-Safe Relè (`RelayController`)**:
  - Inizializzazione anti-glitch all'avvio tramite costruttore pre-init (`__attribute__((constructor(101)))`) e `GPIO 44` (`RXD`) per evitare qualsiasi impulso spurio durante il boot.
  - Spegnimento automatico gestito via timer hardware ad alta precisione (`esp_timer` one-shot) con **Hard Cap di sicurezza a 10 secondi (`10000 ms`)**.
- **Persistenza su LittleFS (`ConfigManager`)**:
  - Salvataggio persistente di orari, durata impulso relè, stato di sospensione, credenziali Wi-Fi, password amministratore, nome dell'istituto e logo della scuola (`/config.json` e `/school_logo.bin`).
- **Rete, NTP & Scheduler (`NetworkManager`, `Scheduler`)**:
  - Connessione Wi-Fi STA con fallback automatico su Access Point `ChronoRing-Setup` (`192.168.4.1`) dopo 20 secondi.
  - Supporto mDNS (`http://chronoring.local`).
  - Sincronizzazione oraria NTP con gestione automatica ora solare/legale italiana (`CET-1CEST,M3.5.0,M10.5.0/3`).
  - Scheduler settimanale a 1 Hz (Lunedì–Sabato) con protezione anti-doppio scatto nello stesso minuto.
- **Web Server & Aggiornamento OTA (`WebServerHandler`)**:
  - Dashboard web responsiva protetta da password con autenticazione via cookie di sessione.
  - Pagina dedicata `/update` per l'aggiornamento firmware **Over-The-Air (OTA)** da browser con messa in sicurezza automatica del relè prima di `Update.begin()`.
  - Upload e conversione client-side RGB565 del logo scolastico per la schermata di Standby.
- **Interfaccia Touch LVGL v8 & Meteo (`DisplayTouchDriver`, `GuiManager`, `WeatherService`)**:
  - Driver `LovyanGFX` per display IPS `ILI9341V` (`320x240` Landscape) e touch capacitivo `FT6336G` (`0x38`) con buffer allocati in PSRAM OPI.
  - Widget meteo asincrono **Open-Meteo** con icone vettoriali moderne.
  - Schermata di **Standby (Screensaver)** automatica dopo 60 secondi di inattività touch con dimming PWM della retroilluminazione, orologio grande, Logo e Nome dell'Istituto.
- **Supporto Universale Multi-Board & Headless**:
  - Autorilevamento hardware del display all'avvio tramite probe I2C su `0x38` (`g_has_display`): avvio automatico in modalità **Headless** (solo Web/Scheduler/Relè) se lo schermo non è collegato.
  - Ambienti PlatformIO multi-board (`freenove_esp32_s3_n16r8`, `esp32_classic`, `esp32_c3`) con mappatura pin condizionale in `src/hardware_pins.h`.
- **Documentazione**:
  - Aggiunti `README.md`, `CHANGELOG.md`, `.gitignore` e logo ufficiale in `docs/chronoring_logo.jpg`.
